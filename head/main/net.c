// Her web server: the phone page + updates over WiFi. The WiFi itself: wifi.c
//   GET  /                       the phone page (web/page.html), open to everybody on this WiFi
//   GET  /ws                     its WebSocket: driving, drawn routes, her state. Only from her own page (Origin)
//   GET  /font, /font2           the page's letters
//   GET  /status                 open, read-only
//   GET  /nonce                  one-time number for the next signed request
//   GET  /log                    signed: the last 16 KB of log
//   POST /ota                    signed: new display firmware into the spare slot, then restart
//   POST /ota/confirm            signed: keep it. Without this within CONFIRM_S, or after a crash: back to the old one
//   POST /ota/rollback           signed
//   POST /body/enter             signed: restart the Pico into its updater
//   POST /body                   signed: [len][request]... passed on to the Pico -> [len][answer]...
// Signature: X-Auth = HMAC-SHA256(key, nonce \n uri \n sha256(body)); X-Sha = sha256(body). Hex, lower case.
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "appy.h"
#include "battery.h"
#include "face.h"
#include "link.h"
#include "map.h"
#include "maps.h"
#include "screens.h"
#include "load.h"
#include "settings.h"
#include "step.h"
#include "themes.h"
#include "wifi.h"
#include "bsp/esp-bsp.h"
#include "mbedtls/md.h"
#include "mbedtls/sha256.h"
#include "mdns.h"
#include "nvs_flash.h"
#include "secrets.h"

#define CONFIRM_S 180
#define BODY_MAX 8192
static const char *TAG = "net";

// ---- log ring ----
#define LOG_N 16384
static char *ring;
static size_t ring_w;
static portMUX_TYPE ring_mux = portMUX_INITIALIZER_UNLOCKED;
static vprintf_like_t old_vprintf;
static int log_tee(const char *fmt, va_list ap)
{
    char s[200];
    va_list c;
    va_copy(c, ap);
    int n = vsnprintf(s, sizeof s, fmt, c);
    va_end(c);
    if (n > (int)sizeof s - 1) n = sizeof s - 1;
    portENTER_CRITICAL(&ring_mux);
    for (int i = 0; i < n; i++) ring[ring_w++ % LOG_N] = s[i];
    portEXIT_CRITICAL(&ring_mux);
    return old_vprintf(fmt, ap);
}

// ---- an update coming in: nothing of the display's may start her (the screens and h_ws ask net_updating()), and her WiFi stays as it is
// until it's through (wifi_hotspot) ----
static bool ota_in;                     // for the display: from before its first byte to the restart, or until it fails. Before any other restart too
static uint32_t body_until;             // for the Pico, many short requests: 10 s after the last one, in seconds since she was switched on
static int64_t piled;                   // one has failed: until then
static void body_came_for(int s) { body_until = esp_timer_get_time() / 1000000 + s + 1; }      // + 1: whole seconds, rounded down
static void body_came(void) { body_came_for(10); }
static void update_failed(void) { ota_in = false; body_until = 0; piled = esp_timer_get_time() + 2000000; }
bool net_updating(void) { return ota_in || esp_timer_get_time() / 1000000 < body_until; }
// A phone's. What it asked for meanwhile has waited in the server's line and is old by now: after a failed one it isn't carried out either
static bool no_orders(void) { return net_updating() || esp_timer_get_time() < piled; }

// ---- every restart of the display's: she has to stand first. For the ~4 s until it's back no touch and no phone could stop her ----
#define STOP_US 700000                  // for the stop to be written and acted on, and for the answer to get out
#define STAND_US 2500000                // she still moves: stopped again, but no longer than this: after 3 s the PC looks whether the new one runs
static esp_timer_handle_t leave_t;
static int64_t leave_by;
static void (*leave_how)(void);         // comes back only when it didn't work
static bool moving(void) { return link_moving(link_body()); }
static bool busy(void) { return moving() || map_info().nav == NAV_GOING || step_busy(); }       // a way being planned and a tapped arrow set her off too
static void stop_her(void) { map_stop(); step_stop(); link_drive(0, 0, 255); link_send(CMD_STOP, 0); }       // needs no display lock: that one may be stuck
static void leave(void *a)              // a timer's: never waits in here
{
    if (busy() && esp_timer_get_time() < leave_by) {
        stop_her();                     // something set off just before the first one
        esp_timer_start_once(leave_t, 200000);
        return;
    }
    leave_how();
    ESP_LOGE(TAG, "the restart didn't work");
    update_failed();
}
static void leave_soon(void (*how)(void))
{
    ota_in = true;                      // first this: nothing starts after the stop
    stop_her();
    leave_how = how;
    leave_by = esp_timer_get_time() + STAND_US;
    esp_timer_start_once(leave_t, STOP_US);
}
static void back(void) { esp_ota_mark_app_invalid_rollback_and_reboot(); }

