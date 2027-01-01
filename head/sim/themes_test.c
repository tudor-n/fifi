// Her own colour themes on the PC: the real themes.c, theme.c, rec.c and store.c on a fake flash, with power that goes and
// a restart after it. themes.sh builds and runs it.
#include <dlfcn.h>
#include <stdio.h>
#define FAKE_FLASH_IMPL
#include "fake_flash.h"
#include "maps_fake.h"
#undef free
#include "link.h"
#include "map.h"
#include "rec.h"
#include "theme.h"
#include "themes.h"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

// ---- her code, fresh after every restart
#define EACH(X) X(themes_start) X(themes_use) X(themes_try) X(themes_end) X(themes_save) X(themes_delete) X(themes_count) X(themes_at) \
    X(themes_list) X(themes_state) X(themes_tick) X(themes_draw_tick) X(theme_name) X(theme_make) X(theme_panel) X(theme_at) X(theme_six) X(rec_write)
#define X(f) typeof(&f) f;
static struct { EACH(X) } h;
#undef X
static theme_t *th;                     // her TH

static int64_t now_us = 1000000;
int64_t esp_timer_get_time(void) { return now_us; }
static body_t body;
static map_info_t mi;
body_t link_body(void) { return body; }
map_info_t map_info(void) { return mi; }
static bool stepping;                   // a step of her arrows is waiting or on
bool step_busy(void) { return stepping; }

// ---- rules every call has to keep, whatever the test is about
static bool in_tick, in_start, in_draw, no_writes, nvs_broken, no_memory;
static int broken, held, writes, tick_writes, redraws;      // writes: records, and the name of the one in use
static bool rule(const char *what, bool ok) { if (!ok && !broken++) printf("     broken: %s\n", what); return ok; }
static void (*at_write)(void);          // another task gets in between, once
SemaphoreHandle_t t_mutex(void) { static int m; return &m; }
void t_lock(SemaphoreHandle_t m) { rule("the lock is taken twice", !held); held++; }
void t_unlock(SemaphoreHandle_t m) { held--; rule("a lock is given back that wasn't taken", !held); }
void *t_alloc(size_t n) { return no_memory ? NULL : calloc(1, n); }
void t_free(void *p) { free(p); }
void screens_redraw(void) { rule("drawn anew outside the draw tick", in_draw); rule("drawn anew with the lock held", !held); redraws++; }
esp_err_t t_read(const esp_partition_t *p, size_t off, void *dst, size_t n)
{
    rule("flash read outside map_task", in_tick || in_start);
    rule("flash read with the lock held", !held);
    return esp_partition_read(p, off, dst, n);
}
static void one_write(void)             // one begins
{
    rule("flash written outside map_task", in_tick);
    rule("flash written with the lock held", !held);
    rule("written while she moves", !link_moving(body) && mi.nav != NAV_GOING);
    rule("more than one write in a tick", !tick_writes++);
    writes++;
    void (*f)(void) = at_write;
    at_write = NULL;
    if (f) f();
}
esp_err_t t_erase(const esp_partition_t *p, size_t off, size_t n)
{
    one_write();
    rule("written below the themes' places", off >= 0xF0000);
    return no_writes ? ESP_FAIL : esp_partition_erase_range(p, off, n);
}
esp_err_t t_write(const esp_partition_t *p, size_t off, const void *src, size_t n) { return no_writes ? ESP_FAIL : esp_partition_write(p, off, src, n); }
static char nvs[32], nvs_new[32];       // "theme", "" = none
esp_err_t nvs_get_str(nvs_handle_t n, const char *key, char *v, size_t *len)
{
    if (strcmp(key, "theme") || !nvs[0] || strlen(nvs) >= *len) return ESP_FAIL;
    strcpy(v, nvs);
    *len = strlen(nvs) + 1;
    return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t n, const char *key, const char *v) { if (strcmp(key, "theme")) return ESP_FAIL; strcpy(nvs_new, v); return ESP_OK; }
