// When net.c says an update is coming in: its real h_ota(), h_enter(), h_body() and net_updating() with a pretend web server, flash and Pico.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int esp_err_t, esp_ota_handle_t, mbedtls_sha256_context;
typedef struct { uint32_t size; const char *label; } esp_partition_t;
typedef struct { const char *uri; size_t content_len; } httpd_req_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define MALLOC_CAP_INTERNAL 0
#define OTA_WITH_SEQUENTIAL_WRITES 0
#define BODY_MAX 8192
#define LINK_REQ 64
#define LINK_ANS 64
#define ESP_LOGI(t, ...) (void)(t)
#define heap_caps_malloc(n, c) malloc(n)
static const char *TAG = "net", *said = "";
static int64_t now = 3000000;
static bool pending, driving, sig = true, no_begin, no_write, no_end, no_boot, cut, damaged, no_link, restarting, seen, seen_all;
static int64_t rpc_us;
bool net_updating(void);
static int64_t esp_timer_get_time(void) { return now; }
static bool busy(void) { return driving; }              // (test_chain.py has the real one, and the restart)
static bool signed_ok(httpd_req_t *r, char sha[65]) { strcpy(sha, damaged ? "other" : "sum"); return sig; }
static void hex(const uint8_t *b, int n, char *o) { strcpy(o, "sum"); }
static esp_err_t fail(httpd_req_t *r, const char *status, const char *msg) { said = msg; return ESP_FAIL; }
static esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { said = s; return ESP_OK; }
#define httpd_resp_set_type(r, t) (void)0
#define httpd_resp_set_hdr(r, k, v) (void)0
#define httpd_resp_send(r, b, n) ((void)(b), ESP_OK)
static const esp_partition_t *esp_ota_get_next_update_partition(void *x) { static const esp_partition_t p = {4 << 20, "ota_1"}; return &p; }
static int esp_ota_begin(const esp_partition_t *p, int how, esp_ota_handle_t *h) { *h = 1; return no_begin; }
static int esp_ota_write(esp_ota_handle_t h, const void *b, int n) { return no_write; }
static int esp_ota_end(esp_ota_handle_t h) { return no_end; }
static int esp_ota_set_boot_partition(const esp_partition_t *p) { return no_boot; }
#define esp_ota_abort(h) (void)(h)
#define mbedtls_sha256_init(c) (void)(c)
#define mbedtls_sha256_starts(c, x) (void)(c)
#define mbedtls_sha256_update(c, b, n) (void)(c)
#define mbedtls_sha256_finish(c, d) memset(d, 0, 32)
#define mbedtls_sha256_free(c) (void)(c)
static void esp_restart(void) { }
static void leave_soon(void (*how)(void)) { restarting = how == esp_restart; }
static void look(void) { seen = true; seen_all = seen_all && net_updating(); }
static int recv_some(httpd_req_t *r, char *b, int n) { now += 20000000; look(); memset(b, 0, n); return cut ? -1 : n; }       // the slowest sender there is
static uint8_t *body_in(httpd_req_t *r) { if (!sig) return NULL; uint8_t *b = calloc(1, r->content_len + 1); for (size_t i = 0; i + 1 < r->content_len; i += 2) b[i] = 1; return b; }
static int link_rpc(const uint8_t *q, int n, uint8_t *a) { now += rpc_us; look(); a[0] = 0; return no_link ? -1 : 1; }
static bool link_enter_updater(void) { now += 12000000; look(); return !no_link; }      // it can take that long
#include "net_update.inc"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) printf("     said \"%s\"\n", said); bad += !ok; }
static bool ota(void) { httpd_req_t r = {"/ota", 20000}; seen = false; seen_all = true; restarting = false; return h_ota(&r) == ESP_OK; }
static bool body(void) { httpd_req_t r = {"/body", 8}; seen = false; seen_all = true; return h_body(&r) == ESP_OK; }
static bool enter(void) { httpd_req_t r = {"/body/enter", 0}; seen = false; seen_all = true; return h_enter(&r) == ESP_OK; }
int main(void)
{
    check("just switched on: no update", !net_updating());
    struct { const char *what; bool *fault, came; } F[] = {
        {"a wrong signature", &sig, false}, {"on trial already", &pending, false}, {"she's moving", &driving, false}, {"flash isn't ready", &no_begin, false},
        {"cut off on the way", &cut, true}, {"flash fails", &no_write, true}, {"damaged on the way", &damaged, true}, {"not a valid firmware", &no_end, true}, {"can't be chosen", &no_boot, true}};
    for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) {
        char s[100];
        *F[i].fault ^= true;
        bool ok = !ota() && !restarting && seen == F[i].came && seen_all && !net_updating();
        *F[i].fault ^= true;
        snprintf(s, sizeof s, "display update, %s: over at once", F[i].what);
        check(s, ok);
    }
    check("display update: all the way, however slow, until she restarts", ota() && restarting && seen && seen_all && net_updating());
    { bool no = !ota() && !restarting && net_updating(); check("  another one in the moment before that: refused, and she still restarts", no && !strcmp(said, "she's about to restart")); }
    ota_in = false;
    sig = false; body(); check("Pico update, a wrong signature: nothing", !net_updating()); sig = true;
    rpc_us = 9000000; check("Pico update: also through a request of 36 s", body() && seen_all && net_updating());
    now += 9900000; check("  and 10 s after it", net_updating());
    now += 1200000; check("  then it's over", !net_updating());
    rpc_us = 0;
    bool ok = true;
    for (int i = 0; i < 300; i++) { body(); now += 4000000; ok = ok && net_updating(); }
    check("  many short ones, 4 s apart: one update", ok); now += 20000000;
    no_link = true; enter(); check("the Pico doesn't go into its updater: no update", !net_updating()); no_link = false;
    check("  it does: the update begins", enter() && net_updating());
    check("  and counts as one while the Pico is still on its way there", seen && seen_all);
    driving = true; enter(); check("  asked again, and she moves: no, and the one that's on goes on", !seen && net_updating() && !strcmp(said, "she's moving"));
    now += 20000000; check("  nothing follows: over", !net_updating());
    enter(); check("she moves: the Pico isn't sent into its updater, no update", !seen && !net_updating()); driving = false;
    return bad;
}
