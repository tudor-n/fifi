// The display's side from a phone's message and a step of her own screen down to the wire, for tools/test_chain.py. Real: link.c, step.c,
// map.c, h_ws(), the updates and the restarts of net.c. Played here: the clock, the tasks, the wire (it ends in the Pico's own memory), the touch chip, her maps in flash
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include "chain_fake.h"
#include "load.h"
#include "map.h"
#include "maps.h"
#include "settings.h"
#include "step.h"
#include "themes.h"
#include "wifi.h"

// ---- the clock, and link.c's endless task on a stack of its own (as in link_test.c)
static int64_t now, wake, map_at;
static ucontext_t test_ctx, task_ctx, srv_ctx;
static void (*task_fn)(void *);
static char stack[1 << 18], srv_stack[1 << 18];
static bool in_srv;                         // the web server's task runs: one request at a time
static int64_t srv_wake = INT64_MAX;
int64_t esp_timer_get_time(void) { return now; }
static void srv_wait(int ms) { srv_wake = now + ms * 1000LL; swapcontext(&srv_ctx, &test_ctx); }
void vTaskDelay(int ms) { if (in_srv) { srv_wait(ms); return; } wake = now + ms * 1000LL; swapcontext(&task_ctx, &test_ctx); }
static void task_entry(void) { task_fn(NULL); }
void xTaskCreate(void (*f)(void *), const char *n, int size, void *arg, int prio, void *h)
{
    task_fn = f;
    getcontext(&task_ctx);
    task_ctx.uc_stack.ss_sp = stack;
    task_ctx.uc_stack.ss_size = sizeof stack;
    makecontext(&task_ctx, task_entry, 0);
}
static uint8_t qd[8][2]; static int qn, qsize;
QueueHandle_t xQueueCreate(int n, int size) { qsize = n; return qd; }
int xQueueSend(QueueHandle_t h, const void *c, int t) { if (!h) abort(); if (qn >= qsize) return 0; memcpy(qd[qn++], c, 2); return pdTRUE; }
int xQueueReceive(QueueHandle_t h, void *c, int t) { if (!qn) return 0; memcpy(c, qd[0], 2); memmove(qd[0], qd[1], 2 * --qn); return pdTRUE; }
int uxQueueMessagesWaiting(QueueHandle_t h) { return qn; }
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *d, uint32_t n)
{
    for (c = ~c; n--; ) { c ^= *d++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); }
    return ~c;
}

// ---- the wire
static uint8_t *pico;
int cut, no_sticks, touch_ok = 1;           // cut: nothing gets through. no_sticks: so many stick messages aren't taken
esp_err_t i2c_master_transmit(void *d, const uint8_t *w, int n, int ms)
{
    if (cut || (w[0] == 24 && no_sticks && no_sticks--)) return ESP_FAIL;
    memcpy(pico + w[0], w + 1, n - 1);
    return ESP_OK;
}
esp_err_t i2c_master_transmit_receive(void *d, const uint8_t *w, int wn, uint8_t *r, int n, int ms)
{
    if (cut) return ESP_FAIL;
    memcpy(r, pico + w[0], n);
    return ESP_OK;
}
bool touch_alive(void) { return touch_ok; }
void battery_feed(int mv, bool still, int64_t ms) { }

// ---- a phone: h_ws() as it is in net.c
typedef enum { HTTPD_WS_TYPE_CONTINUE, HTTPD_WS_TYPE_TEXT, HTTPD_WS_TYPE_BINARY } httpd_ws_type_t;
typedef struct { bool final, fragmented; httpd_ws_type_t type; uint8_t *payload; size_t len; } httpd_ws_frame_t;
typedef struct { int method, phone; const char *data; char *out; const char *uri; size_t content_len; } httpd_req_t;
#include <sys/socket.h>
#define HTTP_GET 1
#define WIFI_PS_NONE 0
#define esp_wifi_set_ps(x) (void)0
#define httpd_req_to_sockfd(r) ((r)->phone)
#define httpd_req_get_hdr_value_str(r, k, o, n) (void)(o)
static esp_err_t httpd_ws_recv_frame(httpd_req_t *r, httpd_ws_frame_t *f, size_t max)
{
    if (max) memcpy(f->payload, r->data, strlen(r->data));
    f->type = HTTPD_WS_TYPE_TEXT; f->final = true; f->len = strlen(r->data);
    return ESP_OK;
}
static esp_err_t httpd_ws_send_frame(httpd_req_t *r, httpd_ws_frame_t *f) { memcpy(r->out, f->payload, f->len); r->out[f->len] = 0; return ESP_OK; }

