// Her side of the phone's messages on the PC: ws_check() and h_ws() as they are in net.c, with a pretend web server,
// maps and body around them that only note what they're asked. ws.sh builds and runs it.
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "map.h"
#include "maps.h"
#include "settings.h"
#include "wifi.h"

// ---- what they need from ESP-IDF
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define ESP_LOGW(tag, ...) (void)(tag)
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_malloc(n, c) malloc(n)
#define HTTP_GET 1
typedef enum { HTTPD_WS_TYPE_CONTINUE, HTTPD_WS_TYPE_TEXT, HTTPD_WS_TYPE_BINARY } httpd_ws_type_t;
typedef struct { bool final, fragmented; httpd_ws_type_t type; uint8_t *payload; size_t len; } httpd_ws_frame_t;
typedef struct { int method; httpd_ws_type_t type; bool final, cut; const void *data; size_t n; const char *host, *origin; } httpd_req_t;
static int64_t now_us = 10000000;
static int64_t esp_timer_get_time(void) { return now_us; }
static int sock[2];
static int httpd_req_to_sockfd(httpd_req_t *r) { return sock[0]; }
static esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *r, const char *k, char *out, size_t n)
{
    const char *v = !strcmp(k, "Host") ? r->host : r->origin;
    if (!v) return ESP_FAIL;
    snprintf(out, n, "%s", v);
    return strlen(v) < n ? ESP_OK : ESP_FAIL;
}
// as the real one: with no length yet it reads the head of the frame, then the rest if there's room
static esp_err_t httpd_ws_recv_frame(httpd_req_t *r, httpd_ws_frame_t *f, size_t max)
{
    if (!f->len) { f->type = r->type; f->final = r->final; f->len = r->n; }
    if (f->len > max) return max ? ESP_FAIL : ESP_OK;
    if (!f->len) return ESP_OK;
    if (r->cut) return ESP_FAIL;                // the WiFi went
    memcpy(f->payload, r->data, f->len);
    return ESP_OK;
}
static char out[MAPS_LINES_MAX + 1];
static int out_n, out_type, answers;
static esp_err_t httpd_ws_send_frame(httpd_req_t *r, httpd_ws_frame_t *f)
{
    memcpy(out, f->payload, f->len);
    out[f->len] = 0;
    out_n = f->len;
    out_type = f->type;
    answers++;
    return ESP_OK;
}

// ---- the rest of her: notes what it's asked, and says what the test wants
static char did[200];
static void note(const char *fmt, ...) { va_list a; va_start(a, fmt); int n = strlen(did); vsnprintf(did + n, sizeof did - n, fmt, a); va_end(a); }
static body_t body = {.online = true, .state = ST_IDLE};
static map_info_t mi;
static maps_r say;
static bool same = true;
body_t link_body(void) { return body; }
static bool moving(void) { return link_moving(link_body()); }
void link_send(uint8_t c, uint8_t a) { note("send%d ", c); }
void link_drive(int8_t t, int8_t s, uint8_t m) { note("drive%d,%d,%d ", t, s, m); }
bool link_path(const int16_t (*xy)[2], int n, uint8_t m) { note("path%d ", n); return true; }
map_info_t map_info(void) { return mi; }
void map_stop(void) { note("stop "); }
void map_blind(bool on) { }
bool map_go(int x, int y, uint8_t m) { note("go%d,%d ", x, y); return true; }
bool map_same(void) { note("same "); return same; }
int map_pack(uint8_t *o) { memset(o, 'M', MAP_PACK_MAX / 4); return 11; }
settings_t settings_get(void) { return (settings_t){70, 80}; }
void settings_volume(int p, bool s) { note("vol%d,%d ", p, s); }
void settings_light(int p) { note("light%d ", p); }
maps_r maps_save(const uint8_t *in, int len, int *i) { note("save%d ", len); if (say == M_OK) *i = 3; return say; }
maps_r maps_line_save(const uint8_t *in, int len, int *s) { note("line%d ", len); if (say == M_OK) *s = 2; return say; }
maps_r maps_use(int i) { note("use%d ", i); return say; }
maps_r maps_delete(int i) { note("delete%d ", i); return say; }
maps_r maps_copy(int i) { note("copy%d ", i); return say; }
maps_r maps_new_here(void) { note("new "); return say; }
maps_r maps_put(int k) { note("put%d ", k); return say; }
maps_r maps_put_dock(void) { note("put_dock "); return say; }
maps_r maps_dock_here(void) { note("dock_here "); return say; }
bool map_dock(uint8_t m) { note("dock%d ", m); return true; }
maps_r maps_line_delete(int s) { note("line_delete%d ", s); return say; }
int maps_list(char *o, int max) { memset(o, 'n', max - 1); o[max - 1] = 0; return max - 1; }
int maps_get(int i, uint8_t *o) { if (i != 2) return 0; memset(o, 'D', MAPDEF_MAX); return MAPDEF_MAX; }
int maps_lines(uint8_t *o) { memset(o, 'L', MAPS_LINES_MAX); return MAPS_LINES_MAX; }
maps_state_t maps_state(void) { return (maps_state_t){.cur = 4, .rev = 65535, .lv = 9, .learn = true, .unsaved = true}; }
static int face_now(void) { return 1; }
static int battery_percent(void) { return 50; }
static const char *theme_name(void) { return "appy"; }
void wifi_awake(void) { }
static wifi_state_t net = {W_HOME, 0, "192.168.1.5"};
wifi_state_t wifi_state(void) { return net; }
const char *wifi_password(void) { return "Secr3tPass"; }     // made up
static const char *TAG = "net";
static bool log_unused(void) { return TAG; }

