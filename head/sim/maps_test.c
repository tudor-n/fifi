// Her list of maps on the PC: the real maps.c, map.c, mapdef.c, rec.c and store.c on a fake flash, with power that
// goes and a restart after it. maps.sh builds and runs it.
#include <dlfcn.h>
#include <stdio.h>
#define FAKE_FLASH_IMPL
#include "fake_flash.h"
#include "maps_fake.h"
#undef free
#include "map.h"
#include "maps.h"
#include "rec.h"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

// ---- her code, fresh after every restart
#define EACH(X) X(map_init) X(map_feed) X(map_tick) X(map_go) X(map_dock) X(map_stop) X(map_put) X(map_info) X(map_pack_cells) X(map_worth_saving) \
    X(mapdef_pack) X(mapdef_unpack) X(maps_start) X(maps_save) X(maps_use) X(maps_delete) X(maps_copy) X(maps_new_here) X(maps_put) X(maps_put_dock) X(maps_dock_here) \
    X(maps_list) X(maps_get) X(maps_row) X(maps_def) X(maps_line) X(maps_line_save) X(maps_line_delete) X(maps_lines) X(maps_state) X(maps_tick) X(rec_read) X(rec_write)
#define X(f) typeof(&f) f;
static struct { EACH(X) } h;
#undef X

// ---- the clock, her body
static int64_t now_us = 1000000;
int64_t esp_timer_get_time(void) { return now_us; }
uint32_t esp_random(void) { static uint32_t r = 5; return r = r * 1664525 + 1013904223; }
static body_t body;
body_t link_body(void) { return body; }
void link_send(uint8_t c, uint8_t a) { if (c == CMD_STOP) body.state = ST_IDLE; }
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode) { return true; }
esp_err_t nvs_get_str(nvs_handle_t n, const char *key, char *v, size_t *len) { return ESP_FAIL; }      // themes_test.c has the themes
esp_err_t nvs_set_str(nvs_handle_t n, const char *key, const char *v) { return ESP_FAIL; }
static bool moving(void) { return link_moving(body) || h.map_info().nav == NAV_GOING; }

// ---- rules every call has to keep, whatever the test is about
static bool in_tick, in_start, no_writes, was_moving;    // was_moving: as maps_tick() was called
static size_t worn, worn_end;           // writing between these fails
static int worn_times;                  // ... so often, 0 = always
static int broken, held_n, records, tick_records;
static bool rule(const char *what, bool ok) { if (!ok && !broken++) printf("     broken: %s\n", what); return ok; }
static void (*at_write)(void), (*at_unlock)(void);      // another task gets in between, once: in a write, ...
static int unlock_n;                                    // ... or at the n-th unlock from now, 0 = never
static bool inner;                                      // also when only map.c's own lock is free: enough to start a trip
static void hook(void (**f)(void)) { void (*g)(void) = *f; *f = NULL; if (g) g(); }
static int mutex[8], mutexes;
SemaphoreHandle_t t_mutex(void) { return &mutex[mutexes++]; }
void t_lock(SemaphoreHandle_t m)
{
    int *k = m, me = k - mutex;                         // map.c's is the first, maps.c's the second: always 1 before 0
    rule("a lock is taken twice", !*k);
    rule("the locks are taken in the wrong order", !(me == 1 && mutex[0]));
    *k = 1;
    held_n++;
}
void t_unlock(SemaphoreHandle_t m) { *(int *)m = 0; held_n--; if (in_tick && (!held_n || (inner && !mutex[0])) && unlock_n && !--unlock_n) hook(&at_unlock); }
esp_err_t t_read(const esp_partition_t *p, size_t off, void *dst, size_t n)
{
    rule("flash read outside map_task", in_tick || in_start);
    rule("flash read with a lock held", !held_n);
    return esp_partition_read(p, off, dst, n);
}
static bool is_worn(size_t off)
{
    if (off < worn || off >= worn_end) return false;
    if (worn_times && !--worn_times) worn = worn_end = 0;
    return true;
}
static void may_write(void)
{
    rule("flash written outside map_task", in_tick);
    rule("flash written with a lock held", !held_n);
}
static void record(void)                // one begins
{
    may_write();
    rule("written while she moves", !was_moving);
    rule("more than one record in a tick", !tick_records++);
    records++;
}
esp_err_t t_erase(const esp_partition_t *p, size_t off, size_t n)
{
    record();
    return no_writes || is_worn(off) ? ESP_FAIL : esp_partition_erase_range(p, off, n);
}
esp_err_t t_write(const esp_partition_t *p, size_t off, const void *src, size_t n)
{
    may_write();
    hook(&at_write);
    return no_writes ? ESP_FAIL : esp_partition_write(p, off, src, n);
}
static int nvs_map = -1, nvs_new = -1;
esp_err_t nvs_get_u8(nvs_handle_t n, const char *key, uint8_t *v) { if (strcmp(key, "map") || nvs_map < 0) return ESP_FAIL; *v = nvs_map; return ESP_OK; }
esp_err_t nvs_set_u8(nvs_handle_t n, const char *key, uint8_t v) { if (strcmp(key, "map")) return ESP_FAIL; nvs_new = v; return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t n)
{
    record();
    if (no_writes || fake_dead || !fake_step()) return ESP_FAIL;
    nvs_map = nvs_new;
    return ESP_OK;
}

// ---- memory
typedef struct block { struct block *next, *prev; } block_t;
static block_t blocks = {&blocks, &blocks};
static int live;
static bool no_grid;                    // no room for a whole map's cells
void *t_alloc(size_t n)
{
    if (no_grid && n == MAP_N * MAP_N) return NULL;
    block_t *b = calloc(1, sizeof *b + n);
    b->next = blocks.next; b->prev = &blocks;
    b->next->prev = blocks.next = b;
    live++;
    return b + 1;
}
void t_free(void *p)
{
    if (!p) return;
    block_t *b = (block_t *)p - 1;
    b->next->prev = b->prev; b->prev->next = b->next;
    live--;
    free(b);
}

// ---- switched on; time
static const char *dir;
static bool tight;                      // the next start has no memory for the map she's on
static void boot(void)
{
    static void *so;
    char path[512];
    if (so) dlclose(so);
    while (blocks.next != &blocks) t_free(blocks.next + 1);
    fake_power(-1, 0);
    memset(mutex, 0, sizeof mutex);
    mutexes = held_n = 0;
    at_write = at_unlock = NULL;
    unlock_n = 0;
    body = (body_t){0};
    snprintf(path, sizeof path, "%s/her.so", dir);
    so = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!so) { printf("FAIL %s\n", dlerror()); exit(1); }
#define X(f) h.f = (typeof(h.f))dlsym(so, #f);
    EACH(X)
#undef X
    h.map_init();
    in_start = true;
    no_grid = tight;
    h.maps_start();
    in_start = no_grid = tight = false;
}
static void feed(void) { if (body.online) h.map_feed(&body); }
static void run(int ms)                 // map_task and the link
{
    for (; ms > 0; ms -= 100) {
        now_us += 100000;
        feed();
        h.map_tick();
        in_tick = true; was_moving = moving(); tick_records = 0;
        h.maps_tick();
        in_tick = false;
    }
}
static void on(void) { body = (body_t){.online = true, .state = ST_IDLE, .flags = 1, .front = 255}; run(200); }      // the Pico answers, she stands
static void drive(int mm)               // straight on with the sticks, then she stands
{
    body.state = ST_DRIVE;
    for (int i = 0; i < mm / 20; i++) { body.x += 20; feed(); }
    body.state = ST_IDLE;
    feed();
}
static void quiet(void) { for (int i = 0; i < 900 && h.maps_state().unsaved; i++) run(100); }