// ---- trial period of a new firmware ----
static bool pending;
static esp_timer_handle_t confirm_t;
bool net_on_trial(void) { return pending; }
static void not_confirmed(void *a)
{
    ESP_LOGE(TAG, "new firmware not confirmed: back to the old one");
    leave_soon(back);
}
void net_early(void)
{
    ring = heap_caps_calloc(1, LOG_N, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (ring) old_vprintf = esp_log_set_vprintf(log_tee);
    const esp_timer_create_args_t l = {.callback = leave, .name = "leave"};
    ESP_ERROR_CHECK(esp_timer_create(&l, &leave_t));          // now: later there may be no memory for it
    esp_ota_img_states_t st;
    pending = esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
    if (pending) {
        const esp_timer_create_args_t a = {.callback = not_confirmed, .name = "confirm"};
        ESP_ERROR_CHECK(esp_timer_create(&a, &confirm_t));
        ESP_ERROR_CHECK(esp_timer_start_once(confirm_t, CONFIRM_S * 1000000LL));
        ESP_LOGW(TAG, "new firmware on trial, %d s to confirm", CONFIRM_S);
    }
}

// ---- signed requests ----
static char nonce[33];
static void hex(const uint8_t *b, int n, char *o) { for (int i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", b[i]); }
static esp_err_t fail(httpd_req_t *r, const char *status, const char *msg)
{
    ESP_LOGW(TAG, "%s: %s", r->uri, msg);
    httpd_resp_set_status(r, status);
    httpd_resp_set_hdr(r, "Connection", "close");
    httpd_resp_sendstr(r, msg);
    return ESP_FAIL;                    // also closes the socket, so an unread body can't be taken for a request
}
static bool signed_ok(httpd_req_t *r, char sha[65])
{
    char got[65] = "", want[65], msg[256];
    uint8_t mac[32];
    if (!nonce[0] || httpd_req_get_hdr_value_str(r, "X-Sha", sha, 65) != ESP_OK ||
        httpd_req_get_hdr_value_str(r, "X-Auth", got, 65) != ESP_OK || strlen(got) != 64) return false;
    int n = snprintf(msg, sizeof msg, "%s\n%s\n%s", nonce, r->uri, sha);
    nonce[0] = 0;                       // one use
    if (n >= (int)sizeof msg) return false;
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t *)FIFI_KEY, strlen(FIFI_KEY),
                    (const uint8_t *)msg, n, mac);
    hex(mac, 32, want);
    uint8_t d = 0;
    for (int i = 0; i < 64; i++) d |= want[i] ^ got[i];
    if (d) return false;
    wifi_awake();                       // quick answers while the PC is working with her
    return true;
}
static int recv_some(httpd_req_t *r, char *b, int n)
{
    for (int i = 0; i < 4; i++) {
        int k = httpd_req_recv(r, b, n);
        if (k != HTTPD_SOCK_ERR_TIMEOUT) return k;
    }
    return -1;
}
// whole body into memory + checked; NULL = already answered
static uint8_t *body_in(httpd_req_t *r)
{
    char sha[65] = "", is[65];
    uint8_t h[32];
    if (!signed_ok(r, sha)) { fail(r, "403 Forbidden", "bad signature"); return NULL; }
    if (r->content_len > BODY_MAX) { fail(r, "413 Payload Too Large", "too long"); return NULL; }
    uint8_t *b = malloc(r->content_len + 1);
    if (!b) { fail(r, "500 Internal Server Error", "no memory"); return NULL; }
    for (size_t p = 0; p < r->content_len;) {
        int k = recv_some(r, (char *)b + p, r->content_len - p);
        if (k <= 0) { free(b); fail(r, "400 Bad Request", "body cut off"); return NULL; }
        p += k;
    }
    mbedtls_sha256(b, r->content_len, h, 0);
    hex(h, 32, is);
    if (strcmp(sha, is)) { free(b); fail(r, "400 Bad Request", "body damaged"); return NULL; }
    return b;
}

// ---- handlers ----
static esp_err_t h_status(httpd_req_t *r)
{
    char s[512], sha[17];
    const esp_app_desc_t *d = esp_app_get_description();
    hex(d->app_elf_sha256, 8, sha);
    wifi_ap_record_t ap = {0};
    esp_wifi_sta_get_ap_info(&ap);
    body_t b = link_body();
    wifi_state_t w = wifi_state();
    bool spot = w.what == W_SPOT_START || w.what == W_SPOT;
    snprintf(s, sizeof s,
             "{\"app\":\"%s\",\"slot\":\"%s\",\"trial\":%s,\"up_s\":%lld,\"reset\":%d,\"ip\":\"%s\",\"net\":\"%s\",\"rssi\":%d,"
             "\"theme\":\"%s\",\"heap\":%u,\"body\":{\"answers\":%s,\"online\":%s,\"state\":%d,\"mv\":%d,\"reads_ok\":%u,\"reads_bad\":%u,\"resent\":%u}}",
             sha, esp_ota_get_running_partition()->label, pending ? "true" : "false",
             esp_timer_get_time() / 1000000, (int)esp_reset_reason(), w.ip, spot ? "hotspot" : "home", ap.rssi, theme_name(), (unsigned)esp_get_free_internal_heap_size(),
             b.answers ? "true" : "false", b.online ? "true" : "false", b.state, b.mv, b.ok, b.bad, b.resent);
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_sendstr(r, s);
}
static esp_err_t h_nonce(httpd_req_t *r)
{
    uint8_t b[16];
    esp_fill_random(b, 16);
    hex(b, 16, nonce);
    return httpd_resp_sendstr(r, nonce);
}
static esp_err_t h_log(httpd_req_t *r)
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    free(b);
    char *c = ring ? heap_caps_malloc(LOG_N, MALLOC_CAP_SPIRAM) : NULL;
    if (!c) return fail(r, "500 Internal Server Error", "no memory");
    size_t w = ring_w, n = w < LOG_N ? w : LOG_N;
    for (size_t i = 0; i < n; i++) c[i] = ring[(w - n + i) % LOG_N];
    esp_err_t e = httpd_resp_send(r, c, n);
    free(c);
    return e;
}
static esp_err_t ota_take(httpd_req_t *r, const char *sha)
{
    char is[65];
    const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
    if (!p || r->content_len < 1024 || r->content_len > p->size) return fail(r, "400 Bad Request", "wrong size");
    esp_ota_handle_t h;
    char *b = heap_caps_malloc(4096, MALLOC_CAP_INTERNAL);
    if (!b) return fail(r, "500 Internal Server Error", "no memory");
    if (esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &h) != ESP_OK) { free(b); return fail(r, "500 Internal Server Error", "can't start"); }
    ESP_LOGI(TAG, "receiving %u bytes into %s", (unsigned)r->content_len, p->label);
    mbedtls_sha256_context c;
    mbedtls_sha256_init(&c);
    mbedtls_sha256_starts(&c, 0);
    const char *err = NULL;
    for (size_t n = 0; n < r->content_len && !err;) {
        int k = recv_some(r, b, r->content_len - n < 4096 ? r->content_len - n : 4096);
        if (k <= 0) { err = "transfer cut off"; break; }
        mbedtls_sha256_update(&c, (uint8_t *)b, k);
        if (esp_ota_write(h, b, k) != ESP_OK) err = "flash write failed";
        n += k;
    }
    uint8_t d[32];
    mbedtls_sha256_finish(&c, d);
    mbedtls_sha256_free(&c);
    free(b);
    hex(d, 32, is);
    if (!err && strcmp(is, sha)) err = "firmware damaged on the way";
    if (err) { esp_ota_abort(h); return fail(r, "400 Bad Request", err); }
    if (esp_ota_end(h) != ESP_OK || esp_ota_set_boot_partition(p) != ESP_OK) return fail(r, "400 Bad Request", "not a valid firmware");
    ESP_LOGI(TAG, "new firmware in %s, restarting", p->label);
    httpd_resp_sendstr(r, "ok");
    leave_soon(esp_restart);
    return ESP_OK;
}
static esp_err_t h_ota(httpd_req_t *r)
{
    char sha[65] = "";
    if (!signed_ok(r, sha)) return fail(r, "403 Forbidden", "bad signature");
    if (ota_in) return fail(r, "409 Conflict", "she's about to restart");
    if (pending) return fail(r, "409 Conflict", "the running firmware isn't confirmed yet");
    ota_in = true;                              // before the look: her own screen looks at this one before it starts her
    if (busy()) { ota_in = false; return fail(r, "409 Conflict", "she's moving"); }
    esp_err_t e = ota_take(r, sha);
    if (e != ESP_OK) update_failed();           // whatever it was: everything works again
    return e;
}
static esp_err_t h_confirm(httpd_req_t *r)
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    free(b);
    if (ota_in) return fail(r, "409 Conflict", "she's about to restart");
    if (pending) {
        if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return fail(r, "500 Internal Server Error", "can't confirm");
        esp_timer_stop(confirm_t);
        pending = false;
        ESP_LOGI(TAG, "firmware confirmed");
    }
    return httpd_resp_sendstr(r, "ok");
}
static esp_err_t h_rollback(httpd_req_t *r)
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    free(b);
    if (ota_in) return fail(r, "409 Conflict", "she's about to restart");
    if (!esp_ota_check_rollback_is_possible()) return fail(r, "409 Conflict", "no older firmware");
    ota_in = true;
    if (busy()) { ota_in = false; return fail(r, "409 Conflict", "she's moving"); }
    httpd_resp_sendstr(r, "ok");
    leave_soon(back);
    return ESP_OK;
}
static esp_err_t h_enter(httpd_req_t *r)
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    free(b);
    if (ota_in) return fail(r, "409 Conflict", "she's about to restart");
    uint32_t was = body_until;
    body_came_for(13);                          // before too: getting there can take 12 s
    if (busy()) { body_until = was; return fail(r, "409 Conflict", "she's moving"); }
    if (!link_enter_updater()) {
        update_failed();
        return fail(r, "409 Conflict", "the Pico didn't go into its updater (motors on, or no boot.py / updater.py?)");
    }
    body_came();
    return httpd_resp_sendstr(r, "ok");
}
static esp_err_t h_face(httpd_req_t *r)           // a face or a screen, see screens_command
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    b[r->content_len] = 0;
    bool ok = false, got = bsp_display_lock(1000);
    if (got) { ok = screens_command((char *)b); bsp_display_unlock(); }
    free(b);
    return ok ? httpd_resp_sendstr(r, "ok") : fail(r, "400 Bad Request", got ? "no such face or screen" : "the display is busy or stuck");
}
static esp_err_t h_body(httpd_req_t *r)
{
    uint8_t *b = body_in(r);
    if (!b) return ESP_FAIL;
    uint8_t *o = malloc(BODY_MAX * 2);          // an answer can be longer than its request
    if (!o) { free(b); return fail(r, "500 Internal Server Error", "no memory"); }
    size_t n = 0;
    bool ok = true;
    for (size_t p = 0; p < r->content_len && ok;) {
        uint8_t len = b[p];
        body_came();
        ok = len > 0 && len <= LINK_REQ && p + 1 + len <= r->content_len && n + 1 + LINK_ANS <= BODY_MAX * 2;
        int k = ok ? link_rpc(b + p + 1, len, o + n + 1) : -1;
        if (k < 0) { ok = false; break; }
        o[n] = k;
        n += 1 + k;
        p += 1 + len;
        if (o[n - k] != 0) break;               // the Pico said no: stop here, the PC reads why
    }
    body_came();
    free(b);
    httpd_resp_set_type(r, "application/octet-stream");
    if (!ok) httpd_resp_set_hdr(r, "X-Link", "lost");
    esp_err_t e = httpd_resp_send(r, (char *)o, n);
    free(o);
    return e;
}

