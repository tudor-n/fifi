// The display's side from a phone's message and a step of her own screen down to the wire, for tools/test_chain.py. Real: link.c, step.c,
// map.c, h_ws() of net.c. Played here: the clock, the tasks, the wire (it ends in the Pico's own memory), the touch chip, her maps in flash
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include "chain_fake.h"
#include "map.h"
#include "maps.h"
#include "settings.h"
#include "step.h"
#include "themes.h"
#include "wifi.h"

// ---- the clock, and link.c's endless task on a stack of its own (as in link_test.c)
static int64_t now, wake, map_at;
static ucontext_t test_ctx, task_ctx;
static void (*task_fn)(void *);
static char stack[1 << 18];
int64_t esp_timer_get_time(void) { return now; }
void vTaskDelay(int ms) { wake = now + ms * 1000LL; swapcontext(&task_ctx, &test_ctx); }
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
int xQueueSend(QueueHandle_t h, const void *c, int t) { if (qn >= qsize) return 0; memcpy(qd[qn++], c, 2); return pdTRUE; }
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
typedef struct { int method, phone; const char *data; char *out; } httpd_req_t;
#include <sys/socket.h>
#define HTTP_GET 1
#define WIFI_PS_NONE 0
#define esp_wifi_set_ps(x) (void)0
#define esp_timer_stop(t) (void)0
#define esp_timer_start_once(t, us) (void)0
#define httpd_req_to_sockfd(r) ((r)->phone)
#define httpd_req_get_hdr_value_str(r, k, o, n) (void)(o)
static esp_err_t httpd_ws_recv_frame(httpd_req_t *r, httpd_ws_frame_t *f, size_t max)
{
    if (max) memcpy(f->payload, r->data, strlen(r->data));
    f->type = HTTPD_WS_TYPE_TEXT; f->final = true; f->len = strlen(r->data);
    return ESP_OK;
}
static esp_err_t httpd_ws_send_frame(httpd_req_t *r, httpd_ws_frame_t *f) { memcpy(r->out, f->payload, f->len); r->out[f->len] = 0; return ESP_OK; }
static bool moving(void) { return link_moving(link_body()); }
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
const char *theme_name(void) { return "appy"; }
themes_state_t themes_state(void) { return (themes_state_t){"appy", 0, ""}; }     // colours don't drive
maps_r themes_use(const char *id) { return M_OK; }
maps_r themes_try(const six_t *c) { return M_OK; }
void themes_end(void) {}
maps_r themes_save(int i, const six_t *c, const char *name, int *to) { return M_BAD; }
maps_r themes_delete(int i) { return M_BAD; }
int themes_list(char *o, int max) { return snprintf(o, max, "{}"); }
void wifi_awake(void) {}
wifi_state_t wifi_state(void) { return (wifi_state_t){W_HOME, 0, "192.168.1.5"}; }
static const char *TAG = "net";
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
    (void)ws_check;
    if (!map_init()) return false;
    map_shapes(&D);
    link_start();
    return true;
}
void t_run(int64_t us)                      // up to this moment: link.c's rounds, map_task every 100 ms
{
    pico[0] = 0xF1;                         // "it's her": updater.py writes that as it starts
    while (wake <= us || map_at <= us) {
        if (wake <= map_at) { now = wake > now ? wake : now; swapcontext(&test_ctx, &task_ctx); }
        else { now = map_at > now ? map_at : now; map_at += 100000; map_tick(); }
    }
    now = us;
}
bool t_put(void) { return map_put((spot_t){0, 0, 0}); }       // she's on the map, at 0, 0
bool t_ws(int phone, const char *s, char *out) { httpd_req_t r = {.phone = phone, .data = s, .out = out}; return h_ws(&r) == ESP_OK; }
void t_info(int *o) { step_t i = step_info(); o[0] = i.what; o[1] = i.why; o[2] = i.done; o[3] = map_info().nav; o[4] = map_info().lost; }
