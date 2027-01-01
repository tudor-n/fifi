// One map's shapes on the PC: the real mapdef.c. mapdef.sh builds and runs it.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mapdef.h"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

static const char *HEX = "4401ff000000064465736b20310201d4fe44fd2c01bc0202e8fe9cff7eff5e010103032c0170fec800dafd000044fd010037ff45027cfc00";
static const char *ERASE = "02000000000028000000";

static int hex(const char *s, uint8_t *out)
{
    int n = 0;
    for (unsigned v; sscanf(s, "%2x", &v) == 1; s += 2) out[n++] = v;
    return n;
}

static mapdef_t d, keep;
static uint8_t id;

// refused, and nothing written
static bool refused(const uint8_t *in, int len, bool with_erase)
{
    memset(&d, 0x5A, sizeof d);
    keep = d;
    id = 77;
    const uint8_t *e = NULL;
    int ne = -5;
    uint8_t *copy = malloc(len > 0 ? len : 1);              // its own size: reading past the end is caught
    memcpy(copy, in, len > 0 ? len : 0);
    bool ok = mapdef_unpack(copy, len, &d, &id, with_erase ? &e : NULL, with_erase ? &ne : NULL);
    free(copy);
    return !ok && !memcmp(&d, &keep, sizeof d) && id == 77 && !e && ne == -5;
}

// a definition built by hand, so that each limit can be broken alone
static uint8_t msg[8000];
static int len;
static void b1(int v) { msg[len++] = v; }
static void b2(int v) { b1(v & 255); b1(v >> 8 & 255); }
typedef struct {
    int version, id, learn, name_n, rects, rkind, x0, x1, lines, lkind, pts, last_pts, starts, letter, h, dock, erase;
    const char *name;
} make_t;
static const make_t OK = { .version = 1, .id = 3, .name = "a", .rects = 1, .rkind = 1, .x0 = 0, .x1 = 100, .lines = 1, .lkind = 3, .pts = 2, .starts = 1, .erase = -1 };
static int make(make_t m)
{
    len = 0;
    b1('D'); b1(m.version); b1(m.id); b1(m.learn); b2(0x1234);
    int n = m.name_n ? m.name_n : (int)strlen(m.name);
    b1(n);
    memcpy(msg + len, m.name, n); len += n;
    b1(m.rects);
    for (int i = 0; i < m.rects; i++) { b1(m.rkind); b2(m.x0); b2(0); b2(m.x1); b2(100); }
    b1(m.lines);
    for (int i = 0; i < m.lines; i++) {
        int p = m.last_pts && i == m.lines - 1 ? m.last_pts : m.pts;
        b1(m.lkind); b1(p);
        for (int k = 0; k < p; k++) { b2(k); b2(i); }
    }
    b1(m.starts);
    for (int i = 0; i < m.starts; i++) { b1(m.letter + i); b2(0); b2(0); b2(m.h); }
    b1(m.dock);
    if (m.dock) { b2(10); b2(20); b2(30); }
    if (m.erase >= 0) { b2(m.erase); for (int i = 0; i < m.erase; i++) { b2(i); b2(-i); } }
    return len;
}
static bool takes(make_t m)
{
    int n = make(m);
    const uint8_t *e;
    int ne;
    return mapdef_unpack(msg, n, &d, &id, m.erase >= 0 ? &e : NULL, m.erase >= 0 ? &ne : NULL);
}
static bool no(make_t m) { int n = make(m); return refused(msg, n, m.erase >= 0); }
#define WITH(...) ({ make_t m_ = OK; __VA_ARGS__; m_; })