// ---- updates and restarts, as they are in net.c, with a pretend flash
typedef struct { void (*f)(void *); int64_t at; } timer_t_;
typedef timer_t_ *esp_timer_handle_t;
typedef struct { void (*callback)(void *); const char *name; } esp_timer_create_args_t;
static timer_t_ timers[4];
static int timers_n;
static esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *t) { timers[timers_n] = (timer_t_){a->callback, INT64_MAX}; *t = &timers[timers_n++]; return ESP_OK; }
static esp_err_t esp_timer_start_once(esp_timer_handle_t t, int64_t us) { if (t->at != INT64_MAX) return ESP_FAIL; t->at = now + us; return ESP_OK; }
static esp_err_t esp_timer_stop(esp_timer_handle_t t) { t->at = INT64_MAX; return ESP_OK; }
int cut_off, no_rollback, on_trial, dead;      // cut_off: the upload ends in the middle. dead: the display restarts, nothing of it runs any more
static void esp_restart(void) { dead = 1; }
static void esp_ota_mark_app_invalid_rollback_and_reboot(void) { if (!no_rollback) esp_restart(); }
static esp_err_t esp_ota_mark_app_valid_cancel_rollback(void) { return ESP_OK; }
static bool esp_ota_check_rollback_is_possible(void) { return true; }
typedef struct { size_t size; const char *label; } esp_partition_t;
typedef enum { ESP_OTA_IMG_VALID, ESP_OTA_IMG_PENDING_VERIFY } esp_ota_img_states_t;
typedef int esp_ota_handle_t, mbedtls_sha256_context;
static const esp_partition_t PART = {4 << 20, "ota_1"};
#define esp_ota_get_running_partition() (&PART)
#define esp_ota_get_next_update_partition(x) (&PART)
static esp_err_t esp_ota_get_state_partition(const esp_partition_t *p, esp_ota_img_states_t *s) { *s = on_trial; return ESP_OK; }
#define OTA_WITH_SEQUENTIAL_WRITES 0
#define esp_ota_begin(p, how, h) (*(h) = 1, ESP_OK)
#define esp_ota_write(h, b, n) ((void)(h), ESP_OK)
#define esp_ota_end(h) ((void)(h), ESP_OK)
#define esp_ota_set_boot_partition(p) ESP_OK
#define esp_ota_abort(h) (void)(h)
#define mbedtls_sha256_init(c) (void)(c)
#define mbedtls_sha256_starts(c, x) (void)(c)
#define mbedtls_sha256_update(c, b, n) (void)(c)
#define mbedtls_sha256_finish(c, d) memset(d, 0, 32)
#define mbedtls_sha256_free(c) (void)(c)
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define LOG_N 16
#define CONFIRM_S 12                        // (180 on her)
typedef int (*vprintf_like_t)(const char *, va_list);
static char *ring;
static vprintf_like_t old_vprintf;
static int log_tee(const char *f, va_list a) { return 0; }
static vprintf_like_t esp_log_set_vprintf(vprintf_like_t f) { return f; }
static const char *TAG = "net";
char said[100];                             // the last answer to the PC
static void hex(const uint8_t *b, int n, char *o) { strcpy(o, "sum"); }
static bool signed_ok(httpd_req_t *r, char sha[65]) { strcpy(sha, "sum"); return true; }
static esp_err_t fail(httpd_req_t *r, const char *status, const char *msg) { snprintf(said, sizeof said, "%s: %s", status, msg); return ESP_FAIL; }
static esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { snprintf(said, sizeof said, "%s", s); return ESP_OK; }
static uint8_t *body_in(httpd_req_t *r) { return calloc(1, 1); }
static int recv_some(httpd_req_t *r, char *b, int n) { srv_wait(100); return cut_off ? -1 : n; }
#include "net_leave.inc"
#include "net_ota.inc"
settings_t settings_get(void) { return (settings_t){100, 100, 1, 3}; }
void settings_volume(int p, bool s) { }
void settings_light(int p) { }
void settings_sleep(bool on) { }
void settings_wait(int m) { }
maps_r maps_save(const uint8_t *in, int len, int *i) { return M_BAD; }
maps_r maps_line_save(const uint8_t *in, int len, int *s) { return M_BAD; }
maps_r maps_use(int i) { return M_BAD; }
maps_r maps_delete(int i) { return M_BAD; }
maps_r maps_copy(int i) { return M_BAD; }
maps_r maps_new_here(void) { return M_BAD; }
maps_r maps_put(int k) { return M_BAD; }
maps_r maps_put_dock(void) { return M_BAD; }
maps_r maps_dock_here(void) { return M_BAD; }
maps_r maps_line_delete(int s) { return M_BAD; }
int maps_list(char *o, int max) { return 0; }
int maps_get(int i, uint8_t *o) { return 0; }
int maps_lines(uint8_t *o) { return 0; }
maps_state_t maps_state(void) { return (maps_state_t){0}; }
static int face_now(void) { return 0; }
static int battery_percent(void) { return 50; }
static bool battery_charging(void) { return false; }
const char *theme_name(void) { return "appy"; }
themes_state_t themes_state(void) { return (themes_state_t){"appy", 0, ""}; }     // colours don't drive
maps_r themes_use(const char *id) { return M_OK; }
maps_r themes_try(const six_t *c) { return M_OK; }
void themes_end(void) {}
maps_r themes_save(int i, const six_t *c, const char *name, int *to) { return M_BAD; }
maps_r themes_delete(int i) { return M_BAD; }
int themes_list(char *o, int max) { return snprintf(o, max, "{}"); }
unsigned load_rev(void) { return 1; }                  // what's in her doesn't drive either
load_t load_get(void) { return (load_t){0}; }
bool load_put(const char *n, const char *k, int by) { return false; }
bool load_take(uint16_t id, int by) { return false; }
bool load_rename(uint16_t id, const char *n) { return false; }
bool load_preset_add(const char *n) { return false; }
bool load_preset_remove(const char *n) { return false; }
int load_json(char *o, int max) { return snprintf(o, max, "{}"); }
void wifi_awake(void) {}
wifi_state_t wifi_state(void) { return (wifi_state_t){W_HOME, 0, "192.168.1.5"}; }
// her arrows open in the middle of a phone's message: 1 = right after it looked whether they are, 2 = after its order, before it looks again
int opens_in;
void t_open(void)                           // as drive_open()
{
    step_hold(true);
    if (moving() || map_info().nav == NAV_GOING) { map_stop(); link_send(CMD_STOP, 0); }
}
static bool looks(void)
{
    if (opens_in == 2 && ++opens_in) return step_held();
    if (opens_in == 3) { opens_in = 0; t_open(); return step_held(); }
    bool was = step_held();
    if (opens_in == 1) { opens_in = 0; t_open(); }
    return was;
}
#define step_held looks
#include "net_ws.inc"
#undef step_held