// ---- what she has
static uint8_t buf[MAP_PACK_MAX], buf2[MAP_PACK_MAX], msg[MAPS_IN_MAX + 8];
static mapdef_t def;
static bool get(int i) { uint8_t id; int n = h.maps_get(i, buf); return n && h.mapdef_unpack(buf, n, &def, &id, NULL, NULL) && id == i; }
static const char *name(int i) { return get(i) ? def.name : "-"; }
static int count(void) { int n = 0; for (int i = 0; i < MAPS; i++) n += h.maps_get(i, buf) > 0; return n; }
static const char *list(void) { static char s[MAPS_LIST_MAX + 1]; int n = h.maps_list(s, MAPS_LIST_MAX); s[n] = 0; return s; }
static bool k_of(int i) { char q[16]; snprintf(q, sizeof q, "{\"i\":%d,", i); const char *s = strstr(list(), q); return s && (s = strstr(s, "\"k\":")) && s[4] == '1'; }
static int cells(uint8_t *o) { return h.map_pack_cells(o); }
static bool nothing_learned(void) { return cells(buf2) == 11; }
static bool blank(int i)                // "My map" as she makes it
{
    return get(i) && !strcmp(def.name, "My map") && def.learn && def.starts == 1 && !def.start[0].x && !def.start[0].y && !def.start[0].h && !def.n_rect && !def.n_line;
}
static mapdef_t desk(const char *n)
{
    mapdef_t d = {.n_rect = 2, .rect = {{SHAPE_DESK, -300, -700, 300, 700}, {SHAPE_THING, -280, -100, -130, 350}}, .starts = 5};
    d.start[0] = (spot_t){-201, 581, -900};
    d.start[2] = (spot_t){-201, 700, 0};                // C: over the edge
    strcpy(d.name, n);
    return d;
}
static maps_r save(const mapdef_t *d, int id, const int16_t (*erase)[2], int n, int *i)
{
    int len = h.mapdef_pack(d, id, msg);
    msg[len++] = n & 255; msg[len++] = n >> 8;
    if (n) memcpy(msg + len, erase, 4 * n);
    return h.maps_save(msg, len + 4 * n, i);
}
static int add(const char *n) { mapdef_t d = desk(n); int i = -1; return save(&d, 255, NULL, 0, &i) == M_OK ? i : -1; }
static maps_r line(int slot, const char *n, int points, int *out)
{
    int k = strlen(n), len = 0;
    msg[len++] = 'R'; msg[len++] = 1; msg[len++] = slot; msg[len++] = k;
    memcpy(msg + len, n, k); len += k;
    msg[len++] = points;
    for (int i = 0; i < 4 * points; i++) msg[len++] = i * 7 + slot;
    return h.maps_line_save(msg, len, out);
}

// ---- the older firmware's map
static void old_map(int w, int hgt, bool damaged)
{
    int n = 0;
    uint8_t *p = buf;
    p[n++] = 'M'; p[n++] = 1;
    int16_t q[4] = {-w / 2, -hgt / 2, w, hgt};
    memcpy(p + n, q, 8); n += 8;
    for (int i = 0; i < (w * hgt + 3) / 4; i++) p[n++] = i % 3 ? 0x55 : 0xD9;
    if (w * hgt % 4) p[n - 1] &= (1 << w * hgt % 4 * 2) - 1;
    p[n++] = 2;                                         // and the last way
    memset(p + n, 9, 8); n += 8;
    uint32_t head[2] = {n, esp_rom_crc32_le(0, p, n)};
    if (damaged) p[12] ^= 1;
    memset(fake_flash, 0xFF, 0x8000);
    memcpy(fake_flash, head, 8);
    memcpy(fake_flash + 8, p, n);
}
static void fresh(void) { fake_reset(); nvs_map = -1; no_writes = false; worn = worn_end = 0; worn_times = 0; }
static void wear(int id) { int cells = id >= REC_CELLS; worn = 0x10000 + (cells ? 0x4000 * 10 + 0x10000 * (id - REC_CELLS) : 0x4000 * id); worn_end = worn + (cells ? 0x10000 : 0x4000); }     // both places of a record

// Whatever `act` starts, the power goes at every step of it (every stride-th, and all of the first and last 60). After the restart `ok` has to hold,
// and once more when she has had time to finish
static uint8_t image[0xF0000], image2[0x10000];
static void cuts(const char *what, int stride, void (*act)(void), bool (*ok)(void))
{
    int nvs = nvs_map, wrong = 0, points = 0;
    memcpy(image, fake_flash, sizeof image);
    long steps = 100000000, last = 0;
    boot(); fake_power(steps, 0); on();
    if (act) act();
    run(500);
    quiet();
    last = steps - fake_left;
    bool whole = ok() && !h.maps_state().unsaved && last > 0;
    for (int torn = 0; torn < 4; torn++) for (long n = 0; n < last; n++) {
        if (n > 60 && n < last - 60 && n % stride) continue;
        memcpy(fake_flash, image, sizeof image);
        nvs_map = nvs;
        boot(); fake_power(n, torn); on();
        if (act) act();
        for (int i = 0; i < 100 && !fake_dead; i++) run(100);
        points++;
        bool died = fake_dead, a, b;
        boot(); on();
        a = ok();
        quiet();
        b = ok() && !h.maps_state().unsaved;
        boot();
        if (!(died && a && b && ok()) && !wrong++) printf("     first: torn %d, step %ld of %ld: %d %d %d %d\n", torn, n, last, died, a, b, ok());
    }
    bool good = whole && !wrong && !fake_old_touched;
    printf("%s power cut: %s (%d cuts, %d wrong%s)\n", good ? "ok  " : "FAIL", what, points, wrong, whole ? "" : ", wrong without one too");
    bad += !good;
}