static void example(void)
{
    uint8_t ex[128], out[MAPDEF_MAX];
    int n = hex(HEX, ex);
    check("the example is 56 bytes", n == 56);
    memset(&d, 0x5A, sizeof d);
    check("the example unpacks", mapdef_unpack(ex, n, &d, &id, NULL, NULL));
    check("new, \"Desk 1\", learn off, rev 0", id == 255 && !strcmp(d.name, "Desk 1") && !d.learn && d.rev == 0);
    check("a desk and an obstacle", d.n_rect == 2
        && d.rect[0].kind == SHAPE_DESK && d.rect[0].x0 == -300 && d.rect[0].y0 == -700 && d.rect[0].x1 == 300 && d.rect[0].y1 == 700
        && d.rect[1].kind == SHAPE_THING && d.rect[1].x0 == -280 && d.rect[1].y0 == -100 && d.rect[1].x1 == -130 && d.rect[1].y1 == 350);
    check("an edge line of 3 points", d.n_line == 1 && d.line[0].kind == SHAPE_EDGE && d.line[0].n == 3 && d.line[0].first == 0
        && d.pt[0][0] == 300 && d.pt[0][1] == -400 && d.pt[1][0] == 200 && d.pt[1][1] == -550 && d.pt[2][0] == 0 && d.pt[2][1] == -700);
    check("start A, no dock", d.starts == 1 && d.start[0].x == -201 && d.start[0].y == 581 && d.start[0].h == -900 && !d.has_dock);
    check("packs to the same bytes", mapdef_pack(&d, 255, out) == n && !memcmp(out, ex, n));

    int m = n + hex(ERASE, ex + n);
    const uint8_t *e = NULL;
    int ne = 0;
    check("with the erase part: 2 points", mapdef_unpack(ex, m, &d, &id, &e, &ne) && ne == 2 && e == ex + n + 2
        && !e[0] && !e[2] && e[4] == 40 && !e[5] && !e[6]);
    check("erase part but no erase asked: refused", refused(ex, m, false));
    check("erase asked but no erase part: refused", refused(ex, n, true));
    bool all = true;
    for (int i = 0; i < n; i++) all = all && refused(ex, i, false) && refused(ex, i, true);
    for (int i = n + 1; i < m; i++) all = all && refused(ex, i, true);
    check("every shorter length refused", all && refused(ex, -1, false));
    ex[n] = 0;
    check("one byte too many", refused(ex, n + 1, false));
    hex(ERASE, ex + n);
    ex[m] = 0;
    check("one byte too many after the erase part", refused(ex, m + 1, true));
}