// ---- the test
bool t_init(uint8_t *memory)
{
    static const mapdef_t D = {.starts = 1, .learn = true, .has_dock = true, .dock = {-350, 0, 0}};
    pico = memory;
    (void)ws_check; (void)old_vprintf;
    net_early();
    if (!map_init()) return false;
    map_shapes(&D);
    link_start();
    return true;
}
static int want_req;
static char pile[60][40];
static int pile_n;
bool t_ws(int phone, const char *s, char *out);
static void srv_entry(void)
{
    static esp_err_t (*const DO[])(httpd_req_t *) = {h_ota, h_rollback, h_enter, h_confirm};
    httpd_req_t r = {.uri = "/", .content_len = 4096 * 20};        // 2 s of it
    DO[want_req](&r);
    srv_wake = INT64_MAX;
}
static void srv_run(void)
{
    srv_wake = INT64_MAX;
    in_srv = true;
    swapcontext(&test_ctx, &srv_ctx);
    in_srv = false;
    if (srv_wake == INT64_MAX) { char out[900]; int n = pile_n; pile_n = 0; for (int i = 0; i < n; i++) t_ws(5, pile[i], out); }
}
void t_req(int what)                        // from the PC: 0 a new firmware, 1 back to the old one, 2 the Pico into its updater, 3 keep this one
{
    want_req = what; said[0] = 0;
    getcontext(&srv_ctx);
    srv_ctx.uc_stack.ss_sp = srv_stack; srv_ctx.uc_stack.ss_size = sizeof srv_stack; srv_ctx.uc_link = &test_ctx;
    makecontext(&srv_ctx, srv_entry, 0);
    srv_run();
}
void t_run(int64_t us)                      // up to this moment: link.c's rounds, map_task every 100 ms
{
    pico[0] = 0xF1;                         // "it's her": updater.py writes that as it starts
    while (!dead) {
        int64_t at = wake;
        timer_t_ *t = NULL;
        if (map_at < at) at = map_at;
        if (srv_wake < at) at = srv_wake;
        for (int i = 0; i < timers_n; i++) if (timers[i].at < at) { t = &timers[i]; at = t->at; }
        if (at > us) break;
        now = at > now ? at : now;
        if (t) { t->at = INT64_MAX; t->f(NULL); }
        else if (at == wake) swapcontext(&test_ctx, &task_ctx);
        else if (at == map_at) { map_at += 100000; map_tick(); }
        else srv_run();
    }
    now = us;
}
bool t_put(void) { return map_put((spot_t){0, 0, 0}); }       // she's on the map, at 0, 0
bool t_ws(int phone, const char *s, char *out)
{
    if (srv_wake != INT64_MAX) { if (pile_n < 60) snprintf(pile[pile_n++], 40, "%s", s); return false; }      // the server's busy: it waits its turn
    httpd_req_t r = {.phone = phone, .data = s, .out = out};
    return h_ws(&r) == ESP_OK;
}
void t_info(int *o) { step_t i = step_info(); o[0] = i.what; o[1] = i.why; o[2] = i.done; o[3] = map_info().nav; o[4] = map_info().lost; }
void t_step_past(int mm)                     // a step that had looked at the update just before it came
{
    bool was = ota_in;
    ota_in = false;
    step_hold(true);
    step_go(STEP_FWD, mm, step_stops());
    ota_in = was;
}
