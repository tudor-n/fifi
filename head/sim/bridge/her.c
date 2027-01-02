// Her display's real code with a simple body on a simple desk, for web/bridge_test.mjs. ./her FLASH_FILE
// In: u16 length, type (1 text, 2 binary: a phone's message; 9: from the test), phone, then the bytes. Out: u16 length, type, bytes.
#define FAKE_FLASH_IMPL
#include "maps_fake.h"
#undef free
#include "fake_flash.h"
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "load.h"
#include "map.h"
#include "maps.h"
#include "settings.h"
#include "step.h"
#include "themes.h"
#include "wifi.h"

// ---- what her code needs around it: a clock, memory, one task
int64_t esp_timer_get_time(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }
uint32_t esp_random(void) { return random() ^ random() << 11; }
SemaphoreHandle_t t_mutex(void) { return (void *)1; }
void t_lock(SemaphoreHandle_t m) {}
void t_unlock(SemaphoreHandle_t m) {}
void *t_alloc(size_t n) { return calloc(1, n); }
void t_free(void *p) { free(p); }
static int nvs_map = -1;
static struct { uint32_t n; uint8_t b[4000]; } blob;            // what's in her
esp_err_t nvs_get_blob(nvs_handle_t n, const char *key, void *b, size_t *len) { if (!blob.n || *len < blob.n) return ESP_FAIL; memcpy(b, blob.b, *len = blob.n); return ESP_OK; }
esp_err_t nvs_set_blob(nvs_handle_t n, const char *key, const void *b, size_t len) { if (len > sizeof blob.b) return ESP_FAIL; memcpy(blob.b, b, blob.n = len); return ESP_OK; }
esp_err_t nvs_get_u8(nvs_handle_t n, const char *key, uint8_t *v) { if (strcmp(key, "map") || nvs_map < 0) return ESP_FAIL; *v = nvs_map; return ESP_OK; }
esp_err_t nvs_set_u8(nvs_handle_t n, const char *key, uint8_t v) { if (!strcmp(key, "map")) nvs_map = v; return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t n) { return ESP_OK; }
static char nvs_theme[16];
esp_err_t nvs_get_str(nvs_handle_t n, const char *key, char *v, size_t *len) { if (strcmp(key, "theme") || !nvs_theme[0]) return ESP_FAIL; strcpy(v, nvs_theme); return ESP_OK; }
esp_err_t nvs_set_str(nvs_handle_t n, const char *key, const char *v) { if (!strcmp(key, "theme")) strcpy(nvs_theme, v); return ESP_OK; }
void screens_redraw(void) {}                        // no screen here

// ---- her body, 3 x as fast as she really is: x, y, h (degrees) on the desk, and what she thinks of it herself
#define FAST 300.0
typedef struct { double x, y, h; } pose_t;
static body_t body = {.online = true, .state = ST_IDLE, .front = 255, .mv = 7600, .flags = 1 | 1 << 1};
static pose_t at, own;
static double desk[4] = {-300, -600, 300, 600}, way[ROUTE_MAX][2], back;       // back: mm she still backs off
static int way_n, way_i, edges;
static bool fell;
static bool off(double f, double l)                 // this far ahead and to the left of her middle: no desk
{
    double a = at.h * M_PI / 180, x = at.x + f * cos(a) - l * sin(a), y = at.y + f * sin(a) + l * cos(a);
    return x < desk[0] || y < desk[1] || x > desk[2] || y > desk[3];
}
static void go(pose_t *p, double mm, double deg) { p->x += mm * cos(p->h * M_PI / 180); p->y += mm * sin(p->h * M_PI / 180); p->h = remainder(p->h + deg, 360); }
static void step(double s)
{
    double mm = 0, deg = 0, left = FAST * s;
    bool l = off(70, 62), r = off(70, -62);
    if (body.state != ST_ROUTE) return;
    if (back > 0) { mm = -left; back -= left; }
    else if (l || r) { body.state = ST_STOPPED; body.why = l ? 1 : 2; edges++; }
    else {
        double dx = way[way_i][0] - own.x, dy = way[way_i][1] - own.y, d = hypot(dx, dy), turn = remainder(atan2(dy, dx) * 180 / M_PI - own.h, 360);
        if (d < 3) { if (++way_i == way_n) { body.state = ST_DOCKED; body.why = 10; } }
        else if (fabs(turn) > left) deg = copysign(left, turn);
        else { deg = turn; mm = fmin(left, d); }
    }
    go(&at, mm, deg); go(&own, mm, deg);
    fell |= off(0, 0);
    body.left = l ? 199 : 0; body.right = r ? 199 : 0;
    body.x = lround(own.x); body.y = lround(own.y); body.h = lround(own.h * 10);
}
body_t link_body(void) { return body; }
void link_drive(int8_t t, int8_t s, uint8_t m) {}
void link_send(uint8_t c, uint8_t a) { if (c == CMD_STOP && body.state == ST_ROUTE) { body.state = ST_IDLE; body.why = 9; } }
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode)     // map.c sends its ways in her own x, y
{
    for (int i = 0; i < n; i++) { way[i][0] = xy[i][0]; way[i][1] = xy[i][1]; }
    back = body.why == 1 || body.why == 2 ? 60 : 0;
    way_n = n; way_i = 1; body.state = ST_ROUTE; body.why = 0;
    return true;
}

