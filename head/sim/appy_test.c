// Tests of appy.c: GET /appy/state, POST /appy/load, POST /appy/stop. appy.sh builds and runs it
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include "esp_http_server.h"
#include "load_fake.h"
#include "appy.h"
#include "battery.h"
#include "link.h"
#include "load.h"
#include "map.h"
#include "step.h"
#include "store.h"

static int64_t now_us = 5000000, piece_us;              // piece_us: how long each piece of a body takes
int64_t esp_timer_get_time(void) { return now_us; }
uint32_t esp_random(void) { return 1; }
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *b, uint32_t n) { return 0; }
bool store_load_read(void *b, int n) { return false; }
bool store_load_save(const void *b, int n) { return true; }
int battery_percent(void) { return 55; }
static bool plugged;
bool battery_charging(void) { return plugged; }
static body_t body; static map_info_t mi;
body_t link_body(void) { return body; }
map_info_t map_info(void) { return mi; }
static char did[200];
static void note(const char *fmt, ...) { va_list a; va_start(a, fmt); int n = strlen(did); vsnprintf(did + n, sizeof did - n, fmt, a); va_end(a); }
void map_stop(void) { note("map "); }
void step_stop(void) { note("step "); }
void link_drive(int8_t t, int8_t s, uint8_t m) { note("drive%d,%d,%d ", t, s, m); }
void link_send(uint8_t c, uint8_t a) { note("send%d ", c); }

static httpd_uri_t at[8]; static int n_at;
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u) { at[n_at++] = *u; return 0; }
size_t httpd_req_get_hdr_value_len(httpd_req_t *r, const char *k) { return !strcmp(k, "Origin") && r->origin ? strlen(r->origin) : 0; }
int httpd_req_recv(httpd_req_t *r, char *b, size_t n)
{
    size_t have = r->content_len - r->at;
    if (r->cut >= 0 && (long)r->at >= r->cut) return HTTPD_SOCK_ERR_TIMEOUT;
    if (n > have) n = have;
    now_us += piece_us;
    if (n > 7) n = 7;                                       // it comes in pieces
    memcpy(b, r->body + r->at, n);
    r->at += n;
    return n;
}
static int sock[2];
int httpd_req_to_sockfd(httpd_req_t *r) { return sock[0]; }
static char status[40], type[40], out[9000]; static int out_n, answers;
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s) { snprintf(status, sizeof status, "%s", s); return 0; }
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *s) { snprintf(type, sizeof type, "%s", s); return 0; }
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *k, const char *v) { return 0; }
esp_err_t httpd_resp_send(httpd_req_t *r, const char *b, int n) { memcpy(out, b, n); out[n] = 0; out_n = n; answers++; return 0; }

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) printf("     %s | %s | %.300s\n", status, did, out); bad += !ok; }
static bool ask(int method, const char *uri, const char *b, const char *origin, long cut)   // true = the connection stays
{
    httpd_req_t r = {.uri = uri, .content_len = b ? strlen(b) : 0, .body = b, .origin = origin, .cut = cut};
    strcpy(status, "200 OK"); did[0] = out[0] = type[0] = 0; answers = 0;
    for (int i = 0; i < n_at; i++) if (!strcmp(at[i].uri, uri) && at[i].method == method) { bool ok = at[i].handler(&r) == ESP_OK; if (answers != 1) { printf("FAIL %d answers\n", answers); bad++; } return ok; }
    strcpy(status, "404"); return false;
}
static bool load(const char *b) { return ask(HTTP_POST, "/appy/load", b, NULL, -1); }
static bool is(const char *s) { return !strncmp(status, s, 3) && !strcmp(type, "application/json"); }
static void file(const char *dir, const char *name) { char f[300]; snprintf(f, 300, "%s/%s", dir, name); FILE *o = fopen(f, "wb"); fwrite(out, 1, out_n, o); fclose(o); }