// ---- the phone page ----
extern const uint8_t page_a[] asm("_binary_page_html_gz_start"), page_z[] asm("_binary_page_html_gz_end");
extern const uint8_t inter_a[] asm("_binary_inter_woff2_start"), inter_z[] asm("_binary_inter_woff2_end");
extern const uint8_t grot_a[] asm("_binary_grotesk_woff_start"), grot_z[] asm("_binary_grotesk_woff_end");
static esp_err_t h_page(httpd_req_t *r)
{
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");          // no other page may put her buttons inside itself
    return httpd_resp_send(r, (const char *)page_a, page_z - page_a);
}
static esp_err_t h_font(httpd_req_t *r)
{
    bool two = r->uri[5] == '2';
    httpd_resp_set_type(r, two ? "font/woff" : "font/woff2");
    httpd_resp_set_hdr(r, "Cache-Control", "max-age=31536000");
    return two ? httpd_resp_send(r, (const char *)grot_a, grot_z - grot_a) : httpd_resp_send(r, (const char *)inter_a, inter_z - inter_a);
}
// Only her own page may open the WebSocket: a website you visit could otherwise drive her through your browser.
static esp_err_t ws_check(httpd_req_t *r)
{
    char host[48] = "", origin[64] = "", want[64];
    httpd_req_get_hdr_value_str(r, "Host", host, sizeof host);
    httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof origin);
    snprintf(want, sizeof want, "http://%s", host);
    wifi_state_t w = wifi_state();                  // of this moment: at home and in her own network it differs
    bool hers = (w.ip[0] != '-' && !strcmp(host, w.ip)) || !strcmp(host, "fifi.local");       // "-" = she has no address
    if (hers && !strcmp(origin, want)) {
        // a phone whose WiFi goes in the middle of a message: another one's Stop waits for this one read. The other pages keep their 5 s
        const struct timeval t = {.tv_sec = 1};
        if (setsockopt(httpd_req_to_sockfd(r), SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t)) ESP_LOGW(TAG, "WebSocket: no timeout set");
        return ESP_OK;
    }
    ESP_LOGW(TAG, "WebSocket refused: host %s, origin %s", host, origin);
    return ESP_FAIL;
}
#define WS_MAX 800
#define BIG_MAX (MAPS_LINES_MAX > MAPS_IN_MAX ? MAPS_LINES_MAX : MAPS_IN_MAX)      // and the list: 1600
static esp_err_t ws_send(httpd_req_t *r, httpd_ws_type_t type, void *b, int n)
{
    httpd_ws_frame_t f = {.type = type, .payload = b, .len = n};
    return httpd_ws_send_frame(r, &f);
}
static esp_err_t ws_r(httpd_req_t *r, maps_r how, int i)          // i -1 = without a number
{
    static const char *const R[] = {"ok", "moving", "busy", "full", "old", "bad"};
    char s[40];
    int n = snprintf(s, sizeof s, how == M_OK && i >= 0 ? "{\"r\":\"%s\",\"i\":%d}" : "{\"r\":\"%s\"}", R[how], i);
    return ws_send(r, HTTPD_WS_TYPE_TEXT, s, n);
}
// Her maps and saved lines. "n" = the list; "n,i" = map i ("D"); "u,i" use, "x,i" delete, "c,i" copy, "w" = a new one by driving, from here;
// "a,1,k" = she stands on start point k, "a,2" = she hasn't moved, "a,3" = she stands in the dock, "a,4" = the dock is where she stands; "k" = her lines ("L"), "y,slot" = delete one. big: BIG_MAX bytes.
// false = none of these
static bool ws_maps(httpd_req_t *r, const char *s, uint8_t *big, esp_err_t *e)
{
    int i = -1;
    char more;
    bool one = !s[1], num = sscanf(s + 1, ",%d%c", &i, &more) == 1;       // "x" / "x,12" and nothing after it
    if (!s[0] || !strchr("nuxcwaky", s[0])) return false;
    maps_r how = M_BAD;
    if (s[0] == 'n' && one) { *e = ws_send(r, HTTPD_WS_TYPE_TEXT, big, maps_list((char *)big, MAPS_LIST_MAX)); return true; }
    if (s[0] == 'k' && one) { *e = ws_send(r, HTTPD_WS_TYPE_BINARY, big, maps_lines(big)); return true; }
    if (s[0] == 'n' && num) {
        int n = maps_get(i, big);
        if (n) { *e = ws_send(r, HTTPD_WS_TYPE_BINARY, big, n); return true; }
    } else if (s[0] == 'u' && num) how = maps_use(i);
    else if (s[0] == 'x' && num) how = maps_delete(i);
    else if (s[0] == 'c' && num) how = maps_copy(i);
    else if (s[0] == 'w' && one) how = maps_new_here();
    else if (s[0] == 'y' && num) how = maps_line_delete(i);
    else if (sscanf(s, "a,1,%d%c", &i, &more) == 1) how = maps_put(i);
    else if (!strcmp(s, "a,3")) how = maps_put_dock();
    else if (!strcmp(s, "a,4")) how = maps_dock_here();
    else if (!strcmp(s, "a,2")) how = moving() || map_info().nav == NAV_GOING ? M_MOVING : map_same() ? M_OK : M_BAD;
    *e = ws_r(r, how, -1);          // an old page's "a,0" and "a,1" end here: bad, and nothing has happened
    return true;
}
// What's in her. "l" = the list; "lp,KIND" = one of these in, "lx,ID" = that one out, "ln,ID,NAME" = its name ("" = none), "l+,NAME" and "l-,NAME" = a
// preset more or less. Also while she moves. big: BIG_MAX bytes. false = none of these
static bool ws_load(httpd_req_t *r, const char *s, uint8_t *big, esp_err_t *e)
{
    if (s[0] != 'l') return false;
    if (!s[1]) { *e = ws_send(r, HTTPD_WS_TYPE_TEXT, big, load_json((char *)big, BIG_MAX)); return true; }
    maps_r how = M_BAD;
    const char *a = s[2] == ',' ? s + 3 : "";
    char *z = NULL;
    long id = a[0] >= '0' && a[0] <= '9' ? strtol(a, &z, 10) : 0;
    if (id > 65535) id = 0;
    if (s[1] == 'x' && id > 0 && !*z) how = load_take(id, BY_PHONE) ? M_OK : M_BAD;
    else if (s[1] == 'n' && id > 0 && *z == ',') how = load_rename(id, z + 1) ? M_OK : M_BAD;
    else if (s[1] == 'p' && a[0]) how = load_put("", a, BY_PHONE) ? M_OK : load_get().things >= LOAD_MAX ? M_FULL : M_BAD;
    else if (s[1] == '+' && a[0]) how = load_preset_add(a) ? M_OK : load_get().presets >= PRESET_MAX ? M_FULL : M_BAD;
    else if (s[1] == '-' && a[0]) how = load_preset_remove(a) ? M_OK : M_BAD;
    *e = ws_r(r, how, -1);
    return true;
}
// Her colour themes. "t" = the list; "t,use,ID"; "t,try,COLOURS" = show it, for 5 s from the last one; "t,end" = back; "t,save,I,COLOURS,NAME"
// (I 255 = a new one); "t,del,I". COLOURS = the six, 36 hex digits. Also while she moves. big: as above. false = none of these
static bool six_in(const char *s, six_t *c)
{
    if (strspn(s, "0123456789abcdefABCDEF") != 36) return false;
    for (unsigned k = 0, v; k < 18; k++) { sscanf(s + 2 * k, "%2x", &v); c->c[k / 3][k % 3] = v; }
    return true;
}
static bool ws_themes(httpd_req_t *r, const char *s, uint8_t *big, esp_err_t *e)
{
    int i, at = 0, to = -1;
    char more;
    six_t c;
    maps_r how = M_BAD;
    if (s[0] != 't') return false;
    if (!s[1]) { *e = ws_send(r, HTTPD_WS_TYPE_TEXT, big, themes_list((char *)big, THEMES_LIST_MAX)); return true; }
    if (!strncmp(s, "t,use,", 6)) how = themes_use(s + 6);
    else if (!strncmp(s, "t,try,", 6)) { if (six_in(s + 6, &c) && !s[42]) how = themes_try(&c); }
    else if (!strcmp(s, "t,end")) { themes_end(); how = M_OK; }
    else if (sscanf(s, "t,save,%d,%n", &i, &at) == 1 && at) { if (six_in(s + at, &c) && s[at + 36] == ',') how = themes_save(i, &c, s + at + 37, &to); }
    else if (sscanf(s, "t,del,%d%c", &i, &more) == 1) how = themes_delete(i);
    *e = ws_r(r, how, to);
    return true;
}
static esp_err_t h_ws(httpd_req_t *r)
{
    static char s[WS_MAX + 1];                      // one server task: one at a time
    static int driver = -1;                         // the phone that has the sticks
    static int64_t driver_at, awake;
    static uint64_t pushing;                        // phones (bits) that pushed a stick while her own screen had them or an update came in: first they let go
    static int16_t xy[ROUTE_MAX][2];
    static uint8_t *big;                            // maps and lines, in and out
    if (r->method == HTTP_GET) { pushing &= ~(1ULL << (httpd_req_to_sockfd(r) & 63)); return ESP_OK; }       // just connected
    httpd_ws_frame_t f = {0};
    if (httpd_ws_recv_frame(r, &f, 0) != ESP_OK) return ESP_FAIL;
    bool bin = f.type == HTTPD_WS_TYPE_BINARY;
    size_t max = bin ? MAPS_IN_MAX : WS_MAX;
    if (!f.final || (!bin && f.type != HTTPD_WS_TYPE_TEXT) || f.len > max) return ESP_FAIL;      // also a message in pieces
    if (!big) big = heap_caps_malloc(BIG_MAX, MALLOC_CAP_SPIRAM);
    if (!big) return ESP_FAIL;
    f.payload = bin ? big : (uint8_t *)s;
    if (f.len && httpd_ws_recv_frame(r, &f, max) != ESP_OK) return ESP_FAIL;
    int64_t now = esp_timer_get_time();
    if (now - awake > 10000000) {                   // quick answers while a phone is there
        awake = now;
        wifi_awake();
    }
    if (bin) {                                      // "D" = save this map, "R" = save this line
        int i = -1;
        maps_r how = !f.len ? M_BAD : big[0] == 'D' ? maps_save(big, f.len, &i) : big[0] == 'R' ? maps_line_save(big, f.len, &i) : M_BAD;
        return ws_r(r, how, i);
    }
    s[f.len] = 0;
    esp_err_t e;
    if (ws_maps(r, s, big, &e) || ws_themes(r, s, big, &e) || ws_load(r, s, big, &e)) return e;
    // "p" = just tell me; "d,throttle,steering,mode" (mode + 4 = safety off, + 8 * n = n * 20 mm/s); "s" = stop; "r,mode,x,y,x,y,..." in mm, from where she stands;
    // "g,mode,x,y" = find your own way there (map); "h,mode" = into the dock; "m" = what she has seen of the map, please (binary answer);
    // "v,0..100,0|1" = volume (1 = say it, not while she moves); "b,10..100" = brightness; "z,0|1" = sleep when left alone, "zm,1..20" = after so many minutes. Any phone may set them
    int me = httpd_req_to_sockfd(r);
    bool mine = driver == me || now - driver_at > 1500000, refused = false;
    int a, b, c;
    if (s[0] == 'm') {
        static uint8_t *o;
        if (!o) o = heap_caps_malloc(MAP_PACK_MAX, MALLOC_CAP_SPIRAM);
        if (!o) return ESP_FAIL;
        return ws_send(r, HTTPD_WS_TYPE_BINARY, o, map_pack(o));
    }
    const uint64_t bit = 1ULL << (me & 63);
    bool stick = sscanf(s, "d,%d,%d", &a, &b) == 2, held = step_held(), shut = held || no_orders();
    if (stick && !a && !b) pushing &= ~bit; else if (stick && shut) pushing |= bit;
    if (s[0] == 's') { map_stop(); step_stop(); link_drive(0, 0, 255); link_send(CMD_STOP, 0); }       // anybody may stop her
    else if (shut && s[0] && strchr("drgh", s[0])) refused = !stick;       // the arrows are open on her own screen, or an update comes in: no phone moves her
    else if (stick && pushing & bit) {}
    else if (s[0] == 'd' && sscanf(s, "d,%d,%d,%d", &a, &b, &c) == 3 && abs(a) <= 100 && abs(b) <= 100 && c > 0 && c < 255 && ((c & 3) == 1 || (c & 3) == 2)) {
        if (mine) {
            if (a || b || driver == me) { driver = me; driver_at = now; }
            link_drive(a, b, c);
        }
    } else if (s[0] == 'r' && (s[2] == '1' || s[2] == '2')) {
        int n = 0;
        char *q = s + 3;
        while (*q == ',' && n < ROUTE_MAX) {
            long x = strtol(q + 1, &q, 10);
            if (*q != ',') break;
            long y = strtol(q + 1, &q, 10);
            if (labs(x) > 10000 || labs(y) > 10000) break;
            xy[n][0] = x; xy[n++][1] = y;
        }
        map_stop();
        map_blind(false);
        refused = !mine || *q || moving() || !link_path(xy, n, s[2] - '0');
    } else if (s[0] == 'g' && sscanf(s, "g,%d,%d,%d", &c, &a, &b) == 3 && (c == 1 || c == 2) && abs(a) < 5000 && abs(b) < 5000)
        refused = !mine || moving() || !map_go(a, b, c);
    else if (!strcmp(s, "h,1") || !strcmp(s, "h,2"))
        refused = !mine || moving() || !map_dock(s[2] - '0');
    else if (s[0] == 'v' && sscanf(s, "v,%d,%d", &a, &b) == 2 && a >= 0 && a <= 100 && (b == 0 || b == 1)) settings_volume(a, b && !moving());
    else if (s[0] == 'b' && sscanf(s, "b,%d", &a) == 1 && a >= 10 && a <= 100) settings_light(a);
    else if (!strcmp(s, "z,0") || !strcmp(s, "z,1")) settings_sleep(s[2] == '1');
    else if (s[0] == 'z' && sscanf(s, "zm,%d%c", &a, &(char){0}) == 1 && a >= 1 && a <= WAIT_MAX) settings_wait(a);
    if (!held && s[0] && strchr("drgh", s[0]) && step_held()) {     // they opened in the middle of this: what was let through is taken back
        map_stop();
        link_drive(0, 0, 255);
        if (stick) pushing |= a || b ? bit : 0; else { link_send(CMD_STOP, 0); refused = true; }
    }
    body_t k = link_body();
    map_info_t i = map_info();
    settings_t set = settings_get();
    maps_state_t m = maps_state();
    themes_state_t t = themes_state();
    int n = snprintf(s, sizeof s,
                     "{\"on\":%d,\"st\":%d,\"f\":%d,\"mv\":%d,\"pc\":%d,\"ch\":%d,\"ld\":%u,\"x\":%d,\"y\":%d,\"h\":%d,\"v\":%d,\"fr\":%d,\"l\":%d,\"r\":%d,"
                     "\"why\":%d,\"tof\":%d,\"busy\":%d,\"no\":%d,\"th\":\"%s\",\"tv\":%u,\"tc\":\"%s\","
                     "\"lost\":%d,\"nav\":%d,\"tr\":%d,\"bx\":%d,\"by\":%d,\"ver\":%u,\"vol\":%d,\"li\":%d,\"nap\":%d,\"nm\":%d,"
                     "\"map\":%d,\"rev\":%u,\"lv\":%u,\"learn\":%d,\"kp\":%d,\"sv\":%d,\"dk\":%d,\"td\":%d,\"let\":%d,\"scr\":%d}",
                     k.online, k.state, face_now(), k.mv, k.mv > 3000 ? battery_percent() : -1, k.online && k.mv > 3000 && battery_charging(), load_rev(), i.x, i.y, i.h, k.speed, k.front, k.left, k.right,
                     k.why, k.flags & 1, !mine, refused, t.id, t.tv, t.c, i.lost, i.nav, i.tries, i.bx, i.by, i.ver, set.volume, set.light, set.sleep, set.wait,
                     m.cur, m.rev, m.lv, m.learn, i.lost && i.same_ok, m.unsaved, i.has_dock, i.to_dock, !!(pushing & bit), step_held());
    return ws_send(r, HTTPD_WS_TYPE_TEXT, s, n);
}