// what h_status() needs
typedef struct { uint8_t app_elf_sha256[32]; } esp_app_desc_t;
typedef struct { const char *label; } esp_partition_t;
typedef struct { int8_t rssi; } wifi_ap_record_t;
static const esp_app_desc_t *esp_app_get_description(void) { static esp_app_desc_t d; return &d; }
static const esp_partition_t *esp_ota_get_running_partition(void) { static esp_partition_t p = {"ota_0"}; return &p; }
static void esp_wifi_sta_get_ap_info(wifi_ap_record_t *a) { a->rssi = -50; }
static int esp_reset_reason(void) { return 1; }
static uint32_t esp_get_free_internal_heap_size(void) { return 58000; }
static void hex(const uint8_t *in, int n, char *o) { for (int i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", in[i]); }
static bool pending;
static esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *t) { return ESP_OK; }
static esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { snprintf(out, sizeof out, "%s", s); return ESP_OK; }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat"   // int64_t is "long" here, "long long" on her
#include "net_status.inc"
#pragma GCC diagnostic pop
#include "net_ws.inc"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) printf("     did \"%s\", answer %d x %.300s\n", did, answers, out); bad += !ok; }
static bool frame(httpd_ws_type_t type, const void *d, size_t n, bool final, bool cut)      // false = the connection is closed
{
    uint8_t *own = malloc(n ? n : 1);           // exactly as long: reading past it is found
    if (n) memcpy(own, d, n);
    httpd_req_t r = {.type = type, .final = final, .cut = cut, .data = own, .n = n};
    did[0] = out[0] = 0;
    out_n = out_type = answers = 0;
    now_us += 100000;
    bool ok = h_ws(&r) == ESP_OK;
    free(own);
    if (answers != ok) { bad++; printf("FAIL %d answers to \"%.20s\", %s\n", answers, (const char *)d, ok ? "goes on" : "closed"); }
    return ok;
}
static bool text(const char *s) { return frame(HTTPD_WS_TYPE_TEXT, s, strlen(s), true, false); }
static bool is(const char *s, const char *want_did, const char *answer) { return text(s) && !strcmp(did, want_did) && out_type == HTTPD_WS_TYPE_TEXT && !strcmp(out, answer); }
static bool state(const char *s, const char *want_did) { return text(s) && !strcmp(did, want_did) && out_type == HTTPD_WS_TYPE_TEXT && !strncmp(out, "{\"on\":1,", 8) && out[out_n - 1] == '}'; }
#define OK "{\"r\":\"ok\"}"
#define BAD "{\"r\":\"bad\"}"

static bool opens(const char *host, const char *origin) { httpd_req_t r = {.method = HTTP_GET, .host = host, .origin = origin}; return ws_check(&r) == ESP_OK; }
static int patience(void) { struct timeval t = {0}; socklen_t n = sizeof t; getsockopt(sock[0], SOL_SOCKET, SO_RCVTIMEO, &t, &n); return t.tv_sec * 1000 + t.tv_usec / 1000; }
int main(void)
{
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sock) || !log_unused()) return 1;
    struct timeval five = {.tv_sec = 5};        // as the web server sets it
    setsockopt(sock[0], SOL_SOCKET, SO_RCVTIMEO, &five, sizeof five);
    check("another website's page, or none: refused", !opens("192.168.1.5", "http://evil.example") && !opens("evil.example", "http://evil.example") && !opens("192.168.1.5", NULL) && !opens(NULL, NULL) && patience() == 5000);
    check("her own page may open it", opens("192.168.1.5", "http://192.168.1.5") && opens("fifi.local", "http://fifi.local"));
    check("  a phone that's gone in the middle of a message holds up the others for 1 s, not 5", patience() == 1000);
    check("at home her own network's address is refused", !opens("192.168.4.1", "http://192.168.4.1"));
    net = (wifi_state_t){W_SPOT, 1, "192.168.4.1"};                  // the address is looked up at each new connection
    check("hotspot: 192.168.4.1 and fifi.local", opens("192.168.4.1", "http://192.168.4.1") && opens("fifi.local", "http://fifi.local"));
    check("  the home address, another website, no or an empty header: refused", !opens("192.168.1.5", "http://192.168.1.5") && !opens("192.168.4.1", "http://evil.example") &&
          !opens("evil.example", "http://evil.example") && !opens("192.168.4.2", "http://192.168.4.2") && !opens("192.168.4.1", NULL) && !opens(NULL, "http://192.168.4.1") &&
          !opens("192.168.4.1", "") && !opens("", "http://") && !opens("", ""));
    check("  Host and Origin have to be the same of the two, and exactly", !opens("192.168.4.1", "http://fifi.local") && !opens("fifi.local", "http://192.168.4.1") &&
          !opens("192.168.4.1", "https://192.168.4.1") && !opens("192.168.4.1", "http://192.168.4.1.evil.example") && !opens("192.168.4.10", "http://192.168.4.10"));
    net = (wifi_state_t){W_HOME_SEARCH, 0, "-"};
    check("no address: \"-\" and \"\" are nobody's", !opens("-", "http://-") && !opens("", "http://") && !opens("", "") && !opens(NULL, NULL) && !opens("192.168.4.1", "http://192.168.4.1"));
    static const struct { wifi_what what; const char *ip, *net; } S[] = {{W_HOME_SEARCH, "-", "home"}, {W_HOME, "192.168.1.5", "home"},
        {W_SPOT_START, "-", "hotspot"}, {W_SPOT, "192.168.4.1", "hotspot"}, {W_SPOT_FAILED, "-", "home"}};
    bool told = true;
    for (int i = 0; i < 5; i++) {
        char want[64];
        net = (wifi_state_t){.what = S[i].what}; strcpy(net.ip, S[i].ip);
        snprintf(want, sizeof want, "\"ip\":\"%s\",\"net\":\"%s\",\"rssi\":-50,", S[i].ip, S[i].net);
        httpd_req_t r = {.method = HTTP_GET};
        out[0] = 0;
        told = told && h_status(&r) == ESP_OK && strstr(out, want) && !strstr(out, wifi_password()) && out[strlen(out) - 1] == '}';
    }
    check("/status: home or hotspot (starting too), never the password", told);
    net = (wifi_state_t){W_HOME, 0, "192.168.1.5"};
    httpd_req_t hello = {.method = HTTP_GET};
    check("just connected: no answer", h_ws(&hello) == ESP_OK && !answers);

    check("p, nothing, and what she doesn't know: her state", state("p", "") && state("", "") && state("zz", ""));
    mi = (map_info_t){.lost = true, .same_ok = true}; text("p");
    check("  with her map in it", strstr(out, "\"map\":4,\"rev\":65535,\"lv\":9,\"learn\":1,\"kp\":1,\"sv\":1,\"dk\":0,\"td\":0}"));
    mi.same_ok = false; text("p"); bool no = strstr(out, "\"kp\":0"); mi = (map_info_t){.same_ok = true}; text("p");
    check("  \"she hasn't moved\" only when she's lost and the place is known", no && strstr(out, "\"kp\":0"));

    say = M_OK;
    check("a,0 and a,1 from an old page: bad, nothing done", is("a,0", "", BAD) && is("a,1", "", BAD) && is("a", "", BAD) && is("a,", "", BAD) && is("a,1,", "", BAD) && is("a,0,1", "", BAD));
    check("a,1,k and a,2", is("a,1,3", "put3 ", OK) && is("a,2", "same ", OK) && is("a,1,3,4", "", BAD) && is("a,1,x", "", BAD) && is("a,2,1", "", BAD));
    check("a,3 and a,4: the dock", is("a,3", "put_dock ", OK) && is("a,4", "dock_here ", OK) && is("a,5", "", BAD) && is("a,3,1", "", BAD));
    check("h: into the dock", state("h,1", "dock1 ") && state("h,2", "dock2 ") && state("h", "") && state("h,3", "") && state("h,1,2", ""));
    body.state = ST_ROUTE; check("  not while she moves", state("h,1", "") && strstr(out, "\"no\":1")); body.state = ST_IDLE;
    same = false; no = is("a,2", "same ", BAD); same = true; body.state = ST_DRIVE; no = no && is("a,2", "", "{\"r\":\"moving\"}"); body.state = ST_IDLE; mi.nav = NAV_GOING;
    check("  a,2 when it isn't possible", no && is("a,2", "", "{\"r\":\"moving\"}")); mi.nav = NAV_NONE;
    check("u, x, c, w, y", is("u,1", "use1 ", OK) && is("x,0", "delete0 ", OK) && is("c,9", "copy9 ", OK) && is("w", "new ", OK) && is("y,11", "line_delete11 ", OK));
    check("  without a number, or with more behind it: bad, nothing done", is("u", "", BAD) && is("x", "", BAD) && is("c,", "", BAD) && is("w,1", "", BAD) && is("y,1,2", "", BAD) && is("u,1x", "", BAD) && is("n,2x", "", BAD) && is("k,1", "", BAD) && is("nn", "", BAD));
    static const char *const WORD[] = {"ok", "moving", "busy", "full", "old", "bad"};
    bool all = true;
    for (int i = 0; i < 6; i++) { char want[32]; say = i; snprintf(want, sizeof want, "{\"r\":\"%s\"}", WORD[i]); all = all && is("u,1", "use1 ", want); }
    check("  every answer by its name", all); say = M_OK;
    check("n: the list", text("n") && out_type == HTTPD_WS_TYPE_TEXT && out_n == MAPS_LIST_MAX - 1);
    check("n,i: a map, or bad", text("n,2") && out_type == HTTPD_WS_TYPE_BINARY && out_n == MAPDEF_MAX && is("n,7", "", BAD) && is("n,-1", "", BAD));
    check("k: her lines, all of them", text("k") && out_type == HTTPD_WS_TYPE_BINARY && out_n == MAPS_LINES_MAX);
    check("m: what she has seen", text("m") && out_type == HTTPD_WS_TYPE_BINARY && out_n == 11);

    static uint8_t big[70000];
    big[0] = 'D';
    check("D: 5300 bytes are taken", frame(HTTPD_WS_TYPE_BINARY, big, MAPS_IN_MAX, true, false) && !strcmp(did, "save5300 ") && !strcmp(out, "{\"r\":\"ok\",\"i\":3}"));
    check("  one more, or far more: closed", !frame(HTTPD_WS_TYPE_BINARY, big, MAPS_IN_MAX + 1, true, false) && !did[0] && !frame(HTTPD_WS_TYPE_BINARY, big, sizeof big, true, false) && !did[0]);
    check("  the WiFi goes in the middle: closed, nothing saved", !frame(HTTPD_WS_TYPE_BINARY, big, 3000, true, true) && !did[0]);
    say = M_OLD; check("  refused: why, without a number", frame(HTTPD_WS_TYPE_BINARY, big, 60, true, false) && !strcmp(out, "{\"r\":\"old\"}")); say = M_OK;
    big[0] = 'R';
    check("R", frame(HTTPD_WS_TYPE_BINARY, big, 100, true, false) && !strcmp(did, "line100 ") && !strcmp(out, "{\"r\":\"ok\",\"i\":2}"));
    big[0] = 'p';
    check("binary of another kind, or empty: bad", frame(HTTPD_WS_TYPE_BINARY, big, 9, true, false) && !did[0] && !strcmp(out, BAD) && frame(HTTPD_WS_TYPE_BINARY, big, 0, true, false) && !did[0] && !strcmp(out, BAD));
    memset(big, 'p', sizeof big);
    check("text: 800 bytes, no more", frame(HTTPD_WS_TYPE_TEXT, big, WS_MAX, true, false) && !frame(HTTPD_WS_TYPE_TEXT, big, WS_MAX + 1, true, false));
    big[0] = 'D';
    check("a message in pieces: closed, nothing done", !frame(HTTPD_WS_TYPE_BINARY, big, 100, false, false) && !did[0] && !frame(HTTPD_WS_TYPE_CONTINUE, big, 100, true, false) && !did[0] &&
          !frame(HTTPD_WS_TYPE_TEXT, "u,1", 3, false, false) && !did[0]);
    check("a type that doesn't exist: closed", !frame((httpd_ws_type_t)5, "s", 1, true, false) && !did[0]);

    char stop[40]; snprintf(stop, sizeof stop, "stop drive0,0,255 send%d ", CMD_STOP);
    check("s stops her, as before", state("s", stop));
    now_us += 5000000;
    check("d, g, r, v, b as before", state("d,10,-5,1", "drive10,-5,1 ") && state("g,1,100,-50", "go100,-50 ") && state("r,1,0,0,10,10", "stop path2 ") && state("v,50,1", "vol50,1 ") && state("b,50", "light50 "));
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