static int want_n;
static uint8_t want[MAP_CELLS_MAX];
static bool carried(void) { return count() == 1 && blank(0) && h.maps_state().cur == 0 && cells(buf2) == want_n && !memcmp(buf2, want, want_n) && k_of(0) && h.map_info().lost; }
static bool empty_one(void) { return count() == 1 && blank(0) && nothing_learned() && !k_of(0); }
static void first_start(void)
{
    fresh(); old_map(6, 5, false);
    memcpy(want, buf, want_n = 10 + 8); want[want_n++] = 0;
    memcpy(image2, fake_flash, sizeof image2);
    boot(); on();
    check("first start: the old map is \"My map\", auto learn on, A at 0,0,0", carried());
    quiet(); boot(); on();
    check("  and after a restart, from the new records", carried() && !h.maps_state().unsaved);
    check("  the older firmware still finds its map", !memcmp(image2, fake_flash, sizeof image2) && !fake_old_touched);
    fresh(); old_map(6, 5, false); cuts("first start", 1, NULL, carried);
    fresh(); old_map(150, 200, false);
    memcpy(want, buf, want_n = 10 + 7500); want[want_n++] = 0;
    cuts("first start, a big old map", 397, NULL, carried);
    fresh(); old_map(6, 5, true); boot(); on();
    check("a damaged old map: an empty \"My map\", and she knows where she is", empty_one() && !h.map_info().lost);
    fresh(); old_map(6, 5, true); cuts("first start, a damaged old map", 1, NULL, empty_one);
    fresh(); boot(); on();
    check("no old map: an empty \"My map\"", empty_one() && !h.map_info().lost);
    fresh(); cuts("first start, no old map", 1, NULL, empty_one);
    fresh(); old_map(6, 5, false); memcpy(want, buf, want_n = 18); want[want_n++] = 0;
    fake_bad_at = 20; records = 0; boot(); on(); run(60000);
    bool wrote = records;
    fake_bad_at = -1; boot(); on();
    check("the old map can't be read this time: it's carried over the next time", !wrote && carried());
    fresh(); old_map(6, 5, false); fake_bad_at = 0x10000 + 2 * 0x2000 * 3; records = 0;
    boot(); on(); quiet();
    check("a record can't be read: that isn't a first start, and its place isn't taken", count() == 1 && blank(0) && nothing_learned() && fake_flash[0x10000 + 2 * 0x2000 * 3] == 0xFF);
    for (int i = 0; i < 8; i++) add("More");
    mapdef_t d = desk("One too many"); int i;
    check("  eight more, then it's full", count() == 9 && save(&d, 255, NULL, 0, &i) == M_FULL && !h.maps_get(3, buf));
}
static void ten(void)
{
    fresh(); boot(); on();
    bool ok = true;
    char n[20];
    for (int i = 1; i < 10; i++) { snprintf(n, sizeof n, "Desk %d", i); ok = add(n) == i && ok; }
    unsigned lv = h.maps_state().lv;
    mapdef_t d = desk("Eleven"); int i = 77;
    check("ten maps, an eleventh: full", ok && count() == 10 && save(&d, 255, NULL, 0, &i) == M_FULL && i == 77 && h.maps_copy(2) == M_FULL && h.maps_new_here() == M_FULL && count() == 10 && h.maps_state().lv == lv);
    check("  not in flash yet, and it says so", h.maps_state().unsaved);
    quiet(); boot(); on();
    ok = count() == 10;
    for (i = 1; i < 10; i++) { snprintf(n, sizeof n, "Desk %d", i); ok = ok && !strcmp(name(i), n) && def.n_rect == 2 && def.starts == 5 && def.start[0].y == 581 && !def.learn; }
    check("  all there after a restart", ok && blank(0) && !h.maps_state().unsaved);

    char seen[MAPS_LIST_MAX + 1];
    ok = true;
    for (i = 0; i < 10; i++) {
        get(i); d = def;
        strcpy(d.name, "\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600");
        ok = ok && strlen(d.name) == 48 && save(&d, i, NULL, 0, &(int){0}) == M_OK;
    }
    strcpy(seen, list());
    char path[512]; snprintf(path, sizeof path, "%s/list.json", dir);
    FILE *f = fopen(path, "w"); fputs(seen, f); fclose(f);
    check("ten names of 48 bytes fit into the list", ok && strlen(seen) < MAPS_LIST_MAX && seen[strlen(seen) - 1] == '}');
    char small[100]; memset(small, 'x', sizeof small);
    check("  never more than there's room for", h.maps_list(small, 60) < 60 && small[60] == 'x');
}
static void saving(void)
{
    fresh(); boot(); on();
    int i = add("Desk 1"), j = -1;
    get(i); mapdef_t d = def;
    uint16_t rev = d.rev;
    strcpy(d.name, "Changed");
    unsigned lv = h.maps_state().lv;
    check("save over it: rev goes up", save(&d, i, NULL, 0, &j) == M_OK && j == i && !strcmp(name(i), "Changed") && def.rev == (uint16_t)(rev + 1) && h.maps_state().lv == lv + 1);
    strcpy(d.name, "Late");
    check("save with an old rev: old, nothing changed", save(&d, i, NULL, 0, &j) == M_OLD && !strcmp(name(i), "Changed") && def.rev == (uint16_t)(rev + 1) && h.maps_state().lv == lv + 1);
    d.rev = rev + 2; check("  or one from nowhere", save(&d, i, NULL, 0, &j) == M_OLD);
    check("save over a map that isn't there: bad", save(&d, 5, NULL, 0, &j) == M_BAD && count() == 2);
    int len = h.mapdef_pack(&d, 255, msg);
    check("a save without its erase part: bad", h.maps_save(msg, len, &j) == M_BAD && h.maps_save(msg, 0, &j) == M_BAD && h.maps_save(msg, -5, &j) == M_BAD && count() == 2);
    bool all = true;
    msg[len] = msg[len + 1] = 0;
    for (int n = 0; n < len + 2; n++) all = all && h.maps_save(msg, n, &j) == M_BAD;
    check("  or cut short anywhere", all && count() == 2);
    static const uint8_t ref[] = {0x44,1,0xff,0,0,0,6,0x44,0x65,0x73,0x6b,0x20,0x31,2,1,0xd4,0xfe,0x44,0xfd,0x2c,1,0xbc,2,2,0xe8,0xfe,0x9c,0xff,0x7e,0xff,0x5e,1,1,3,3,0x2c,1,0x70,0xfe,0xc8,0,0xda,0xfd,0,0,0x44,0xfd,1,0,0x37,0xff,0x45,2,0x7c,0xfc,0, 2,0,0,0,0,0,0x28,0,0,0};
    check("the contract's example goes in and comes back out", h.maps_save(ref, sizeof ref, &j) == M_OK && h.maps_get(j, buf) == 56 && buf[2] == j && !memcmp(buf, ref, 2) && buf[3] == ref[3] && !memcmp(buf + 6, ref + 6, 50));

    // the map she's on: her place stays, the shapes and the eraser work at once
    fresh(); boot(); on(); drive(300); quiet();
    check("driving on a learning map: learned, and saved", !nothing_learned() && k_of(0) && !h.map_worth_saving());
    int x = h.map_info().x, before = cells(buf);
    get(0); d = def; rev = d.rev;
    static int16_t rub[ERASE_MAX][2];
    for (int k = 0; k < ERASE_MAX; k++) { rub[k][0] = -80 + k % 25 * 20; rub[k][1] = -80 + k / 25 * 20; }
    check("a save of her map with the eraser: her place stays, the learned cells go", save(&d, 0, rub, 200, &j) == M_OK && h.map_info().x == x && !h.map_info().lost && nothing_learned() && before > 11 && !k_of(0));
    quiet(); boot(); on();
    check("  also after a restart", nothing_learned() && !k_of(0) && blank(0) && def.rev == (uint16_t)(rev + 1));
    d = desk("Full"); d.n_rect = RECTS;
    for (int k = 0; k < RECTS; k++) d.rect[k] = (rect_t){SHAPE_THING, -3000, -3000, 3000, 3000};
    d.n_line = LINES;
    for (int k = 0; k < LINES; k++) d.line[k] = (line_t){SHAPE_EDGE, 25, 25 * k};
    d.starts = 63;
    int full = h.mapdef_pack(&d, 255, msg) + 2 + 4 * ERASE_MAX;
    check("the biggest map there can be", full <= MAPS_IN_MAX && save(&d, 255, rub, ERASE_MAX, &j) == M_OK && (quiet(), boot(), !strcmp(name(j), "Full")) && def.n_line == LINES);
}
static mapdef_t mv_d;
static bool all_refused(maps_r r)
{
    int i = 0;
    return save(&mv_d, 255, NULL, 0, &i) == r && save(&mv_d, 1, NULL, 0, &i) == r && h.maps_use(1) == r && h.maps_delete(1) == r && h.maps_copy(1) == r &&
           h.maps_new_here() == r && h.maps_put(0) == r && line(255, "L", 3, &i) == r && h.maps_line_delete(0) == r;
}
static void start_trip(void) { h.map_go(h.map_info().x + 300, 0, 1); }      // far enough: it's on for 4 s
static int cur_was;
static void while_moving(void)
{
    fresh(); boot(); on();
    int i;
    add("Desk"); line(255, "Way", 3, &i); quiet();
    get(1); mv_d = def; strcpy(mv_d.name, "Moving");
    unsigned lv = h.maps_state().lv;
    char was[MAPS_LIST_MAX + 1]; strcpy(was, list());
    bool ok = true;
    const uint8_t st[] = {ST_GESTURE, ST_ROUTE, ST_DRIVE};
    for (int k = 0; k < 3; k++) { body.state = st[k]; ok = all_refused(M_MOVING) && ok; }
    body.state = ST_IDLE; body.starting = true; ok = all_refused(M_MOVING) && ok; body.starting = false;
    start_trip(); ok = h.map_info().nav == NAV_GOING && all_refused(M_MOVING) && ok;
    h.map_stop();
    check("everything while she moves, or a trip is on: moving, nothing changed", ok && !strcmp(was, list()) && h.maps_state().lv == lv && strstr(list(), "\"cur\":0"));
    feed();

    drive(200);
    int n = cells(want); cur_was = h.maps_state().cur;
    check("a trip starts between use and the tick: accepted", h.maps_use(1) == M_OK && h.maps_new_here() == M_BUSY && h.maps_copy(0) == M_BUSY && h.maps_delete(0) == M_BUSY && h.maps_use(0) == M_BUSY);
    start_trip(); run(1000); h.map_stop(); body.state = ST_IDLE; run(1000); quiet();
    check("  dropped: the old map stays, with all of it", h.maps_state().cur == cur_was && cells(buf2) == n && !memcmp(want, buf2, n) && !h.map_info().lost && blank(0));
    check("  and the next one works", h.maps_use(1) == M_OK && (run(3000), h.maps_state().cur == 1) && h.map_info().lost);
    h.maps_use(0); run(3000);
    h.maps_put(0); drive(500);              // something new to save, so the job has flash work first
    check("a trip starts while the job is writing: dropped too", h.maps_use(1) == M_OK && (at_write = start_trip, run(1500), h.map_info().nav == NAV_GOING) && h.maps_state().cur == 0);
    h.map_stop(); body.state = ST_IDLE; run(2000);
    check("  nothing is left of it", h.maps_state().cur == 0 && h.maps_use(1) == M_OK); run(3000);

    // at every moment another task can get in: she's never on a mix
    int mix = 0, went = 0, switched = 0;
    for (int what = 0; what < 3; what++) for (int k = 1; k < 25; k++) {
        fresh(); boot(); on(); add("Desk"); drive(200); quiet(); drive(300);
        int n = cells(want);
        what == 0 ? h.maps_use(1) : what == 1 ? h.maps_delete(0) : h.maps_new_here();
        at_unlock = start_trip; unlock_n = k; inner = true;
        for (int t = 0; t < 12; t++) run(100);
        int c = h.maps_state().cur;
        bool going = h.map_info().nav == NAV_GOING, all = cells(buf2) == n && !memcmp(want, buf2, n);
        went += going; switched += c != 0;
        mix += c == 0 ? !all || h.map_info().lost || !h.maps_get(0, buf) : !nothing_learned() || (going && (what < 2 || h.map_info().lost)) || (what < 2 && !h.map_info().lost);
        at_unlock = NULL; inner = false; unlock_n = 0;
    }
    check("a trip starting at any lock of a use, delete or new: the old map and the trip, or the new one", !mix && went > 10 && switched > 10);
    printf("     (%d trips, %d switches)\n", went, switched);

    fresh(); boot(); on(); add("Desk"); quiet();
    // the Pico goes silent while she drives
    h.maps_use(0); run(3000); h.maps_put(0); feed();
    body.state = ST_DRIVE; feed(); body.online = false;
    check("silent in the middle of a drive: use is dropped, not tried for ever", h.maps_use(1) == M_OK && (run(3000), h.maps_state().cur == 0) && h.maps_put(0) != M_OK);
    on(); run(500);
    check("  heard again: still the old map, and it works", h.maps_state().cur == 0 && h.maps_use(1) == M_OK && (run(3000), h.maps_state().cur == 1));
}
static void putting(void)
{
    fresh(); boot(); on();
    int i = add("Desk"), j;
    h.maps_use(i); run(3000);
    check("another map: she's lost on it", h.maps_state().cur == i && h.map_info().lost && !h.map_info().same_ok);
    check("put on a start point that isn't there, or doesn't fit: bad", h.maps_put(1) == M_BAD && h.maps_put(2) == M_BAD && h.maps_put(-1) == M_BAD && h.maps_put(6) == M_BAD && h.maps_put(32) == M_BAD && h.map_info().lost);
    check("put on A: she knows it", h.maps_put(0) == M_OK && !h.map_info().lost && h.map_info().x == -201 && h.map_info().y == 581 && h.map_info().h == -900);
    h.maps_use(i); run(1000);
    check("use of the map she's on: her place stays", !h.map_info().lost && h.map_info().x == -201);
    // the dock
    check("no dock on this map: can't be put in it", h.maps_put_dock() == M_BAD && !h.map_info().has_dock);
    { uint16_t rev = h.maps_state().rev; unsigned lv = h.maps_state().lv; mapdef_t o; uint8_t id;
      check("the dock is where she stands: saved like any change", h.maps_dock_here() == M_OK && h.map_info().has_dock && h.maps_state().rev == (uint16_t)(rev + 1) && h.maps_state().lv > lv && h.maps_state().unsaved && !h.map_info().lost);
      check("  the spot is right", h.mapdef_unpack(buf, h.maps_get(i, buf), &o, &id, NULL, NULL) && o.has_dock && o.dock.x == -201 && o.dock.y == 581 && o.dock.h == -900);
      quiet(); boot(); on(); check("  after a restart: still there, she's lost, put in it she isn't", h.map_info().lost && h.map_info().has_dock && h.maps_dock_here() == M_BAD && h.maps_put_dock() == M_OK && !h.map_info().lost && h.map_info().x == -201 && h.map_info().h == -900);
      h.maps_use(0); run(3000); check("  another map has none", !h.map_info().has_dock); h.maps_use(i); run(3000); check("  and back", h.map_info().has_dock); h.maps_put(0); }
    mapdef_t d = desk("No start"); d.starts = 0;
    check("a map without a start point: saved, but not used", save(&d, 255, NULL, 0, &j) == M_OK && h.maps_use(j) == M_BAD);
    d = desk("Dock only"); d.starts = 0; d.has_dock = true; d.dock = (spot_t){-201, 581, -900};
    { int k; char js[MAPS_LIST_MAX], *p; bool ok = save(&d, 255, NULL, 0, &k) == M_OK && h.maps_use(k) == M_OK; run(3000);
      check("  a dock is enough: used, lost, and put in it she knows where she is", ok && h.maps_state().cur == k && h.map_info().lost && h.maps_put(0) == M_BAD && h.maps_put_dock() == M_OK && !h.map_info().lost && h.map_info().x == -201);
      h.maps_list(js, sizeof js); p = strstr(js, "Dock only"); check("  the list says which has a dock", p && strstr(p, "\"s\":0") && strstr(p, "\"d\":1}") && strstr(strstr(js, "No start"), "\"d\":0}") < p);
      h.maps_use(i); run(3000); h.maps_put(0); }
    check("no such map", h.maps_use(9) == M_BAD && h.maps_use(-1) == M_BAD && h.maps_use(10) == M_BAD && h.maps_delete(9) == M_BAD && h.maps_copy(255) == M_BAD && !h.maps_get(-1, buf) && !h.maps_get(10, buf));
    quiet(); boot(); on();
    check("the map she was on is the one after a restart, and she's lost", h.maps_state().cur == i && h.map_info().lost);
}
// She places herself only on a map that begins where she stands: nothing drawn, nothing learned, A at 0, 0, 0 and no other start point
static void switched_on(void)
{
    mapdef_t d = {.starts = 1, .start = {{0, 500, 0}}, .name = "Floor"};
    fresh(); boot(); on(); quiet(); boot(); on();
    check("off and on, on \"My map\": she's at 0, 0, 0 as before", blank(0) && !h.map_info().lost && !h.map_info().x && !h.map_info().y && !h.map_info().h);
    h.maps_dock_here(); quiet(); boot(); on();
    check("  with a dock on it, nothing learned: lost, she may not be in it. Nothing sends her", blank(0) && h.map_info().has_dock && h.map_info().lost && !h.map_info().same_ok && !h.map_go(300, 0, 1) && !h.map_dock(1));
    check("  put in it: she knows it", h.maps_put_dock() == M_OK && !h.map_info().lost && !h.map_info().x && !h.map_info().y);
    fresh(); boot(); on(); quiet();
    tight = true; boot(); on();
    check("  no memory for it at the start: she's lost", h.map_info().lost && !h.map_info().same_ok && blank(0));
    int i = -1;
    boot(); on(); save(&d, 255, NULL, 0, &i); h.maps_use(i); run(3000); h.maps_put(0); quiet(); boot(); on();
    check("a floor with A at 0, 500, nothing learned: after a restart she's lost on it", h.maps_state().cur == i && h.map_info().lost && !h.map_info().same_ok && !h.map_go(300, 0, 1));
    check("  put on A: at 0, 500", h.maps_put(0) == M_OK && !h.map_info().lost && !h.map_info().x && h.map_info().y == 500);
    h.maps_new_here(); run(3000); int c = h.maps_state().cur; bool knew = !h.map_info().lost;
    quiet(); boot(); on();
    check("new map by driving, not driven yet: she knows it, also after a restart", c > i && knew && h.maps_state().cur == c && !h.map_info().lost);
    for (int k = 0; k < MAPS; k++) if (k != 0) h.maps_delete(k), run(3000);
    h.maps_put(0); drive(200); quiet(); wear(REC_CELLS); fake_bad_at = worn; worn = worn_end = 0; boot(); on();
    check("what she learned can't be read at the start: lost, not at 0, 0, 0", count() == 1 && blank(0) && h.map_info().lost && !h.map_info().same_ok);
    fake_bad_at = -1;
}
static bool two_or_one(void) { return blank(0) && (count() == 1 || (count() == 2 && !strcmp(name(1), "Desk"))) && !k_of(1); }
static void del1(void) { h.maps_delete(1); }
static void del0(void) { h.maps_delete(0); }
static bool still_there(void)           // the old one with or without what it learned, or the new empty one; never the older firmware's
{
    int c = h.maps_state().cur, n = count();
    bool was = !strcmp(name(0), "Kitchen");
    if (was && n == 1 && c == 0) return true;
    if (was && n == 2) return blank(1);
    return n == 1 && blank(c) && nothing_learned() && !k_of(c);
}
static void deleting(void)
{
    fresh(); boot(); on();
    add("Desk"); add("Shelf"); drive(200); quiet();
    h.maps_use(1); run(3000); h.maps_put(0); quiet();
    int x = h.map_info().x;
    check("delete another map: she stays where she is", h.maps_delete(2) == M_OK && (run(1000), count() == 2) && h.map_info().x == x && !h.map_info().lost);
    h.maps_delete(1); run(3000);
    check("delete the one she's on: the first one left, with what it learned", count() == 1 && h.maps_state().cur == 0 && h.map_info().lost && !nothing_learned() && k_of(0));
    quiet(); boot(); on();
    check("  also after a restart", count() == 1 && h.maps_state().cur == 0 && !nothing_learned());
    mapdef_t d; get(0); d = def; strcpy(d.name, "Kitchen"); save(&d, 0, NULL, 0, &(int){0}); quiet();
    memcpy(image2, fake_flash, sizeof image2);
    old_map(6, 5, false);                               // must not come back
    static uint8_t all[0xF0000]; memcpy(all, fake_flash, sizeof all);
    int nvs = nvs_map;
    boot(); on(); h.maps_delete(0); run(3000);
    int c = h.maps_state().cur;
    check("delete the last one: a new empty \"My map\", and she knows where she is", count() == 1 && blank(c) && nothing_learned() && !k_of(c) && !h.map_info().lost && !h.map_info().x);
    memcpy(fake_flash, all, sizeof all); nvs_map = nvs;
    cuts("delete the last one", 1, del0, still_there);
    boot(); on(); quiet();
    fresh(); boot(); on(); add("Desk"); quiet();
    cuts("delete one", 1, del1, two_or_one);
}
static bool copy_whole(void)            // no copy, or one with all its cells
{
    if (count() == 1) return !k_of(1);
    static uint8_t a[MAP_PACK_MAX], b[MAP_PACK_MAX];
    in_start = true;
    int n = h.rec_read(REC_CELLS, a, sizeof a), m = h.rec_read(REC_CELLS + 1, b, sizeof b);
    in_start = false;
    return count() == 2 && !strcmp(name(1), "My map 2") && k_of(1) && n > 11 && m == n && !memcmp(a, b, n);
}
static void copy0(void) { h.maps_copy(0); }
static void copying(void)
{
    fresh(); boot(); on(); drive(400);
    int n = cells(want);
    h.maps_copy(0); run(200);
    check("a copy of the map she's on, before that's saved: shapes, start points, learned cells", count() == 2 && !strcmp(name(1), "My map 2") && def.starts == 1 && def.learn && k_of(1) && h.maps_state().cur == 0 && !h.map_info().lost);
    quiet(); boot(); on(); h.maps_use(1); run(3000);
    check("  used after a restart: all of it is there", cells(buf2) == n && !memcmp(want, buf2, n) && h.map_info().lost);
    h.maps_copy(1); run(3000); h.maps_copy(0); run(3000);
    check("names: 2, 3, ...", !strcmp(name(2), "My map 2 2") && !strcmp(name(3), "My map 3"));
    mapdef_t d = desk("\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4"); int i;
    save(&d, 255, NULL, 0, &i); h.maps_copy(i); run(3000);
    check("  cut to 16 characters", !strcmp(name(i + 1), "\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4\u00e4 2"));
    d = desk("\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600");
    save(&d, 255, NULL, 0, &i); h.maps_copy(i); run(3000);
    check("  and 48 bytes, between two characters", !strcmp(name(i + 1), "\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600 2"));
    fresh(); boot(); on(); drive(100); quiet();
    cuts("a copy", 7, copy0, copy_whole);

    // R11: the last place goes to a save
    fresh(); boot(); on();
    for (int k = 0; k < 8; k++) add("Desk");
    check("a copy is accepted, then a save takes the last place: the copy is dropped", h.maps_copy(0) == M_OK && add("Last") == 9 && (run(5000), count() == 10) && !strcmp(name(9), "Last"));
    h.maps_delete(9); run(3000);
    check("  the same with a new one by driving", h.maps_new_here() == M_OK && add("Last") == 9 && (run(5000), count() == 10) && h.maps_state().cur == 0 && !strcmp(name(9), "Last"));
}
static void driving(void)
{
    fresh(); boot(); on(); drive(400); body.h = 300; feed();
    int n = cells(want);
    check("new map by driving: accepted", h.maps_new_here() == M_OK); run(1500);
    int c = h.maps_state().cur;
    check("  \"Map 1\", auto learn on, A is where she stands, and she knows it", c == 1 && !strcmp(name(1), "Map 1") && def.learn && def.starts == 1 && !def.start[0].x && !def.start[0].h &&
          !h.map_info().lost && !h.map_info().x && !h.map_info().y && !h.map_info().h && nothing_learned());
    drive(200); quiet(); boot(); on();
    check("  it learns, and is there after a restart", h.maps_state().cur == 1 && !nothing_learned() && k_of(0) && k_of(1));
    h.maps_use(0); run(3000);
    check("  what she had learned on the map before was saved first", cells(buf2) == n && !memcmp(want, buf2, n));
    h.maps_new_here(); run(3000);
    check("  the next is \"Map 2\"", !strcmp(name(2), "Map 2"));
    h.maps_use(1); run(3000); h.maps_delete(1); run(3000); quiet();
    h.maps_new_here(); run(3000);
    check("  the first free number, and nothing of the map that was in this place", !strcmp(name(1), "Map 1") && nothing_learned() && !k_of(1));
}
static bool no_ghost(void) { return !h.maps_get(1, buf) || (!strcmp(name(1), "New") && !k_of(1)); }
static void add_new(void) { add("New"); }
static void damage(void)
{
    fresh(); boot(); on(); add("Desk 1"); add("Desk 2"); drive(200); quiet();
    h.maps_copy(0); run(3000); quiet();
    fake_flash[0x10000 + 0x4000 + 20] ^= 1;             // map 1, its only place that's written
    boot(); on();
    check("a damaged map is missing, the others load", count() == 3 && !h.maps_get(1, buf) && blank(0) && !strcmp(name(2), "Desk 2") && k_of(3));
    fake_flash[0x10000 + 0x4000 * 10 + 20] ^= 1;        // what map 0 learned
    boot(); on();
    check("damaged cells: nothing learned there, its shapes load", count() == 3 && blank(0) && nothing_learned() && !k_of(0));

    // a place whose cells are still there from a map that's gone
    fresh(); boot(); on(); drive(200); h.maps_copy(0); run(3000); quiet();
    memset(fake_flash + 0x10000 + 0x4000, 0xFF, 0x4000);
    boot(); on();
    check("cells without their map: the place is free", count() == 1 && !k_of(1));
    cuts("a new map where another one's cells still are", 1, add_new, no_ghost);
    add("New"); quiet(); boot(); on(); h.maps_use(1); run(3000);
    check("  it never gets them", h.maps_state().cur == 1 && nothing_learned());

    fresh(); boot(); on(); add("Desk 1"); quiet();
    nvs_map = 7; boot();
    check("the number of a map that isn't there: the first one", h.maps_state().cur == 0);
}
static int lines_n(void) { return h.maps_lines(buf) > 2 ? buf[2] : -1; }
static uint16_t rev_now;                // what the phone has
static void rename_it(void) { mapdef_t d = desk("Second"); d.rev = rev_now; save(&d, 1, NULL, 0, &(int){0}); }
static void again_it(void) { mapdef_t d = desk("Fourth"); d.rev = rev_now + 2; save(&d, 1, NULL, 0, &(int){0}); }
static void failing(void)
{
    fresh(); boot(); on(); add("First"); drive(200); quiet();
    int i;
    no_writes = true; records = 0;
    drive(200);
    mapdef_t d; get(1); d = def; strcpy(d.name, "Second"); save(&d, 1, NULL, 0, &i); line(255, "L", 5, &i);
    run(60000);
    check("a write that fails: still unsaved, tried again, not all the time", h.maps_state().unsaved && records >= 6 && records < 40);
    int n = cells(want);
    h.maps_use(1); run(5000);
    check("  she can still go to another map", h.maps_state().cur == 1);
    h.maps_use(0); run(5000);
    check("  and back, nothing learned is lost", h.maps_state().cur == 0 && cells(buf2) == n && !memcmp(want, buf2, n));
    no_writes = false; quiet(); boot(); on();
    check("  the flash works again: all of it is there", !strcmp(name(1), "Second") && lines_n() == 1 && cells(buf2) == n && !memcmp(want, buf2, n));

    fresh(); boot(); on(); add("First"); quiet();
    get(1); d = def; strcpy(d.name, "Mid"); rev_now = d.rev; save(&d, 1, NULL, 0, &i); at_write = rename_it;
    quiet();
    check("a save in the middle of a write with an old rev: refused", !strcmp(name(1), "Mid"));
    get(1); d = def; strcpy(d.name, "Third"); save(&d, 1, NULL, 0, &i); at_write = again_it;
    quiet(); boot(); on();
    check("  with the right one: that's what is in flash in the end", !strcmp(name(1), "Fourth") && def.rev == (uint16_t)(rev_now + 3));
}
static void worn_out(void)              // one record can't be written, the others can
{
    fresh(); old_map(6, 5, false); boot(); on();
    mapdef_t d; int i;
    get(0); d = def; strcpy(d.name, "Kitchen"); save(&d, 0, NULL, 0, &i); quiet(); wear(REC_DEF + 1);
    h.maps_delete(0); run(60000);
    check("the last one deleted, the new one can't be written: still unsaved, the old one stays in flash", blank(1) && count() == 1 && h.maps_state().unsaved);
    boot(); on();
    check("  so the older firmware's map doesn't come back", count() == 1 && !strcmp(name(0), "Kitchen"));

    fresh(); boot(); on(); add("Desk"); h.maps_use(1); run(3000); quiet(); wear(REC_DEF + 2);
    h.maps_new_here(); run(60000);
    int c = h.maps_state().cur; boot(); on();
    check("a new one that can't be written: after a restart she's on the one before", c == 2 && h.maps_state().cur == 1);

    fresh(); boot(); on(); drive(200); h.maps_copy(0); run(3000); quiet();
    wear(REC_CELLS + 1);
    h.maps_delete(1); run(3000); add("New"); run(3000);
    check("another map's cells can't be deleted: the new one in this place still never gets them", h.maps_use(1) == M_OK && (run(3000), h.maps_state().cur == 1) && nothing_learned() && !k_of(1));
    boot(); on();
    check("  and it isn't in flash before they're gone", count() == 1);

    // the only whole map in flash is one that's deleted: what comes after it still gets there
    fresh(); old_map(6, 5, false); boot(); on(); quiet();
    wear(REC_DEF + 1); worn_times = 1;
    h.maps_delete(0); run(1000); h.maps_delete(1); run(1000);
    quiet();
    c = h.maps_state().cur;
    check("the last one deleted, one failed write, deleted again: saved in the end", count() == 1 && blank(c) && nothing_learned() && !h.maps_state().unsaved);
    boot(); on();
    check("  and what was deleted stays away", count() == 1 && h.maps_state().cur == c && blank(c) && nothing_learned());

    fresh(); boot(); on(); quiet(); wear(REC_DEF + 1);
    h.maps_delete(0); run(3000);
    int to = add("New"); run(60000); boot(); on();
    check("the last one deleted, its follower's place worn out, a new one saved: that one is in flash", to > 0 && count() == 1 && !strcmp(name(to), "New"));

    fresh(); boot(); on(); drive(200); quiet();
    worn = 0x10000 + 0x4000; worn_end = 0x10000 + 0x4000 * 10;      // only place 0 is any good
    h.maps_delete(0); run(3000);
    for (int k = 2; k < MAPS; k++) add("Worn");
    to = add("Good"); run(60000); boot(); on();
    check("no other place left than the deleted one's: the new one still gets written", to == 0 && count() == 1 && !strcmp(name(0), "Good") && nothing_learned() && !k_of(0));

    fresh(); boot(); on(); drive(200); quiet();
    worn = 0x10000 + 0x4000; worn_end = 0x10000 + 0x4000 * 10;
    h.maps_delete(0); run(3000);
    drive(100);
    for (int k = 2; k < MAPS; k++) add("Worn");
    h.maps_copy(1); run(60000); boot(); on();
    check("  the same with a copy: with its own learned cells", count() == 1 && !strcmp(name(0), "My map 2") && k_of(0));
}
static int copy_n;
static uint8_t copy_want[MAP_PACK_MAX];         // what she had learned on the map that was copied
static bool good_or_old(void)           // "Good" with nothing learned, or the deleted one (what it learned may be gone); never the older firmware's
{
    if (count() < 1) return false;
    if (!strcmp(name(0), "Good")) return !k_of(0);
    int n = cells(buf2);
    if (!strcmp(name(0), "My map 2")) return n == 11 || (n == copy_n && !memcmp(buf2, copy_want, n));     // the copy: its own cells, or none yet
    return !strcmp(name(0), "Kitchen") && (n == 11 || (n == want_n && !memcmp(buf2, want, n)));      // never another map's cells
}
static bool a_copy;
static void only_place(void)
{
    worn = 0x10000 + 0x4000; worn_end = 0x10000 + 0x4000 * 10;
    h.maps_delete(0); run(300);
    for (int k = 2; k < MAPS; k++) add("Worn");
    if (a_copy) { drive(500); copy_n = cells(copy_want); h.maps_copy(1); } else add("Good");
    for (int i = 0; i < 50 && !fake_dead; i++) run(100);
    worn = worn_end = 0;
}
static void over_a_deleted(void)
{
    fresh(); boot(); on(); drive(200);
    mapdef_t d; get(0); d = def; strcpy(d.name, "Kitchen"); save(&d, 0, NULL, 0, &(int){0}); quiet();
    want_n = cells(want);
    old_map(6, 5, false);
    int nvs = nvs_map, wrong = 0, n = 0;
    memcpy(image, fake_flash, sizeof image);
    for (int k = 0; k < 2; k++) for (int torn = 0; torn < 4; torn++) for (n = 0; n < 400; n++) {
        a_copy = k;
        memcpy(fake_flash, image, sizeof image); nvs_map = nvs;
        boot(); on(); fake_power(n, torn); only_place();
        boot(); on();
        wrong += !good_or_old();
    }
    check("power cut at every step of a new map, or a copy, over a deleted one: one of the two, never a mix", !wrong && !strcmp(name(0), "My map 2") && k_of(0));
}
static void old_page(void)              // still has a map that was deleted since
{
    fresh(); boot(); on();
    int i = add("Desk"), j; quiet();
    get(i); mapdef_t old = def;
    h.maps_delete(i); run(3000); quiet();
    bool ok = add("Other") == i && save(&old, i, NULL, 0, &j) == M_OLD && !strcmp(name(i), "Other");
    h.maps_delete(i); run(3000); quiet(); h.maps_copy(0); run(3000);
    ok = ok && !strcmp(name(i), "My map 2") && save(&old, i, NULL, 0, &j) == M_OLD;
    h.maps_delete(i); run(3000); quiet(); h.maps_new_here(); run(3000);
    ok = ok && !strcmp(name(i), "Map 1") && save(&old, i, NULL, 0, &j) == M_OLD;
    check("an old page saves a deleted map, another one is in its place: old, whether saved, copied or driven", ok);
    get(0); uint16_t a = def.rev; get(i); check("  revs start anywhere", a || def.rev);
}
static void waiting(void)               // a job is accepted, not done yet
{
    fresh(); boot(); on();
    int i = add("Desk"), j; quiet();
    bool ok = h.maps_put(0) == M_OK;
    h.maps_use(i); ok = ok && h.maps_put(0) == M_BUSY; run(1000); ok = ok && h.maps_put(0) == M_OK;
    h.maps_delete(0); ok = ok && h.maps_put(0) == M_BUSY; run(1000); quiet();
    h.maps_new_here(); ok = ok && h.maps_put(0) == M_BUSY; run(1000); quiet();
    h.maps_copy(i); ok = ok && h.maps_put(0) == M_OK; run(1000);
    check("put on a start point while another map is on its way: busy", ok);
    get(i); mapdef_t d = def; d.starts = 0;
    int c = h.maps_state().cur;
    check("its start points go between use and the tick: not used", c != i && h.maps_use(i) == M_OK && save(&d, i, NULL, 0, &j) == M_OK && (run(3000), h.maps_state().cur == c) && !h.map_info().lost);
}
static void just_ended(void)            // a trip is over, no heartbeat since: what she found isn't lost
{
    fresh(); boot(); on(); add("Desk"); quiet();
    start_trip();
    body.state = ST_ROUTE;
    for (int i = 0; i < 10; i++) { body.x += 20; h.map_feed(&body); }
    body.state = ST_IDLE; h.map_feed(&body);
    h.map_stop();
    bool before = nothing_learned();
    h.maps_use(1);
    in_tick = true; was_moving = false;
    for (int i = 0; i < 5; i++) { tick_records = 0; h.maps_tick(); }
    in_tick = false;
    bool there = h.maps_state().cur == 1;
    run(1000); h.maps_use(0); run(3000);
    check("another map right after a trip: what she found on it is learned first", before && there && h.maps_state().cur == 0 && !nothing_learned());
}
static void lines(void)
{
    fresh(); boot(); on();
    int s = -1;
    bool ok = lines_n() == 0;
    for (int i = 0; i < SAVED; i++) ok = line(255, i % 2 ? "To the lamp" : "\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600", i ? 255 - i : 255, &s) == M_OK && s == i && ok;
    check("twelve lines, a thirteenth: full", ok && lines_n() == 12 && line(255, "No", 3, &s) == M_FULL && lines_n() == 12);
    int n = h.maps_lines(buf);
    memcpy(buf2, buf, n);
    check("  as many bytes as there's room for", n <= MAPS_LINES_MAX && buf[0] == 'L' && buf[1] == 1);
    quiet(); boot(); on();
    check("  all there after a restart", h.maps_lines(buf) == n && !memcmp(buf, buf2, n));
    unsigned lv = h.maps_state().lv;
    check("one of them changed, one deleted", line(4, "New name", 1, &s) == M_OK && s == 4 && h.maps_line_delete(7) == M_OK && lines_n() == 11 && h.maps_state().lv == lv + 2);
    n = h.maps_lines(buf); memcpy(buf2, buf, n);
    quiet(); boot(); on();
    check("  also after a restart", h.maps_lines(buf) == n && !memcmp(buf, buf2, n));
    check("  the free place is used again", line(255, "Again", 9, &s) == M_OK && s == 7);
    check("no such line", h.maps_line_delete(12) == M_BAD && h.maps_line_delete(-1) == M_BAD && (h.maps_line_delete(3), h.maps_line_delete(3) == M_BAD) && line(12, "x", 2, &s) == M_BAD && line(254, "x", 2, &s) == M_BAD);
    check("damaged ones", line(255, "x", 0, &s) == M_BAD && line(255, "", 2, &s) == M_BAD && line(255, "a\"b", 2, &s) == M_BAD && line(255, "12345678901234567", 2, &s) == M_BAD && line(255, "a\x01", 2, &s) == M_BAD && line(255, "\xC3", 2, &s) == M_BAD);
    line(255, "Whole", 20, &s); h.maps_line_delete(s);
    int len = 4 + 5 + 1 + 80;
    ok = true;
    for (int i = 0; i < len; i++) { uint8_t *c = malloc(i + 1); memcpy(c, msg, i); ok = ok && h.maps_line_save(c, i, &s) == M_BAD; free(c); }
    msg[len] = 0;
    check("  cut short anywhere, or too long", ok && h.maps_line_save(msg, len + 1, &s) == M_BAD && h.maps_line_save(msg, -1, &s) == M_BAD && h.maps_line_save(msg, len, &s) == M_OK);
}