void net_start(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    wifi_start();
    ESP_ERROR_CHECK(mdns_init());
    mdns_hostname_set("fifi");
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);

    httpd_config_t h = HTTPD_DEFAULT_CONFIG();
    h.stack_size = 8192;
    h.max_uri_handlers = 16;
    h.lru_purge_enable = true;
    httpd_handle_t s;
    ESP_ERROR_CHECK(httpd_start(&s, &h));
    const httpd_uri_t u[] = {
        {"/status", HTTP_GET, h_status, NULL},          {"/nonce", HTTP_GET, h_nonce, NULL},
        {"/log", HTTP_GET, h_log, NULL},                {"/ota", HTTP_POST, h_ota, NULL},
        {"/ota/confirm", HTTP_POST, h_confirm, NULL},   {"/ota/rollback", HTTP_POST, h_rollback, NULL},
        {"/body/enter", HTTP_POST, h_enter, NULL},      {"/body", HTTP_POST, h_body, NULL},
        {"/face", HTTP_POST, h_face, NULL},
    };
    const httpd_uri_t page[] = {
        {.uri = "/", .method = HTTP_GET, .handler = h_page},
        {.uri = "/font", .method = HTTP_GET, .handler = h_font},
        {.uri = "/font2", .method = HTTP_GET, .handler = h_font},
        {.uri = "/ws", .method = HTTP_GET, .handler = h_ws, .is_websocket = true, .ws_pre_handshake_cb = ws_check},
    };
    for (size_t i = 0; i < sizeof page / sizeof page[0]; i++) ESP_ERROR_CHECK(httpd_register_uri_handler(s, &page[i]));
    for (size_t i = 0; i < sizeof u / sizeof u[0]; i++) ESP_ERROR_CHECK(httpd_register_uri_handler(s, &u[i]));
    appy_start(s);                      // with these it's 16 addresses: max_uri_handlers
}