esp_err_t nvs_get_u8(nvs_handle_t n, const char *key, uint8_t *v) { return ESP_FAIL; }
esp_err_t nvs_set_u8(nvs_handle_t n, const char *key, uint8_t v) { return ESP_FAIL; }
esp_err_t nvs_commit(nvs_handle_t n)
{
    one_write();
    if (no_writes || nvs_broken || fake_dead || !fake_step()) return ESP_FAIL;
    strcpy(nvs, nvs_new);
    return ESP_OK;
}

// ---- switched on; time
static const char *dir;
static void boot(void)
{
    static void *so;
    char path[512];
    if (so) dlclose(so);
    fake_power(-1, 0);
    at_write = NULL;
    held = 0;
    body = (body_t){.online = true, .state = ST_IDLE};
    mi = (map_info_t){0};
    snprintf(path, sizeof path, "%s/her.so", dir);
    so = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!so) { printf("FAIL %s\n", dlerror()); exit(1); }
#define X(f) h.f = (typeof(h.f))dlsym(so, #f);
    EACH(X)
#undef X
    th = dlsym(so, "TH");
    in_start = true;
    h.themes_start();
    in_start = false;
    redraws = writes = 0;
}
static void fresh(void) { fake_reset(); nvs[0] = 0; boot(); }               // a new chip
static void draw(void) { in_draw = true; h.themes_draw_tick(); in_draw = false; }
static void tick(void) { in_tick = true; tick_writes = 0; h.themes_tick(); in_tick = false; }
static void run(int ms)                 // both tasks: every 60 ms one, every 100 ms the other
{
    for (; ms > 0; ms -= 20) {
        now_us += 20000;
        if (now_us / 20000 % 3 == 0) draw();
        if (now_us / 20000 % 5 == 0) tick();
    }
}

// ---- themes to try
static six_t six(int k) { six_t s; for (int i = 0; i < 18; i++) s.c[i / 3][i % 3] = k * 41 + i * 13; return s; }
static theme_t made(const six_t *s) { theme_t t = h.theme_make(s); h.theme_panel(&t); return t; }
static bool shows(const six_t *s) { theme_t t = made(s); return !memcmp(th, &t, sizeof t); }
static bool shows_id(const char *id)
{
    theme_t t;
    for (int k = 0; k < THEME_N; k++) if (!strcmp(h.theme_at(k, &t), id)) return !memcmp(th, &t, sizeof t);
    return false;
}
static bool in_use(const char *id) { return !strcmp(h.theme_name(), id) && !strcmp(h.themes_state().id, id); }
static int add(const char *name, int k) { six_t s = six(k); int i = -1; return h.themes_save(255, &s, name, &i) == M_OK ? i : -1; }
static maps_r save(int i, const char *name, int k) { six_t s = six(k); int o; return h.themes_save(i, &s, name, &o); }
static const char *list(void) { static char s[THEMES_LIST_MAX + 1]; int n = h.themes_list(s, THEMES_LIST_MAX); rule("the list's length", n == (int)strlen(s) && n < THEMES_LIST_MAX); return s; }
static bool is(int i, const char *name, int k)      // own i is this one
{
    char q[200];
    six_t s = six(k);
    int n = snprintf(q, sizeof q, "{\"i\":%d,\"n\":\"%s\",\"c\":\"", i, name);
    for (int c = 0; c < 18; c++) n += snprintf(q + n, sizeof q - n, "%02X", s.c[c / 3][c % 3]);
    strcpy(q + n, "\"}");
    return strstr(list(), q);
}
static bool same(const char *a, const char *b) { return a && !strcmp(a, b); }
static int count(void) { return h.themes_count() - THEME_N; }
static const char *const WIDE = "\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8\xF0\x9F\x8E\xA8";     // 8 of 4 bytes