// ---- for her own screen
static void screen(void)
{
    fresh(); boot(); on();
    add("One"); add("Gone"); add("Bucătărie");
    h.maps_delete(2); run(2000);
    maps_row_t r = h.maps_row(0);
    check("her screen's rows: the first map", r.there && !strcmp(r.name, "My map") && r.starts == 1 && r.learn && !r.dock);
    r = h.maps_row(3);
    check("  after a gap", !h.maps_row(2).there && r.there && !strcmp(r.name, "Bucătărie") && r.starts == 5 && !r.learn && h.maps_row(1).there);
    check("  none there", !h.maps_row(2).name[0] && !h.maps_row(4).there && !h.maps_row(-1).there && !h.maps_row(MAPS).there);
    static mapdef_t a;
    check("a map's shapes, a copy", h.maps_def(3, &a) && !strcmp(a.name, "Bucătărie") && a.n_rect == 2 && a.start[0].y == 581 && !h.maps_def(2, &a) && !h.maps_def(-1, &a) && !h.maps_def(MAPS, &a) && a.n_rect == 2);
    a.rect[0].x0 = 1234;
    check("  changing it changes nothing", get(3) && def.rect[0].x0 == -300);
    mapdef_t d = desk("Docked"); d.has_dock = true; d.dock = (spot_t){1, 2, 3};
    int i = -1;
    check("  with a dock, the row says so", save(&d, 255, NULL, 0, &i) == M_OK && h.maps_row(i).dock && h.maps_def(i, &a) && a.has_dock && a.dock.h == 3);

    int s = -1;
    static int16_t xy[255][2];
    char nm[49];
    bool ok = line(255, "To the lamp", 255, &s) == M_OK && s == 0;
    ok = ok && h.maps_line(0, nm, xy) == 255 && !strcmp(nm, "To the lamp");
    check("a saved line there and back", ok && !memcmp(xy, msg + 4 + 11 + 1, 4 * 255));
    const char *big = "\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600";
    ok = line(11, big, 2, &s) == M_OK && h.maps_line(11, nm, xy) == 2 && !strcmp(nm, big) && !memcmp(xy, msg + 4 + 48 + 1, 8);
    check("  in the last place, with the longest name", ok);
    check("  none there", !h.maps_line(1, nm, xy) && !h.maps_line(12, nm, xy) && !h.maps_line(-1, nm, xy));
    h.maps_line_delete(0);
    check("  a deleted one is gone", !h.maps_line(0, nm, xy));
    quiet(); boot(); on();
    check("  there after a restart", h.maps_line(11, nm, xy) == 2 && h.maps_row(i).dock);
}