int main(int argc, char **argv)
{
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sock)) return 1;
    load_start(); appy_start(0); check("three addresses", n_at == 3);
    const char *slow = "{\"in\":[\"One after the other\",\"and another one\",\"and one more\"]}";
    piece_us = 900000; int64_t from = now_us; check("a body that trickles in: given up after 2-3 s", !load(slow) && is("400") && now_us - from <= 3000000 && !load_get().things);
    piece_us = 100000; check("  a slow one is fine", load(slow) && is("200") && load_get().things == 3); piece_us = 0; while (load_get().things) load_take(load_get().thing[0].id, BY_APPY);
    load_start();
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000};
    load_put("Cola", "Drink", BY_SCREEN); load_put("", "Tool", BY_PHONE);
    check("state", ask(HTTP_GET, "/appy/state", NULL, NULL, -1) && is("200") && strstr(out, "\"moving\":false") && strstr(out, "\"battery_pct\":55")); file(argv[1], "state.json");
    check("  on her battery", strstr(out, "\"charging\":false")); plugged = true; ask(HTTP_GET, "/appy/state", NULL, NULL, -1); check("  plugged in", strstr(out, "\"charging\":true")); plugged = false;
    body.state = ST_ROUTE; ask(HTTP_GET, "/appy/state", NULL, NULL, -1); check("  on her way", strstr(out, "\"moving\":true") && strstr(out, "\"busy\":true"));
    body = (body_t){0}; ask(HTTP_GET, "/appy/state", NULL, NULL, -1); check("  her body offline", strstr(out, "\"arm\":\"lost\"") && strstr(out, "\"battery_pct\":null") && strstr(out, "\"carrying\":[{"));
    body = (body_t){.online = true, .state = ST_ROUTE, .mv = 8000};
    check("put in and take out, also while she moves", load("{\"in\": [\"hat\"], \"out\": [\"cola\"]}") && is("200") && strstr(out, "\"ok\":true") && load_get().things == 2 && !strcmp(load_get().thing[1].name, "hat") && !did[0]);
    check("  one that isn't there: still 200", load("{\"out\":[\"nope\"]}") && is("200") && strstr(out, "\"not_found\":[\"nope\"]"));
    unsigned v = load_rev();
    check("not that: 400, and why", !load("{\"in\":\"hat\"}") && is("400") && strstr(out, "\"ok\":false,\"result\":\"") && !load("") && is("400") && load_rev() == v);
    static char big[1100]; memset(big, ' ', 1024); memcpy(big, "{\"in\":[\"big\"]}", 14); check("1024 bytes", load(big) && is("200") && load_get().things == 3);
    big[1024] = ' '; v = load_rev(); check("  one more: 413", !load(big) && is("413") && load_rev() == v);
    check("the WiFi goes in the middle: nothing", !ask(HTTP_POST, "/appy/load", "{\"in\":[\"half\"]}", NULL, 7) && is("400") && load_rev() == v);
    struct timeval t = {0}; socklen_t n = sizeof t; getsockopt(sock[0], SOL_SOCKET, SO_RCVTIMEO, &t, &n); check("  given up after 1 s: a Stop waits for it", t.tv_sec == 1);
    check("a website's page: refused", !ask(HTTP_POST, "/appy/load", "{\"in\":[\"evil\"]}", "http://evil.example", -1) && is("403") && load_rev() == v && !ask(HTTP_POST, "/appy/stop", "{}", "http://evil.example", -1) && is("403") && !did[0] &&
          !ask(HTTP_GET, "/appy/state", NULL, "null", -1) && is("403"));
    char want[80]; snprintf(want, sizeof want, "map step drive0,0,255 send%d ", CMD_STOP);
    check("stop", ask(HTTP_POST, "/appy/stop", "{}", NULL, -1) && is("200") && !strcmp(did, want) && !strcmp(out, "{\"ok\":true,\"result\":\"stopped\"}"));
    body.state = ST_IDLE; check("  also while she stands", ask(HTTP_POST, "/appy/stop", NULL, NULL, -1) && !strcmp(did, want));
    const char *q = "\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"";
    for (int i = 0; i < 20; i++) { load_take(load_get().thing[0].id, BY_PHONE); while (load_put(q, q, BY_SCREEN)) {} }
    check("the longest state is whole", ask(HTTP_GET, "/appy/state", NULL, NULL, -1) && out[out_n - 1] == '}' && out_n > 2500); file(argv[1], "full.json");
    return bad != 0;
}