// ---- h_ws() as it is in net.c
typedef enum { HTTPD_WS_TYPE_CONTINUE, HTTPD_WS_TYPE_TEXT, HTTPD_WS_TYPE_BINARY } httpd_ws_type_t;
typedef struct { bool final, fragmented; httpd_ws_type_t type; uint8_t *payload; size_t len; } httpd_ws_frame_t;
typedef struct { int method, phone; httpd_ws_type_t type; const uint8_t *data; size_t n; } httpd_req_t;
#define HTTP_GET 1
#define WIFI_PS_NONE 0
#define esp_wifi_set_ps(x) (void)0
#define esp_timer_stop(t) (void)0
#define esp_timer_start_once(t, us) (void)0
#define httpd_req_to_sockfd(r) ((r)->phone)
#define httpd_req_get_hdr_value_str(r, k, o, n) (void)(o)
static void out(int type, const void *b, int n) { uint8_t h[3] = {n, n >> 8, type}; fwrite(h, 1, 3, stdout); fwrite(b, 1, n, stdout); fflush(stdout); }
static esp_err_t httpd_ws_recv_frame(httpd_req_t *r, httpd_ws_frame_t *f, size_t max)
{
    if (max) memcpy(f->payload, r->data, r->n);
    f->type = r->type; f->final = true; f->len = r->n;
    return ESP_OK;
}
static esp_err_t httpd_ws_send_frame(httpd_req_t *r, httpd_ws_frame_t *f) { out(f->type, f->payload, f->len); return ESP_OK; }
static bool moving(void) { return link_moving(body); }
settings_t settings_get(void) { return (settings_t){70, 80, 1, 3}; }
void settings_volume(int p, bool s) {}
void settings_light(int p) {}
void settings_sleep(bool on) {}
void settings_wait(int m) {}
bool step_held(void) { return false; }          // her own screen isn't in it
void step_stop(void) {}
bool step_busy(void) { return false; }
static bool no_orders(void) { return false; }   // no update comes in
static int face_now(void) { return 0; }
static int battery_percent(void) { return 55; }
static bool battery_charging(void) { return false; }
void wifi_awake(void) {}
wifi_state_t wifi_state(void) { return (wifi_state_t){W_HOME, 0, "192.168.1.5"}; }
static const char *TAG = "net";
#include "net_ws.inc"

// ---- the test: "at x y h" = lifted and set down there, "desk x0 y0 x1 y1", "off" = the power goes. Always answered with how it is
static void ask(const char *s, const char *file)
{
    pose_t p;
    char o[300];
    if (sscanf(s, "at %lf %lf %lf", &p.x, &p.y, &p.h) == 3) { at = p; body.flags += 2; body.state = ST_IDLE; body.why = 0; fell = false; edges = 0; }
    sscanf(s, "desk %lf %lf %lf %lf", &desk[0], &desk[1], &desk[2], &desk[3]);
    map_info_t i = map_info();
    maps_state_t m = maps_state();
    out(9, o, snprintf(o, sizeof o, "{\"at\":[%.0f,%.0f,%.0f],\"xyh\":[%d,%d,%d],\"lost\":%d,\"nav\":%d,\"cur\":%d,\"st\":%d,\"edges\":%d,\"fell\":%d,\"sv\":%d}",
                       at.x, at.y, at.h, i.x, i.y, i.h, i.lost, i.nav, m.cur, body.state, edges, fell, m.unsaved));
    if (strcmp(s, "off")) return;
    FILE *f = fopen(file, "wb");
    exit(!f || !fwrite(fake_flash, FAKE_SIZE, 1, f) || !fwrite(&nvs_map, sizeof nvs_map, 1, f) || !fwrite(nvs_theme, sizeof nvs_theme, 1, f) || !fwrite(&blob, sizeof blob, 1, f) || fclose(f));
}
int main(int argc, char **argv)
{
    static uint8_t in[65536], h[4];
    fake_reset(); srandom(time(NULL)); setvbuf(stdin, NULL, _IONBF, 0);
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (f) { if (!fread(fake_flash, FAKE_SIZE, 1, f) || !fread(&nvs_map, sizeof nvs_map, 1, f) || !fread(nvs_theme, sizeof nvs_theme, 1, f) || !fread(&blob, sizeof blob, 1, f)) return 1; fclose(f); }
    else {                                          // no file yet: the older firmware's map, 60 x 60 cm of desk round 0, 0
        uint8_t *m = fake_flash + 8; int16_t q[4] = {-15, -15, 30, 30};
        memcpy(m, "M\1", 2); memcpy(m + 2, q, 8); memset(m + 10, 0x55, 225); m[235] = 0;
        uint32_t head[2] = {236, esp_rom_crc32_le(0, m, 236)}; memcpy(fake_flash, head, 8);
    }
    (void)ws_check;                                 // ws_test.c has that one
    if (argc < 2) return 1;
    themes_start();
    if (!map_init()) return 1;
    maps_start(); load_start();
    for (int64_t t = esp_timer_get_time(), n = 0;;) {
        struct pollfd p = {0, POLLIN, 0};
        if (poll(&p, 1, 5) > 0) {
            if (!fread(h, 4, 1, stdin)) return 0;
            int len = h[0] | h[1] << 8;
            if (len && !fread(in, len, 1, stdin)) return 0;
            in[len] = 0;
            httpd_req_t r = {.phone = h[3], .type = h[2], .data = in, .n = len};
            if (h[2] == 9) ask((char *)in, argv[1]);
            else if (h_ws(&r) != ESP_OK) return 2;
        }
        for (; esp_timer_get_time() - t > 10000; t += 10000) {
            step(.01);
            if (++n % 5 == 0) map_feed(&body);
            if (n % 6 == 0) themes_draw_tick();
            if (n % 10 == 0) { map_tick(); maps_tick(); themes_tick(); load_tick(); }
        }
    }
}