static void limits(void)
{
    check("the hand-made one is fine", takes(OK) && d.rev == 0x1234 && id == 3);
    check("version 2", no(WITH(m_.version = 2)));
    check("not a D", ({ make(OK); msg[0] = 'M'; refused(msg, len, false); }));
    check("id 9 and 255 fine, 10 and 254 not", takes(WITH(m_.id = 9)) && takes(WITH(m_.id = 255)) && no(WITH(m_.id = 10)) && no(WITH(m_.id = 254)));
    check("learn 1 fine, 2 not", takes(WITH(m_.learn = 1)) && d.learn == 1 && no(WITH(m_.learn = 2)));
    check("x0 >= x1", no(WITH(m_.x0 = 100)) && no(WITH(m_.x0 = 101)));
    check("y0 >= y1", ({ make(OK); memcpy(msg + 12, "\x64\x00", 2); refused(msg, len, false); }));
    check("a rectangle of kind 0 or 3", no(WITH(m_.rkind = 0)) && no(WITH(m_.rkind = 3)));
    check("a line of kind 1 or 4", no(WITH(m_.lkind = 1)) && no(WITH(m_.lkind = 4)) && takes(WITH(m_.lkind = 2)));
    check("3000 fine, 3001 not", takes(WITH(m_.x0 = -3000, m_.x1 = 3000)) && no(WITH(m_.x1 = 3001)) && no(WITH(m_.x0 = -3001)));
    check("a line point, a start, a dock at 3001", ({
        bool ok = true;
        make(OK); memcpy(msg + 21, "\xb9\x0b", 2); ok = ok && refused(msg, len, false);     // first line point x
        make(OK); memcpy(msg + 31, "\xb9\x0b", 2); ok = ok && refused(msg, len, false);     // start x
        make(WITH(m_.dock = 1)); memcpy(msg + len - 4, "\x47\xf4", 2); ok = ok && refused(msg, len, false);     // dock y -3001
        ok; }));
    check("a start letter twice", ({ make(WITH(m_.starts = 2)); msg[len - 8] = 0; refused(msg, len, false); }));
    check("start letter 6", no(WITH(m_.letter = 6)) && takes(WITH(m_.letter = 5)) && d.starts == 32);
    check("six start points", takes(WITH(m_.starts = 6)) && d.starts == 63 && no(WITH(m_.starts = 7)));
    check("heading 1800 fine, 1801 not", takes(WITH(m_.h = 1800)) && takes(WITH(m_.h = -1800)) && no(WITH(m_.h = 1801)) && no(WITH(m_.h = -1801)));
    check("a dock", takes(WITH(m_.dock = 1)) && d.has_dock && d.dock.x == 10 && d.dock.y == 20 && d.dock.h == 30 && no(WITH(m_.dock = 2)));
    check("a line with 1 or 61 points", no(WITH(m_.pts = 1)) && no(WITH(m_.pts = 61)) && takes(WITH(m_.pts = 60)));
    check("24 lines fine, 25 not", takes(WITH(m_.lines = 24)) && no(WITH(m_.lines = 25)));
    check("40 rectangles fine, 41 not", takes(WITH(m_.rects = 40)) && d.n_rect == 40 && no(WITH(m_.rects = 41)));
    check("600 points fine", takes(WITH(m_.lines = 10, m_.pts = 60)) && d.line[9].first == 540 && d.pt[599][0] == 59 && d.pt[599][1] == 9);
    check("601 points", no(WITH(m_.lines = 11, m_.pts = 59, m_.last_pts = 11)));
    check("empty name", no(WITH(m_.name = "")));
    check("16 characters fine, 17 not", takes(WITH(m_.name = "abcdefghijklmnop")) && no(WITH(m_.name = "abcdefghijklmnopq")));
    check("16 characters of 3 bytes", takes(WITH(m_.name = "€€€€€€€€€€€€€€€€")) && strlen(d.name) == 48);
    check("49 bytes", no(WITH(m_.name = "𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞a")) && takes(WITH(m_.name = "𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞𝄞")));
    check("a \", a \\, a new line, a zero in the name", no(WITH(m_.name = "a\"b")) && no(WITH(m_.name = "a\\b")) && no(WITH(m_.name = "a\nb")) && no(WITH(m_.name = "a\0b", m_.name_n = 3)));
    const char *broken[] = { "\x80", "\xc3", "\xc3" "a", "\xc0\xaf", "\xe0\x80\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xf8\x88\x80\x80\x80", "\xe2\x82" };
    bool all = true;
    for (unsigned i = 0; i < sizeof broken / sizeof *broken; i++) all = all && no(WITH(m_.name = broken[i]));
    check("broken UTF-8", all);
    check("500 erase points fine, 501 not", takes(WITH(m_.erase = 500)) && takes(WITH(m_.erase = 0)) && no(WITH(m_.erase = 501)));
}

static bool same(const mapdef_t *a, const mapdef_t *b) { return !memcmp(a, b, sizeof *a); }