// ---- anything in any order, with failing writes, trips in between and restarts
static unsigned seed = 7;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }
static void any(void)
{
    int i = rnd(MAPS + 1), out;
    char n[20]; snprintf(n, sizeof n, "N %d", rnd(1000));
    switch (rnd(14)) {
    case 0: case 1: add(n); break;
    case 2: case 3: if (get(i)) { mapdef_t d = def; strcpy(d.name, n); d.learn = rnd(2); if (rnd(4) == 0) d.rev++; save(&d, i, NULL, 0, &out); } break;
    case 4: h.maps_use(i); break;
    case 5: h.maps_delete(i); break;
    case 6: h.maps_copy(i); break;
    case 7: h.maps_new_here(); break;
    case 8: h.maps_put(rnd(3)); break;
    case 9: line(rnd(3) ? 255 : rnd(13), n, 1 + rnd(20), &out); break;
    case 10: h.maps_line_delete(rnd(13)); break;
    case 11: start_trip(); break;
    case 12: h.map_stop(); body.state = ST_IDLE; break;
    case 13: h.maps_state(); list(); h.maps_lines(buf); break;
    }
}
static void all_of_it(char *o)          // everything the phone can see
{
    o += sprintf(o, "%s|", list());
    for (int i = 0; i < MAPS; i++) { int n = h.maps_get(i, buf); o += sprintf(o, "%d %08x|", n, (unsigned)esp_rom_crc32_le(0, buf, n)); }
    int n = h.maps_lines(buf); o += sprintf(o, "%d %08x|", n, (unsigned)esp_rom_crc32_le(0, buf, n));
    n = cells(buf); sprintf(o, "%d %08x", n, (unsigned)esp_rom_crc32_le(0, buf, n));
}
static void storm(void)
{
    fresh(); boot(); on();
    int wrong = 0, most = 0, base = 0, lost = 0;
    static char a[4000], b[4000];
    for (int round = 0; round < 150; round++) {
        for (int k = 0; k < 40; k++) {
            if (rnd(3) == 0) at_write = any;
            if (rnd(3) == 0) { at_unlock = any; unlock_n = 1 + rnd(8); }
            any();
            if (rnd(6) == 0 && !moving() && !h.map_info().lost) drive(40 + 20 * rnd(8));
            no_writes = rnd(12) == 0;
            run(100 * rnd(15));
        }
        no_writes = false; at_write = at_unlock = NULL; unlock_n = 0;
        h.map_stop(); body.state = ST_IDLE; run(3000); quiet();
        if (h.maps_state().unsaved) lost++;
        if (!base) base = live;
        if (live > most) most = live;
        all_of_it(a);
        char *lv = strstr(a, "\"lv\":"); int cur = h.maps_state().cur;
        boot(); on();
        all_of_it(b);
        char *lw = strstr(b, "\"lv\":");
        if (!lv || !lw || cur != h.maps_state().cur || lv - a != lw - b || memcmp(a, b, lv - a) || strcmp(strstr(lv, "\"sh\""), strstr(lw, "\"sh\""))) if (!wrong++) printf("     round %d\n       %s\n       %s\n", round, a, b);
        if (rnd(3) == 0) {                              // the power goes somewhere in the middle of the next ones
            fake_power(rnd(20000), rnd(4));
            for (int k = 0; k < 30 && !fake_dead; k++) { any(); run(100 * rnd(15)); }
            boot(); on();
            if (count() < 1 || !h.maps_get(h.maps_state().cur, buf)) wrong++;
        }
    }
    printf("     (at most %d blocks of memory, %d after the first round)\n", most, base);
    check("6000 random things, trips, failing writes and cuts in between: after a restart it's all as it was", !wrong && !lost);
    check("  no memory lost", most <= base + 2);
}

int main(int argc, char **argv)
{
    dir = argc > 1 ? argv[1] : ".";
    if (argc > 2) seed = atoi(argv[2]);
    setvbuf(stdout, NULL, _IOLBF, 0);
    first_start();
    ten();
    saving();
    while_moving();
    putting();
    switched_on();
    deleting();
    copying();
    driving();
    damage();
    failing();
    worn_out();
    over_a_deleted();
    old_page();
    waiting();
    just_ended();
    lines();
    screen();
    storm();
    check("never: flash outside map_task, while she moves, below 0x10000 or with a lock held; locks in one order", !broken && !fake_old_touched);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