static void keeping(void)
{
    fresh();
    check("nothing saved: appy, and nothing written", in_use("appy") && shows_id("appy") && !count() && (run(1000), !writes) && !redraws);
    check("  the list", !strcmp(list(), "{\"themes\":[],\"cur\":\"appy\",\"tv\":0}"));
    unsigned v = h.themes_state().tv;
    check("save one: place 0, in the list, tv goes up", add("Sunset", 1) == 0 && is(0, "Sunset", 1) && h.themes_state().tv == v + 1);
    check("  saving isn't using", in_use("appy"));
    run(200); check("  one record", writes == 1);
    check("use it: seen with the next draw tick, drawn once", h.themes_use("own0") == M_OK && in_use("own0") && !redraws && (draw(), redraws == 1));
    six_t s = six(1); check("  in its colours, as her panel shows them", shows(&s));
    run(1000); check("  written once, drawn once", writes == 2 && redraws == 1 && !strcmp(nvs, "own0"));
    check("  tv only counts the list", h.themes_state().tv == v + 1);
    boot(); check("off and on: there, and in use from the first picture on", is(0, "Sunset", 1) && in_use("own0") && shows(&s) && !redraws);
    run(1000); check("  nothing written for it", !writes && !redraws);

    bool all = true;
    char n[20];
    for (int i = 1; i < 8; i++) { snprintf(n, sizeof n, "Nr %d", i); all = all && add(n, i + 1) == i; }
    int o = 77;
    check("8 fit, a ninth doesn't", all && count() == 8 && h.themes_save(255, &s, "Nr 8", &o) == M_FULL && o == 77);
    run(1000); boot(); all = is(0, "Sunset", 1);
    for (int i = 1; i < 8; i++) { snprintf(n, sizeof n, "Nr %d", i); all = all && is(i, n, i + 1); }
    check("  all 8 after off and on", all && count() == 8 && in_use("own0"));

    check("change colours and name of one", save(3, "Night", 50) == M_OK && is(3, "Night", 50) && count() == 8);
    run(1000); boot(); check("  kept", is(3, "Night", 50));
    writes = 0; v = h.themes_state().tv;
    check("saved again with nothing new: ok, no write, tv stays", save(3, "Night", 50) == M_OK && (run(500), !writes) && h.themes_state().tv == v);
    save(0, "Sunset", 60); draw(); s = six(60); check("the one in use is changed: her face follows", shows(&s) && in_use("own0"));

    theme_t t, want;
    char name[49];
    all = h.themes_count() == 13;
    static const char *const ID[5] = {"appy", "appy-mono", "fifi", "fifi-black", "system"}, *const SAYS[5] = {"appy", "appy mono", "fifi", "fifi black", "System"};
    for (int k = 0; k < 5; k++) { h.theme_at(k, &want); all = all && same(h.themes_at(k, &t, name), ID[k]) && !strcmp(name, SAYS[k]) && !memcmp(&t, &want, sizeof t); }
    check("themes_at: the five first", all);
    s = six(50); want = made(&s);
    check("  then her own", same(h.themes_at(5 + 3, &t, name), "own3") && !strcmp(name, "Night") && !memcmp(&t, &want, sizeof t));
    h.themes_delete(1); check("  without gaps", same(h.themes_at(5 + 2, &t, name), "own3") && h.themes_count() == 12);
    check("  past the end, or before it: none", !h.themes_at(12, &t, name) && !h.themes_at(-1, &t, name));
    check("a free place is used again", add("Again", 9) == 1);
}
static void names(void)
{
    fresh();
    add("Sunset", 1);
    add("Mine", 2);
    static const char *const NO[] = {"appy", "appy-mono", "appy mono", "fifi", "fifi-black", "fifi black", "system", "System", "Sunset", "", "12345678901234567", "a\"b", "a\\b", "a\nb", "\xC3", "\xC0\x80"};
    bool no = true;
    for (size_t i = 0; i < sizeof NO / sizeof NO[0]; i++) if (save(255, NO[i], 3) != M_BAD || save(1, NO[i], 3) != M_BAD) { no = false; printf("     taken: \"%s\"\n", NO[i]); }
    check("a built-in's name, one that's taken, empty, 17 letters, \" \\ and broken ones: bad", no && count() == 2 && is(1, "Mine", 2));
    char n[60] = "";
    for (int i = 0; i < 49; i++) n[i] = 'x';
    check("  49 bytes", save(255, n, 3) == M_BAD);
    check("its own name again is fine", save(0, "Sunset", 4) == M_OK);
    check("16 letters, umlauts, 4 bytes each", add("1234567890123456", 5) == 2 && add("\xC3\x84\xC3\xB6", 6) == 3 && add(WIDE, 7) == 4);
    run(1000); boot(); check("  after off and on too", is(2, "1234567890123456", 5) && is(3, "\xC3\x84\xC3\xB6", 6) && is(4, WIDE, 7));
    check("a number that isn't: bad", save(5, "New", 1) == M_BAD && save(8, "New", 1) == M_BAD && save(-1, "New", 1) == M_BAD && save(254, "New", 1) == M_BAD &&
          h.themes_delete(5) == M_BAD && h.themes_delete(8) == M_BAD && h.themes_delete(-1) == M_BAD && h.themes_use("own5") == M_BAD && h.themes_use("own8") == M_BAD &&
          h.themes_use("") == M_BAD && h.themes_use("sunset") == M_BAD && in_use("appy"));
    char w[49] = "";
    fresh();                            // the longest list there is: 8 x 48 bytes (16 letters of 3 bytes)
    for (int i = 0; i < 8; i++) { w[0] = 0; for (int k = 0; k < 15; k++) strcat(w, "\xE2\x82\xAC"); char e[4] = {'\xE2', '\x82', '\xA0' + i, 0}; strcat(w, e); add(w, i); }
    h.themes_use("own7");
    check("the longest list fits", count() == 8 && strstr(list(), "\"cur\":\"own7\",\"tv\":8}"));
    FILE *f; char path[512]; snprintf(path, sizeof path, "%s/list.json", dir);
    if (!(f = fopen(path, "w")) || fputs(list(), f) < 0 || fclose(f)) bad++;
}
static void deleting(void)
{
    fresh();
    add("A", 1); add("B", 2); h.themes_use("own1"); run(1000);
    check("delete the one in use: appy", h.themes_delete(1) == M_OK && in_use("appy") && count() == 1 && (draw(), shows_id("appy")));
    run(1000); check("  flash too", !strcmp(nvs, "appy"));
    boot(); check("  after off and on too", in_use("appy") && count() == 1 && is(0, "A", 1));
    h.themes_use("own0"); run(500); h.themes_delete(0); add("New", 9);
    tick(); check("deleted, and a new one in its place at once: flash first forgets that it was in use", !strcmp(nvs, "appy"));
    boot(); check("  the power goes there: appy", in_use("appy"));
    writes = 0; add("Brief", 3); h.themes_delete(1); run(500); check("saved and deleted before it was in flash: nothing written", !writes && count() == 1);
}
static void trying(void)
{
    fresh();
    six_t a = six(1), b = six(2), c = six(3);
    add("Mine", 1); h.themes_use("own0"); run(1000);
    writes = redraws = 0;
    check("try: seen with the next draw tick", h.themes_try(&b) == M_OK && !shows(&b) && (draw(), shows(&b)) && redraws == 1);
    check("  the one in use stays what it is", in_use("own0"));
    now_us += 4990000; draw(); check("  4.99 s later still there", shows(&b) && redraws == 1);
    now_us += 20000; draw(); check("  after 5 s the saved one is back", shows(&a) && redraws == 2);
    run(1000); check("  nothing written", !writes && redraws == 2);
    for (int i = 0; i < 10; i++) { h.themes_try(&b); run(2000); }
    check("said again every 2 s: stays, drawn once", shows(&b) && redraws == 3 && !writes);
    h.themes_end(); draw(); check("end: back at once", shows(&a) && redraws == 4);
    h.themes_end(); draw(); check("  end with nothing tried: nothing", shows(&a) && redraws == 4);
    redraws = 0;
    for (int i = 0; i < 5; i++) { h.themes_try(&b); h.themes_try(&c); }
    draw(); draw(); check("several before a draw tick: the last one, drawn once", shows(&c) && redraws == 1);
    h.themes_try(&b); h.themes_end(); h.themes_try(&c); draw(); check("  the same one in the end: not drawn", redraws == 1);

    redraws = 0;                        // a finger drags through the colours: 60 a second for 10 s
    int ticks = 0, most = 0;
    for (int i = 0; i < 600; i++) {
        six_t s = six(i + 1);           // (3 is there already)
        h.themes_try(&s);
        now_us += 16667;
        if (i % 4 == 3) { int n = redraws; draw(); ticks++; most = redraws - n > most ? redraws - n : most; if (!shows(&s)) bad++, puts("FAIL not the last one"); }
        if (i % 6 == 5) tick();
    }
    check("60 a second for 10 s: one redraw a draw tick, nothing written", redraws == ticks && most == 1 && !writes);

    c = six(70); h.themes_try(&c); draw();
    int i = -1; check("try, then save those colours: kept, and in use", h.themes_save(255, &c, "New", &i) == M_OK && i == 1 && in_use("own1"));
    redraws = 0; run(8000); check("  her face never changes back", shows(&c) && !redraws);
    boot(); check("  after off and on too", in_use("own1") && shows(&c));
    h.themes_try(&b); save(0, "Renamed", 1); run(300); check("another one saved meanwhile: neither used nor the try over", in_use("own1") && shows(&b));
    h.themes_use("fifi"); draw(); check("one is picked: the try is over", in_use("fifi") && shows_id("fifi"));
    h.themes_try(&b); run(200); h.themes_delete(0); run(200);
    check("deleted on one phone while another tries: still seen", shows(&b) && count() == 1);
    check("  save to that number: bad", save(0, "Renamed", 2) == M_BAD && !is(0, "Renamed", 2));
    h.themes_use("own1"); h.themes_try(&b); run(200); h.themes_delete(1); run(200); check("  the one in use deleted: the try goes on", in_use("appy") && shows(&b));
    run(6000); check("  then appy", shows_id("appy"));
}
static void telling(void)
{
    fresh();
    themes_state_t s = h.themes_state();
    check("state: a built-in has no colours in it", !strcmp(s.id, "appy") && !s.c[0]);
    add("Mine", 1); h.themes_use("own0"); s = h.themes_state();
    check("  an own one has", !strcmp(s.id, "own0") && !strcmp(s.c, "293643505D6A7784919EABB8C5D2DFECF906"));
    six_t b = six(2); h.themes_use("fifi"); h.themes_try(&b); s = h.themes_state();
    check("  one that's tried too, before it's drawn", !strcmp(s.id, "fifi") && !strncmp(s.c, "525F6C", 6) && strlen(s.c) == 36);
    now_us += 5100000; s = h.themes_state(); check("  until it has run out", !s.c[0]);
    run(1000); writes = redraws = 0;
    for (int i = 0; i < 1000; i++) { h.themes_state(); list(); h.themes_count(); now_us += 20000; draw(); tick(); }
    check("a phone that only looks: nothing written, nothing drawn", !writes && !redraws);
}
static void moving(void)
{
    fresh();
    for (int k = 0; k < 2; k++) {       // on sticks, and between two parts of a trip
        add(k ? "B" : "A", k + 1);
        body.state = k ? ST_IDLE : ST_DRIVE; mi.nav = k ? NAV_GOING : NAV_NONE;
        writes = 0;
        six_t s = six(k + 1);
        h.themes_use(k ? "own1" : "own0"); draw();
        check(k ? "  on a trip too" : "used while she drives: seen at once", shows(&s));
        run(20000); check("  nothing written while she moves", !writes);
        body.state = ST_IDLE; mi.nav = NAV_NONE;
        run(300); check("  she stands: the theme, then that it's in use", writes == 2 && !strcmp(nvs, k ? "own1" : "own0"));
    }
}
static void meanwhile(void) { save(0, "Late", 8); }
static void meanwhile_gone(void) { h.themes_delete(0); }
static void meanwhile_use(void) { h.themes_use("fifi"); }
static void failing(void)
{
    fresh();
    add("A", 1); at_write = meanwhile; run(1000); boot();
    check("changed while it's being written: the later one in the end", is(0, "Late", 8));
    save(0, "A", 1); at_write = meanwhile_gone; run(1000); boot(); check("  deleted meanwhile: gone", !count());
    add("A", 1); run(200); h.themes_use("own0"); at_write = meanwhile_use; run(1000); boot(); check("  another one picked meanwhile", in_use("fifi"));
    no_writes = true; save(0, "B", 2); h.themes_use("own0"); writes = 0; run(5000);
    check("flash refuses: once, not ten times a second", writes == 1);
    no_writes = false; run(11000); check("  again after 10 s", !strcmp(nvs, "own0")); boot(); check("  then it's there", is(0, "B", 2) && in_use("own0"));
    nvs_broken = true; h.themes_use("system"); run(1000); add("C", 3); run(1000); nvs_broken = false;
    boot(); check("the name of the one in use refused: the themes are still saved", is(1, "C", 3));
    h.themes_use("system"); nvs_broken = true; run(1000); nvs_broken = false; run(11000); check("  it's tried again too", !strcmp(nvs, "system"));
    no_memory = true; boot(); no_memory = false; six_t s = six(1); int i;
    check("no memory: appy, everything else busy", shows_id("appy") && in_use("appy") && h.themes_use("fifi") == M_BUSY && h.themes_try(&s) == M_BUSY && h.themes_save(255, &s, "X", &i) == M_BUSY &&
          h.themes_delete(0) == M_BUSY && h.themes_count() == 5 && (h.themes_end(), run(300), shows_id("appy")) && !writes && !strcmp(list(), "{\"themes\":[],\"cur\":\"appy\",\"tv\":0}"));
}
static void calmly(void)                // a phone's finger on a colour field, 16 new ones a second: a stop of hers must not wait for a redraw each time
{
    static const char *const WHAT[] = {"standing: every colour is drawn", "she moves: at most 3 a second", "she plans a way: the same", "a step: the same"};
    for (int k = 0; k < 4; k++) {
        fresh(); run(1000); body.online = true; body.state = k == 1 ? ST_ROUTE : ST_IDLE; mi.nav = k == 2 ? NAV_GOING : NAV_NONE; stepping = k == 3;
        six_t s = six(1);
        int n = redraws;
        for (int i = 0; i < 64; i++) { s.c[0][0] += 8; h.themes_try(&s); run(60); }
        n = redraws - n; bool ok = k ? n >= 9 && n <= 13 : n >= 60;
        run(400);
        check(WHAT[k], ok && shows(&s)); if (!ok) printf("     %d in 3.8 s\n", n);
        n = redraws; run(2000); ok = redraws == n; h.themes_end(); run(400); check("  the last one lands, and only once; over: her own", ok && redraws == n + 1 && shows_id("appy"));
    }
    body = (body_t){0}; mi.nav = NAV_NONE; stepping = false;
}
static void starting(void)
{
    fresh(); strcpy(nvs, "own3"); boot(); check("own3 in use, but nothing there: appy", in_use("appy") && shows_id("appy"));
    for (int k = 0; k < 4; k++) add((char[]){'A' + k, 0}, k);
    run(1000); boot(); check("  a later one in that place isn't suddenly in use", in_use("appy") && count() == 4);
    static const char *const ODD[] = {"neon", "own8", "own", "own3x", "a much longer one"};
    bool all = true;
    for (int i = 0; i < 5; i++) { strcpy(nvs, ODD[i]); boot(); run(500); all = all && in_use("appy") && shows_id("appy") && !writes && !strcmp(nvs, ODD[i]); }
    check("an id it doesn't know: appy, flash left alone", all);
    strcpy(nvs, "neon"); boot(); h.themes_use("appy"); run(200); check("  until she's told: then also appy is written", !strcmp(nvs, "appy"));
    static const char *const ID[5] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    all = true;
    for (int i = 0; i < 5; i++) { strcpy(nvs, ID[i]); boot(); all = all && in_use(ID[i]) && shows_id(ID[i]); }
    check("the built-in ones, as the firmware before saved them", all);

    fresh(); add("A", 1); add("B", 2); h.themes_use("own1"); run(1000);
    static uint8_t odd[100];
    in_tick = true;
    tick_writes = 0; memcpy(odd, "T\2\1Z", 4); h.rec_write(REC_THEME + 2, odd, 22);         // a newer firmware's
    in_tick = false; boot(); add("C", 3);
    check("a record it doesn't understand: left alone, its place isn't free", count() == 3 && is(3, "C", 3) && h.themes_delete(2) == M_BAD);
    fake_bad_at = 0xF0000 + 2 * 0x1000 + 20; boot();
    check("the one in use can't be read: appy", in_use("appy") && count() == 1);
    run(1000); check("  nothing written over it", !strcmp(nvs, "own1") && !writes); fake_bad_at = -1;
    boot(); check("  readable again: in use again", in_use("own1") && is(1, "B", 2));
    for (int n = 0; n < 24; n++) {                                          // every length, every byte wrong: never a crash
        uint8_t r[24] = "T\1\3Abc"; r[n] ^= 0x85;
        in_tick = true; tick_writes = 0; h.rec_write(REC_THEME + 4, r, 24 - n % 3); in_tick = false; boot(); list();
    }
    check("damaged ones: it starts", true);
}
static void cuts(void)                  // the power goes at every step of: a change of the one in use, a new one + use, a delete,
{                                       // and all of it at once after a drive
    static uint8_t was[0x10000];
    static const char *const WHAT[] = {"power cut in a change: the old or the new one, still in use", "  in a new one that's then used", "  in deleting the one in use",
        "  while she drove: a new one used, the old one deleted, a third in its place. Never the third, nobody picked it"};
    for (int what = 0; what < 4; what++) {
        fresh(); add("Old", 1); h.themes_use("own0"); run(1000);
        memcpy(was, fake_flash + 0xF0000, sizeof was);
        int wrong = 0, olds = 0, news = 0;
        for (int torn = 0; torn < 4; torn++)
            for (int n = 0; n < 100; n++) {
                memcpy(fake_flash + 0xF0000, was, sizeof was); strcpy(nvs, "own0"); boot();
                fake_power(n, torn);
                if (what == 0) save(0, "New", 2);
                else if (what == 1) { add("New", 2); h.themes_use("own1"); }
                else if (what == 2) h.themes_delete(0);
                else {
                    body.state = ST_DRIVE; add("New", 2); h.themes_use("own1"); h.themes_delete(0); add("Third", 3); run(300);
                    body.state = ST_IDLE;
                }
                run(400);
                boot();
                bool old = is(0, "Old", 1), new = what == 0 ? is(0, "New", 2) : what == 2 ? !old : is(1, "New", 2), ok;
                if (what == 0) ok = old != new && count() == 1 && in_use("own0");
                else if (what == 1) ok = old && count() == 1 + new && (in_use("own0") || (new && in_use("own1")));
                else if (what == 3) ok = old != is(0, "Third", 3) && ((old && in_use("own0")) || (new && in_use("own1")));
                else ok = count() == old && (in_use("appy") || (old && in_use("own0")));
                wrong += !ok; olds += !new; news += new;
            }
        if (wrong) printf("     %d wrong\n", wrong);
        check(WHAT[what], !wrong && olds && news);
    }
}

int main(int argc, char **argv)
{
    dir = argc > 1 ? argv[1] : ".";
    keeping();
    names();
    deleting();
    trying();
    telling();
    calmly();
    moving();
    failing();
    starting();
    cuts();
    check("no rule broken: flash only in map_task, standing, one a tick, no lock; drawn only in the draw tick", !broken);
    check("nothing below the themes' places touched", !fake_old_touched);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