static void largest(void)
{
    static mapdef_t big, got;
    static uint8_t out[MAPDEF_MAX + 1000];
    for (int i = 0; i < 16; i++) memcpy(big.name + 3 * i, "€", 3);
    big.learn = 1; big.rev = 65535; big.n_rect = RECTS; big.n_line = LINES; big.starts = 63; big.has_dock = true;
    for (int i = 0; i < STARTS; i++) big.start[i] = (spot_t){ 3000 - i, -3000 + i, -1800 + i };
    big.dock = (spot_t){ -5, 6, 1800 };
    for (int i = 0; i < RECTS; i++) big.rect[i] = (rect_t){ i & 1 ? SHAPE_DESK : SHAPE_THING, -3000, -3000 + i, 3000 - i, 3000 };
    for (int i = 0; i < LINES; i++) big.line[i] = (line_t){ i & 1 ? SHAPE_THING : SHAPE_EDGE, LINE_PTS / LINES, i * (LINE_PTS / LINES) };
    for (int i = 0; i < LINE_PTS; i++) { big.pt[i][0] = i * 10 - 3000; big.pt[i][1] = 3000 - i; }
    int n = mapdef_pack(&big, 9, out);
    printf("     largest: %d bytes\n", n);
    check("the largest fits MAPDEF_MAX", n <= MAPDEF_MAX);
    check("and comes back equal", mapdef_unpack(out, n, &got, &id, NULL, NULL) && id == 9 && same(&big, &got));
}

// whatever comes in: no sanitizer error, and what's accepted packs back into itself
static void noise(void)
{
    static mapdef_t got, again;
    static uint8_t out[MAPDEF_MAX];
    uint8_t ex[128];
    int n = hex(HEX, ex);
    n += hex(ERASE, ex + n);
    srand(1);
    int taken = 0;
    bool ok = true;
    for (int i = 0; i < 200000; i++) {
        uint8_t raw[300];
        int m;
        if (i & 1) {
            m = rand() % sizeof raw;
            for (int k = 0; k < m; k++) raw[k] = rand();
            if (i & 2 && m > 2) { raw[0] = 'D'; raw[1] = 1; }
        } else {
            m = i & 2 ? n : 56;
            memcpy(raw, ex, m);
            for (int k = 1 + rand() % 4; k > 0; k--) raw[rand() % m] = rand() & 4 ? rand() : rand() % 8;
            if (!(rand() % 8)) m = rand() % (m + 4);
            if (m > n) memset(raw + n, 0, m - n);
        }
        uint8_t *in = malloc(m ? m : 1);
        memcpy(in, raw, m);
        const uint8_t *e = NULL;
        int ne = 0;
        bool er = i & 2;
        if (mapdef_unpack(in, m, &got, &id, er ? &e : NULL, er ? &ne : NULL)) {
            taken++;
            volatile uint8_t seen;
            for (int k = 0; k < ne * 4; k++) seen = e[k];       // all of them are inside the message
            (void)seen;
            int p = mapdef_pack(&got, id, out);
            uint8_t id2;
            ok = ok && p <= MAPDEF_MAX && mapdef_unpack(out, p, &again, &id2, NULL, NULL) && id2 == id && same(&got, &again);
        }
        free(in);
    }
    printf("     %d of 200000 accepted\n", taken);
    check("noise: no errors, what's accepted packs back", ok && taken > 100);
}

static uint8_t *cells;
static int at(int x, int y)            // the cell that mm x, y is in
{
    int i = (x + 10000 * MAP_CELL) / MAP_CELL - 10000 + MAP_N / 2, j = (y + 10000 * MAP_CELL) / MAP_CELL - 10000 + MAP_N / 2;
    return cells[j * MAP_N + i];
}
static void unpack_example(void)
{
    uint8_t ex[128];
    mapdef_unpack(ex, hex(HEX, ex), &d, &id, NULL, NULL);
}

