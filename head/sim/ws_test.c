// Her side of the phone's messages on the PC: ws_check() and h_ws() as they are in net.c, with a pretend web server,
// maps and body around them that only note what they're asked. ws.sh builds and runs it.
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "load.h"
#include "map.h"
#include "maps.h"
#include "settings.h"
#include "step.h"
#include "themes.h"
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
static bool shut;             // an update comes in (test_chain.py has the real one)
static bool no_orders(void) { return shut; }
void link_send(uint8_t c, uint8_t a) { note("send%d ", c); }
void link_drive(int8_t t, int8_t s, uint8_t m) { note("drive%d,%d,%d ", t, s, m); }
bool link_path(const int16_t (*xy)[2], int n, uint8_t m) { note("path%d ", n); return true; }
map_info_t map_info(void) { return mi; }
void map_stop(void) { note("stop "); }
void map_blind(bool on) { }
bool map_go(int x, int y, uint8_t m) { note("go%d,%d ", x, y); return true; }
static bool held;
static int arrows_in;     // her arrows open after so many looks at them
bool step_held(void) { bool was = held; if (arrows_in && !--arrows_in) held = true; return was; }
void step_stop(void) { note("step_stop "); }
bool map_same(void) { note("same "); return same; }
int map_pack(uint8_t *o) { memset(o, 'M', MAP_PACK_MAX / 4); return 11; }
settings_t settings_get(void) { return (settings_t){70, 80, 1, 3}; }
void settings_volume(int p, bool s) { note("vol%d,%d ", p, s); }
void settings_light(int p) { note("light%d ", p); }
void settings_sleep(bool on) { note("sleep%d ", on); }
void settings_wait(int m) { note("wait%d ", m); }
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
static bool room = true;
unsigned load_rev(void) { return 4000000000u; }
load_t load_get(void) { return (load_t){.things = room ? 1 : LOAD_MAX, .presets = room ? 3 : PRESET_MAX}; }
bool load_put(const char *n, const char *k, int by) { note("in[%s|%s|%d] ", n, k, by); return room && k[0]; }
bool load_take(uint16_t id, int by) { note("out%d,%d ", id, by); return id == 7; }
bool load_rename(uint16_t id, const char *n) { note("name%d[%s] ", id, n); return id == 7; }
bool load_preset_add(const char *n) { note("add[%s] ", n); return room && n[0]; }
bool load_preset_remove(const char *n) { note("remove[%s] ", n); return !strcmp(n, "Tool"); }
int load_json(char *o, int max) { return snprintf(o, max, "{\"things\":[]}"); }
static int face_now(void) { return 1; }
static int battery_percent(void) { return 50; }
static bool battery_charging(void) { return false; }
static themes_state_t ts = {"appy", 0, ""};
themes_state_t themes_state(void) { return ts; }
const char *theme_name(void) { return ts.id; }
static const char *hex6(const six_t *c) { static char h[37]; for (int i = 0; i < 18; i++) sprintf(h + 2 * i, "%02x", c->c[i / 3][i % 3]); return h; }
maps_r themes_use(const char *id) { note("t_use%s ", id); return say; }
maps_r themes_try(const six_t *c) { note("try%s ", hex6(c)); return say; }
void themes_end(void) { note("end "); }
maps_r themes_save(int i, const six_t *c, const char *name, int *to) { note("t_save%d,%s,%s ", i, hex6(c), name); if (say == M_OK) *to = 5; return say; }
maps_r themes_delete(int i) { note("t_delete%d ", i); return say; }
int themes_list(char *o, int max) { memset(o, 't', max - 1); o[max - 1] = 0; return max - 1; }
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
    check("  with her map in it", strstr(out, "\"map\":4,\"rev\":65535,\"lv\":9,\"learn\":1,\"kp\":1,\"sv\":1,\"dk\":0,\"td\":0,\"let\":0,\"scr\":0}"));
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

    #define SIX "0e1116EAF6F41E252D2EC4B62ec4b6FFB547"
    #define LOW "0e1116eaf6f41e252d2ec4b62ec4b6ffb547"
    check("t: the list of themes", text("t") && !did[0] && out_type == HTTPD_WS_TYPE_TEXT && out_n == THEMES_LIST_MAX - 1);
    check("t,use", is("t,use,own3", "t_useown3 ", OK) && is("t,use,appy-mono", "t_useappy-mono ", OK));
    check("t,try and t,end", is("t,try," SIX, "try" LOW " ", OK) && is("t,end", "end ", OK));
    check("t,save: a new one, its number in the answer", is("t,save,255," SIX ",Sunset", "t_save255," LOW ",Sunset ", "{\"r\":\"ok\",\"i\":5}"));
    check("  a comma and spaces in the name", is("t,save,3," SIX ", a, b ", "t_save3," LOW ", a, b  ", "{\"r\":\"ok\",\"i\":5}") && is("t,save,3," SIX ",", "t_save3," LOW ", ", "{\"r\":\"ok\",\"i\":5}"));
    check("t,del", is("t,del,7", "t_delete7 ", OK));
    static const char *const ODD[] = {"t,", "t,x", "tour", "t,use", "t,try", "t,try,", "t,try,0e1116", "t,try," SIX "0", "t,try," SIX ",", "t,try,0x" SIX, "t,try, e1116EAF6F41E252D2EC4B62ec4b6FFB547", "t,try,ge1116EAF6F41E252D2EC4B62ec4b6FFB547",
        "t,end,1", "t,save", "t,save,255", "t,save,255,", "t,save,255," SIX, "t,save,255,0e1116,Sunset", "t,save,255," SIX "00,Sunset", "t,save,x," SIX ",Sunset", "t,save,," SIX ",Sunset", "t,del", "t,del,", "t,del,1x", "t,del,1,2"};
    all = true;
    for (size_t i = 0; i < sizeof ODD / sizeof ODD[0]; i++) if (!is(ODD[i], "", BAD)) { all = false; printf("     \"%s\": did \"%s\"\n", ODD[i], did); }
    check("  anything else with t: bad, nothing done", all);
    say = M_FULL; all = is("t,save,255," SIX ",Nine", "t_save255," LOW ",Nine ", "{\"r\":\"full\"}"); say = M_BAD; all = all && is("t,use,own7", "t_useown7 ", BAD) && is("t,del,7", "t_delete7 ", BAD); say = M_OK;
    check("  refused: why, without a number", all);
    body.state = ST_DRIVE; check("  while she drives too", is("t,try," SIX, "try" LOW " ", OK) && is("t,use,own3", "t_useown3 ", OK)); body.state = ST_IDLE;
    check("state: a built-in theme", text("p") && strstr(out, "\"th\":\"appy\",\"tv\":0,\"tc\":\"\",\"lost\""));
    ts = (themes_state_t){"own3", 4, "0E1116EAF6F41E252D2EC4B62EC4B6FFB547"};
    check("  an own one", text("p") && strstr(out, "\"th\":\"own3\",\"tv\":4,\"tc\":\"0E1116EAF6F41E252D2EC4B62EC4B6FFB547\",\"lost\""));
    body_t was = body;                          // every number as long as its type lets it be
    body = (body_t){.online = true, .state = 200, .why = 200, .flags = 255, .x = INT16_MIN, .y = INT16_MIN, .h = INT16_MIN, .speed = INT32_MIN, .front = 200, .left = 200, .right = 200, .mv = 65535};
    mi = (map_info_t){.lost = true, .same_ok = true, .has_dock = true, .to_dock = true};
    mi.x = mi.y = mi.h = mi.bx = mi.by = INT32_MIN; mi.nav = 255; mi.tries = 255; mi.ver = UINT32_MAX; ts.id = "fifi-black"; ts.tv = UINT32_MAX;
    check("  the longest one there can be fits", text("p") && out[out_n - 1] == '}' && out_n < WS_MAX - 100);
    printf("     %d of %d bytes\n", out_n, WS_MAX);
    body = was; mi = (map_info_t){0}; ts = (themes_state_t){"appy", 0, ""};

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

    char stop[40]; snprintf(stop, sizeof stop, "stop step_stop drive0,0,255 send%d ", CMD_STOP);
    check("s stops her, as before", state("s", stop));
    now_us += 5000000;
    check("d, g, r, v, b as before", state("d,10,-5,1", "drive10,-5,1 ") && state("g,1,100,-50", "go100,-50 ") && state("r,1,0,0,10,10", "stop path2 ") && state("v,50,1", "vol50,1 ") && state("b,50", "light50 "));
    check("z,1 and z,0: sleep when alone; nothing else", state("z,1", "sleep1 ") && state("z,0", "sleep0 ") && state("z,2", "") && state("z", ""));
    check("zm,1..20: after how many minutes; nothing else", state("zm,1", "wait1 ") && state("zm,20", "wait20 ") && state("zm,0", "") && state("zm,21", "") && state("zm,5,1", "") && state("zm", "") && strstr(out, "\"nap\":1,\"nm\":3,"));
    // the arrows are open on her own screen: no phone moves her, every phone stops her
    held = true;
    static const char *const MOVE[] = {"d,10,-5,1", "d,100,0,2", "d,100,0,5", "d,0,100,202", "r,1,0,0,10,10", "r,2,0,0,10,10", "g,1,100,-50", "g,2,100,-50", "h,1", "h,2"};
    all = true;
    for (int i = 0; i < 10; i++) { bool one = state(MOVE[i], "") && strstr(out, "\"scr\":1}") && !!strstr(out, "\"no\":1") == (MOVE[i][0] != 'd'); if (!one) printf("     %s: did \"%s\"\n", MOVE[i], did); all = all && one; }
    check("her arrows are open: d, r, g, h do nothing, and she says who has the sticks", all);
    check("  s stops her as ever", state("s", stop) && strstr(out, "\"scr\":1}"));
    check("  looking, volume, maps: as ever", state("p", "") && state("v,50,0", "vol50,0 ") && state("b,50", "light50 ") && is("u,1", "use1 ", OK) && text("m") && out_n == 11);
    held = false; now_us += 5000000;
    check("  closed: a stick that was pushed all the time has to be let go first", state("d,50,0,1", "") && strstr(out, "\"scr\":0}") && state("d,50,0,1", "") && state("d,0,0,1", "drive0,0,1 ") && state("d,50,0,1", "drive50,0,1 "));
    now_us += 5000000; held = true; text("d,50,0,1"); text("d,0,0,1"); held = false; check("  let go while they were open: goes at once", state("d,50,0,1", "drive50,0,1 "));
    now_us += 5000000; held = true; text("d,50,0,1"); held = false; int first = sock[0]; sock[0] = sock[1]; no = state("d,50,0,1", "drive50,0,1 "); sock[0] = first; check("  another phone may", no);
    now_us += 5000000; held = true; text("d,50,0,1"); held = false; text("d,50,0,1"); no = strstr(out, "\"let\":1"); text("p"); no = no && strstr(out, "\"let\":1");
    sock[0] = sock[1]; text("p"); no = no && strstr(out, "\"let\":0"); sock[0] = first; check("  and she says it to the phone that has to let go, not to others", no);
    text("d,0,0,1"); check("    let go: not any more", strstr(out, "\"let\":0"));
    now_us += 5000000; held = true; text("d,50,0,1"); held = false; no = state("d,50,0,1", ""); h_ws(&hello); check("  a new phone on the same socket: nothing to let go of", no && state("d,50,0,1", "drive50,0,1 "));
    text("d,0,0,1"); now_us += 5000000;
    // an update comes in: the same, but her own screen hasn't got the sticks
    shut = true; all = true;
    for (int i = 0; i < 10; i++) { bool one = state(MOVE[i], "") && strstr(out, "\"scr\":0}") && !!strstr(out, "\"no\":1") == (MOVE[i][0] != 'd'); if (!one) printf("     %s: did \"%s\"\n", MOVE[i], did); all = all && one; }
    check("an update comes in: d, r, g, h do nothing; s stops her", all && state("s", stop));
    shut = false; now_us += 5000000; check("  over: a stick that was pushed all the time has to be let go first, the rest goes", state("d,50,0,1", "") && state("g,1,100,-50", "go100,-50 ") && state("d,0,0,1", "drive0,0,1 ") && state("d,50,0,1", "drive50,0,1 "));
    text("d,0,0,1"); now_us += 5000000;
    // her arrows open just after h_ws looked: whatever first let through is taken back
    static const struct { const char *s, *did; } LATE[] = {{"d,50,0,1", "drive50,0,1 stop drive0,0,255 "}, {"r,1,0,0,10,10", "stop path2 stop drive0,0,255 send%d "}, {"g,1,100,-50", "go100,-50 stop drive0,0,255 send%d "}, {"h,1", "dock1 stop drive0,0,255 send%d "}};
    for (int i = 0; i < 4; i++) {
        char want[80]; snprintf(want, sizeof want, LATE[i].did, CMD_STOP); arrows_in = 1; no = state(LATE[i].s, want) && strstr(out, "\"scr\":1}") && !!strstr(out, "\"no\":1") == (i > 0);
        char what[80]; snprintf(what, sizeof what, "her arrows open in the middle of %s: taken back", LATE[i].s); check(what, no); held = false; arrows_in = 0; text("d,0,0,1"); now_us += 5000000;
    }
    held = true; text("d,50,0,1"); held = false;
    check("  that stick doesn't keep r, g and h away", (now_us += 5000000, state("g,1,100,-50", "go100,-50 ")));
    check("l: what's in her", is("l", "", "{\"things\":[]}"));
    check("lp, lx, ln, l+, l-", is("lp,Drink", "in[|Drink|1] ", OK) && is("lx,7", "out7,1 ", OK) && is("ln,7,Cola, cold", "name7[Cola, cold] ", OK) && is("ln,7,", "name7[] ", OK) && is("l+,A,b", "add[A,b] ", OK) && is("l-,Tool", "remove[Tool] ", OK));
    check("  not there (any more): bad", is("lx,8", "out8,1 ", BAD) && is("ln,8,x", "name8[x] ", BAD) && is("l-,x", "remove[x] ", BAD));
    check("  not that: bad, nothing done", is("lx", "", BAD) && is("lx,", "", BAD) && is("lx,abc", "", BAD) && is("lx,7x", "", BAD) && is("lx,-1", "", BAD) && is("lx,65543", "", BAD) && is("ln,7", "", BAD) && is("lp", "", BAD) && is("lq,1", "", BAD) && is("lp,", "", BAD) && is("l+,", "", BAD));
    room = false; check("  full", is("lp,Drink", "in[|Drink|1] ", "{\"r\":\"full\"}") && is("l+,x", "add[x] ", "{\"r\":\"full\"}")); room = true;
    body.state = ST_ROUTE; check("  while she moves: fine", is("lp,Drink", "in[|Drink|1] ", OK)); body.state = ST_IDLE;
    text("p"); check("her state says which list it is", strstr(out, "\"ld\":4000000000,"));
    body = (body_t){.online = true, .state = 8, .mv = 32767, .x = -32768, .y = -32768, .h = -32768, .speed = -32768, .front = 255, .left = 255, .right = 255, .why = 255};
    mi = (map_info_t){.x = -32768, .y = -32768, .h = -32768, .bx = -32768, .by = -32768, .ver = 4294967295u}; text("p"); check("  the longest one is whole, with room for more", out[out_n - 1] == '}' && out_n < WS_MAX - 200);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