static void draw(void)
{
    cells = malloc(MAP_N * MAP_N);          // exactly: writing past it is caught
    static mapdef_t m;
    memset(cells, 0x5A, MAP_N * MAP_N);
    mapdef_draw(&m, cells);
    int set = 0;
    for (int k = 0; k < MAP_N * MAP_N; k++) set += cells[k] != 0;
    check("nothing drawn: all 0", !set);
    m.n_rect = 1; m.rect[0] = (rect_t){ SHAPE_THING, 0, 0, 40, 40 };
    mapdef_draw(&m, cells);
    set = 0;
    for (int k = 0; k < MAP_N * MAP_N; k++) set += cells[k] != 0;
    check("no desk: only the obstacle's 4 cells", set == 4 && at(10, 10) == D_SURE && at(30, 30) == D_SURE);

    unpack_example();
    mapdef_draw(&d, cells);
    check("desk", at(0, 0) == D_GROUND);
    check("obstacle", at(-200, 100) == D_SURE);
    check("off the desk", at(310, 0) == D_CLIFF && at(0, 710) == D_CLIFF && at(-3200, -3200) == D_CLIFF && at(3199, 3199) == D_CLIFF);
    check("the desk's last cells", at(290, 0) == D_GROUND && at(0, 690) == D_GROUND && at(-290, -690) == D_GROUND);
    check("on the edge line", at(200, -550) == D_CLIFF && at(250, -475) == D_CLIFF && at(100, -625) == D_CLIFF);

    m = (mapdef_t){ .n_rect = 2, .rect = { { SHAPE_DESK, -200, -200, 100, 200 }, { SHAPE_DESK, 0, -200, 300, 200 } } };
    mapdef_draw(&m, cells);
    bool all = true;
    for (int x = -190; x < 300; x += 20) all = all && at(x, 0) == D_GROUND;
    check("overlapping desks: no edge between them", all);

    m = (mapdef_t){ .n_rect = 1, .rect = { { SHAPE_THING, -200, 45, 200, 55 } } };
    mapdef_draw(&m, cells);
    all = true;
    for (int x = -190; x < 200; x += 20) all = all && at(x, 50) == D_SURE && !at(x, 30) && !at(x, 70);
    check("an obstacle 10 mm thin: a whole row", all);
    m.rect[0] = (rect_t){ SHAPE_THING, -200, 35, 200, 45 };
    mapdef_draw(&m, cells);
    check("across two rows: both", at(0, 30) == D_SURE && at(0, 50) == D_SURE);

    m = (mapdef_t){ .n_rect = 2, .rect = { { SHAPE_DESK, -100, -100, 100, 100 }, { SHAPE_THING, 60, 0, 200, 20 } }, .n_line = 1, .line = { { SHAPE_THING, 2, 0 } }, .pt = { { 0, 0 }, { 200, 0 } } };
    mapdef_draw(&m, cells);
    check("an obstacle line on the desk", at(10, 0) == D_SURE);
    check("an edge beats a thing", at(130, 0) == D_CLIFF && at(70, 0) == D_SURE);
    m.line[0].kind = SHAPE_EDGE;
    mapdef_draw(&m, cells);
    check("an edge line beats an obstacle", at(70, 0) == D_CLIFF);

    // she must not slip through a slanted line: from end to end its cells touch with whole sides
    all = true;
    srand(2);
    for (int i = 0; i < 2000 && all; i++) {
        static int next[MAP_N * MAP_N];
        m = (mapdef_t){ .n_rect = i & 1, .rect = { { SHAPE_DESK, -3000, -3000, 3000, 3000 } }, .n_line = 1, .line = { { i & 2 ? SHAPE_EDGE : SHAPE_THING, 3, 0 } } };
        for (int k = 0; k < 3; k++) { m.pt[k][0] = rand() % 1200 - 600; m.pt[k][1] = rand() % 1200 - 600; }
        mapdef_draw(&m, cells);
        uint8_t v = i & 2 ? D_CLIFF : D_SURE;
        int n = 0, a = ((m.pt[0][1] + 3200) / 20) * MAP_N + (m.pt[0][0] + 3200) / 20, b = ((m.pt[2][1] + 3200) / 20) * MAP_N + (m.pt[2][0] + 3200) / 20;
        bool there = false;
        if (cells[a] == v) { next[n++] = a; cells[a] = 1; }
        while (n) {
            int c = next[--n];
            there = there || c == b;
            for (int q = 0; q < 4; q++) { int o = c + (int[]){ 1, -1, MAP_N, -MAP_N }[q]; if (cells[o] == v) { next[n++] = o; cells[o] = 1; } }
        }
        all = there;
    }
    check("slanted lines: no gap at a corner", all);

    m = (mapdef_t){ .n_rect = 2, .rect = { { SHAPE_DESK, -3000, -3000, 3000, 3000 }, { SHAPE_THING, -3000, -3000, 3000, 3000 } },
                    .n_line = 1, .line = { { SHAPE_EDGE, 5, 0 } }, .pt = { { -3000, -3000 }, { 3000, -3000 }, { 3000, 3000 }, { -3000, 3000 }, { -3000, -3000 } } };
    mapdef_draw(&m, cells);
    check("shapes out to 3000 mm", at(2990, 0) == D_SURE && at(3000, 3000) == D_CLIFF && at(-3000, -3000) == D_CLIFF && at(3010, 0) == D_CLIFF);
}

static void fits(void)
{
    unpack_example();
    spot_t a = d.start[0];
    check("start A of the example", mapdef_fits(&d, a));
    check("60 mm further left", mapdef_fits(&d, (spot_t){ a.x, a.y + 60, a.h }));
    check("61 mm further left", !mapdef_fits(&d, (spot_t){ a.x, a.y + 61, a.h }));
    check("on the obstacle", !mapdef_fits(&d, (spot_t){ -200, 100, 0 }));
    // she's 80 to the front, 59 to the back and the sides
    check("front 80, back 59", mapdef_fits(&d, (spot_t){ 220, 0, 0 }) && !mapdef_fits(&d, (spot_t){ 221, 0, 0 })
        && mapdef_fits(&d, (spot_t){ 241, -100, 1800 }) && !mapdef_fits(&d, (spot_t){ 242, -100, 1800 }));
    check("turned 45 deg at a corner", !mapdef_fits(&d, (spot_t){ 220, 620, 450 }));
    static mapdef_t m;
    check("no desk", mapdef_fits(&m, (spot_t){ 3000, 3000, 0 }));
    // her whole shell is sampled, not only its outline
    m = (mapdef_t){ .n_rect = 1, .rect = { { SHAPE_THING, -20, -20, 20, 20 } } };
    check("an obstacle 40 x 40 mm right under her middle", !mapdef_fits(&m, (spot_t){ 0, 0, 0 }) && !mapdef_fits(&m, (spot_t){ 0, 0, 370 }));
    m = (mapdef_t){ .n_rect = 4, .rect = { { SHAPE_DESK, -300, -300, -25, 300 }, { SHAPE_DESK, 25, -300, 300, 300 },
                                           { SHAPE_DESK, -25, -300, 25, -25 }, { SHAPE_DESK, -25, 25, 25, 300 } } };
    check("a 5 cm hole between desks under her", !mapdef_fits(&m, (spot_t){ 0, 0, 0 }) && !mapdef_fits(&m, (spot_t){ 0, 0, 370 }));
    check("beside the hole", mapdef_fits(&m, (spot_t){ 150, 0, 0 }));
    // a sample on a thing's border is in it, as on the phone
    m = (mapdef_t){ .n_rect = 1, .rect = { { SHAPE_THING, 3, -3, 8, 2 } } };
    check("a thing at her front sample", mapdef_fits(&m, (spot_t){ -78, 0, 0 }) && !mapdef_fits(&m, (spot_t){ -77, 0, 0 }) && !mapdef_fits(&m, (spot_t){ -75, 0, 0 }));
    m.rect[0] = (rect_t){ SHAPE_THING, 80, 80, 200, 200 };
    check("turned, a thing just past her front", mapdef_fits(&m, (spot_t){ 0, 0, 450 }));
    m.rect[0] = (rect_t){ SHAPE_THING, 50, 50, 200, 200 };
    check("turned, a thing under her front", !mapdef_fits(&m, (spot_t){ 0, 0, 450 }));
}

int main(void)
{
    example();
    limits();
    largest();
    noise();
    draw();
    fits();
    free(cells);
    printf(bad ? "%d FAIL\n" : "all ok\n", bad);
    return bad != 0;
}
