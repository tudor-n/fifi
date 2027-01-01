// mapview.c on the PC. mapview.sh builds and runs it.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mapview.h"

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

static const theme_t T = {0x181816, 0xE8E6E6, 0x8E8E93, 0x2EC4B6, 0xFFB547, 0x242626, 0x4080FF, 0x181816, 0x2EC4B6, 0xE8E6E6, 0xE8E6E6, 0x8E8E93, 0};    // primary unlike eye

// ---- colours: 0xRRGGBB, and what the picture has (RGB565, so a step of it either way is the same) ----
static uint32_t mix(uint32_t under, uint32_t over, int a)
{
    uint32_t c = 0;
    for (int s = 0; s < 24; s += 8) c |= (((under >> s & 255) * (255 - a) + (over >> s & 255) * a + 127) / 255) << s;
    return c;
}
static bool is(uint16_t p, uint32_t c)
{
    return abs((p >> 11) - (int)(c >> 19)) <= 1 && abs((p >> 5 & 63) - (int)(c >> 10 & 63)) <= 1 && abs((p & 31) - (int)(c >> 3 & 31)) <= 1;
}

// ---- what map_pack() sends: cells x0.. x0+w-1 (up), y0.. (left), version 2 ----
#define CW 40
#define CH 70
static uint8_t cells[10 + CW * CH / 4 + CW * CH / 8 + 1];
static int cx0, cy0;
static void no_cells(int x0, int y0)
{
    int16_t q[4] = {x0, y0, CW, CH};
    memset(cells, 0, sizeof cells);
    cells[0] = 'M'; cells[1] = 2;
    memcpy(cells + 2, q, 8);
    cx0 = x0; cy0 = y0;
}
static void learned(int x, int y, int kind, bool trip)      // x, y in mm
{
    int k = ((int)floorf(y / 20.f) - cy0) * CW + (int)floorf(x / 20.f) - cx0;
    cells[10 + k / 4] = (cells[10 + k / 4] & ~(3 << (k % 4 * 2))) | kind << (k % 4 * 2);
    if (trip) cells[10 + CW * CH / 4 + k / 8] |= 1 << (k % 8);
}

static uint16_t *pic;
static view_t V;
static void draw(view_t v, const mapdef_t *d, const uint8_t *c)     // into a buffer of exactly that size: the sanitizer watches it
{
    free(pic);
    pic = malloc(sizeof *pic * v.w * v.h);
    V = v;
    view_draw(v, d, c, pic);
}
static uint16_t at(int x, int y)                // the pixel at x, y mm
{
    int px, py;
    view_px(V, x, y, &px, &py);
    if (px < 0 || py < 0 || px >= V.w || py >= V.h) { check("a looked-at point is inside the picture", false); return 0; }
    return pic[py * V.w + px];
}
static bool inside(view_t v, float x, float y)
{
    int px, py;
    view_px(v, lroundf(x), lroundf(y), &px, &py);
    return px >= 0 && py >= 0 && px < v.w && py < v.h;
}
static bool shell_inside(view_t v, spot_t s)
{
    float a = s.h * (float)M_PI / 1800;
    bool ok = true;
    for (int f = -SHELL_BACK; f <= SHELL_FRONT; f += SHELL_BACK + SHELL_FRONT)
        for (int l = -SHELL_SIDE; l <= SHELL_SIDE; l += 2 * SHELL_SIDE) ok = ok && inside(v, s.x + f * cosf(a) - l * sinf(a), s.y + f * sinf(a) + l * cosf(a));
    return ok;
}

static void picture(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/desk.ppm", dir);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", V.w, V.h);
    for (int i = 0; i < V.w * V.h; i++) {
        int r = pic[i] >> 11, g = pic[i] >> 5 & 63, b = pic[i] & 31;
        fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(b << 3 | b >> 2, f);
    }
    fclose(f);
}

static mapdef_t d;
static void fit(void)
{
    memset(&d, 0, sizeof d);
    d.n_rect = 1;
    d.rect[0] = (rect_t){SHAPE_DESK, -100, -400, 500, 800};     // 120 cm wide, 60 cm deep, not round 0, 0
    view_t v = view_fit(&d, NULL, (spot_t){200, 200, 0}, 448, 280);
    int l, t, r, b;
    view_px(v, 500, 800, &l, &t);
    view_px(v, -100, -400, &r, &b);
    check("a desk of 120 x 60 is whole, with room for its edge", v.w == 448 && v.h == 280 && l >= 3 && t >= 3 && r <= 444 && b <= 276);
    check("  centred", abs(l - (447 - r)) <= 1 && abs(t - (279 - b)) <= 1);
    check("  not stretched, and as big as it goes", abs((r - l) - 2 * (b - t)) <= 2 && (l <= 10 || t <= 10));
    bool ok = true;
    for (int x = -100; x <= 500; x += 7) for (int y = -400; y <= 800; y += 11) {
        int px, py, mx, my;
        view_px(v, x, y, &px, &py);
        view_mm(v, px, py, &mx, &my);
        ok = ok && abs(mx - x) <= 1 / v.k + 0.5f && abs(my - y) <= 1 / v.k + 0.5f;
    }
    check("mm to px and back: within 1 px", ok);
    int px, py, qx, qy;
    view_px(v, 300, 200, &px, &py);
    view_px(v, 200, 300, &qx, &qy);
    int ox, oy;
    view_px(v, 200, 200, &ox, &oy);
    check("up is x, left is y", px == ox && py < oy && qx < ox && qy == oy);
    spot_t near[] = {{200, 800, 900}, {500, -400, 450}, {-100, 900, 0}, {900, 200, 1800}};
    ok = true;
    for (int i = 0; i < 4; i++) ok = ok && shell_inside(view_fit(&d, NULL, near[i], 448, 280), near[i]);
    check("her at the border or past it: her whole shell stays inside", ok);
    d.has_dock = true;
    d.dock = (spot_t){-90, -390, 0};
    check("  the dock too", shell_inside(view_fit(&d, NULL, (spot_t){200, 200, 0}, 448, 280), d.dock));

    memset(&d, 0, sizeof d);
    v = view_fit(&d, NULL, (spot_t){300, -200, 0}, 448, 280);
    view_px(v, 300, -200, &px, &py);
    check("empty map: 1 m across, her in the middle", fabsf(448 / v.k - 1000) < 1 && abs(px - 224) <= 1 && abs(py - 140) <= 6);
    no_cells(40, -30);                          // x 800.., y -600..
    learned(810, -590, 1, false);
    learned(1550, 750, 3, false);
    v = view_fit(&d, cells, (spot_t){0, 0, 0}, 448, 280);
    check("without a desk: everything learned and her", inside(v, 800, -600) && inside(v, 1559, 759) && shell_inside(v, (spot_t){0, 0, 0}) && 264 / v.k < 1700);
    d.n_line = 1;
    d.line[0] = (line_t){SHAPE_EDGE, 2, 0};
    d.pt[0][0] = -900; d.pt[0][1] = 1200; d.pt[1][0] = -900; d.pt[1][1] = 1000;
    d.starts = 1 << 3;
    d.start[3] = (spot_t){100, -1500, 0};
    v = view_fit(&d, cells, (spot_t){0, 0, 0}, 448, 280);
    check("  the drawn lines and start points too", inside(v, -900, 1200) && inside(v, 100, -1500));
    memset(&d, 0, sizeof d);
    d.n_rect = 1;
    d.rect[0] = (rect_t){SHAPE_DESK, -3000, -3000, 3000, 3000};
    v = view_fit(&d, NULL, (spot_t){0, 0, 0}, 448, 280);
    check("a 6 m map: whole", inside(v, 3000, 3000) && inside(v, -3000, -3000));
    d.rect[0] = (rect_t){SHAPE_DESK, -30000, -30000, 30000, 30000};
    v = view_fit(&d, NULL, (spot_t){0, 0, 0}, 448, 280);
    check("a desk past the grid: fitted to the grid's 6.4 m only", 280 / v.k <= 6400 * 280 / 264.f + 1 && 280 / v.k > 6000);
}

static void drawing(const char *dir)
{
    uint32_t desk = mix(T.bg, T.eye, 23);
    memset(&d, 0, sizeof d);
    d.n_rect = 3;
    d.rect[0] = (rect_t){SHAPE_DESK, 0, -600, 600, 600};
    d.rect[1] = (rect_t){SHAPE_DESK, -200, 200, 0, 600};      // a desk that joins it: an L
    d.rect[2] = (rect_t){SHAPE_THING, 350, -100, 500, 100};
    d.n_line = 2;
    d.line[0] = (line_t){SHAPE_EDGE, 3, 0};
    d.line[1] = (line_t){SHAPE_THING, 2, 3};
    int16_t p[5][2] = {{100, -350}, {300, -350}, {300, -200}, {500, 300}, {150, 450}};
    memcpy(d.pt, p, sizeof p);
    d.has_dock = true;
    d.dock = (spot_t){70, -530, 0};
    no_cells(-10, -35);                         // x -200..600, y -700..700
    for (int y = -20; y < 160; y += 20) for (int x = 100; x < 260; x += 20) learned(x, y, 1, false);
    for (int y = -20; y < 40; y += 20) learned(180, y, 2, false);
    for (int y = -600; y < -300; y += 20) learned(580, y, 3, false);
    learned(110, -110, 1, true);
    learned(110, -210, 2, true);
    learned(-110, -310, 3, true);               // off the desk
    draw(view_fit(&d, cells, (spot_t){200, 300, 0}, 448, 280), &d, cells);
    picture(dir);
    int px, py;
    view_px(V, 0, 0, &px, &py);
    check("the desk: eyes at 9 %, around it the background", is(at(400, 400), desk) && is(at(-100, -400), T.bg));
    view_px(V, 600, -100, &px, &py);
    check("  its edge: caution, 3 px outside it", is(pic[(py - 2) * V.w + px], T.caution) && is(pic[(py + 1) * V.w + px], desk) && is(pic[(py - 5) * V.w + px], T.bg));
    check("  one edge round both desks: none where they join", is(at(0, 400), desk) && is(at(8, 500), desk) && is(at(-8, 300), desk));
    check("an obstacle: muted", is(at(425, 0), T.muted) && is(at(360, 90), T.muted));
    check("a drawn edge line: caution, round its corner", is(at(200, -350), T.caution) && is(at(300, -275), T.caution) && is(at(300, -350), T.caution));
    check("a drawn thing's line: muted", is(at(325, 375), T.muted));
    check("learned desk: once more the eyes at 9 %", is(at(130, 70), mix(desk, T.eye, 23)));
    check("  a thing: muted, the desk's end: caution", is(at(190, 10), T.muted) && is(at(590, -450), T.caution));
    check("  only for this trip: half as strong", is(at(110, -110), mix(desk, T.eye, 12)) && is(at(110, -210), mix(desk, T.muted, 128)) && is(at(-110, -310), mix(T.bg, T.caution, 128)));
    check("the dock: her shell's outline in the buttons' colour", is(at(150, -530), T.primary) && is(at(11, -530), T.primary) && is(at(70, -471), T.primary) && is(at(70, -589), T.primary) && is(at(70, -530), desk));
    d.dock.h = 900;                             // turned to her left
    draw(V, &d, cells);
    check("  turned as the dock is", is(at(70, -450), T.primary) && is(at(70, -589), T.primary) && !is(at(150, -530), T.primary));

    memset(&d, 0, sizeof d);
    draw(view_fit(&d, NULL, (spot_t){0, 0, 0}, 448, 280), &d, NULL);
    bool ok = true;
    for (int i = 0; i < 448 * 280; i++) ok = ok && is(pic[i], T.bg);
    check("nothing at all: only the background", ok);

    // every cell stays visible, also when it's smaller than a pixel
    d.n_rect = 1;
    d.rect[0] = (rect_t){SHAPE_DESK, -3000, -3000, 3000, 3000};
    view_t v = view_fit(&d, NULL, (spot_t){0, 0, 0}, 448, 280);
    ok = v.k * 20 < 1;
    for (int x = 0; x < 100 && ok; x += 20) {
        no_cells(-20, -35);
        for (int y = -700; y < 700; y += 20) learned(x, y, 3, false);
        draw(v, &d, cells);
        int px2, py2;
        view_px(v, x + 10, 0, &px2, &py2);
        ok = is(pic[(py2 - 1) * 448 + px2], T.caution) || is(pic[py2 * 448 + px2], T.caution) || is(pic[(py2 + 1) * 448 + px2], T.caution);
    }
    check("a 6 m map: a line of learned cells one wide doesn't get lost", ok);

    // anything out of the picture, into a buffer of its size
    d.n_rect = 2;
    d.rect[1] = (rect_t){SHAPE_THING, -3000, -3000, 3000, 3000};
    d.n_line = 1;
    d.line[0] = (line_t){SHAPE_EDGE, 2, 0};
    d.pt[0][0] = d.pt[0][1] = -3000; d.pt[1][0] = d.pt[1][1] = 3000;
    d.has_dock = true;
    d.dock = (spot_t){3000, -3000, 450};
    no_cells(120, 90);                          // the far corner of the grid
    learned(3190, 3190, 3, false);
    draw((view_t){400, 400, 0.48f, 448, 280}, &d, cells);
    draw((view_t){3300, 3300, 0.04f, 30, 20}, &d, cells);
    check("shapes and cells far outside the picture: nothing outside the buffer", true);
}

// ---- blocks of cells that aren't what map_pack() sends today ----
static bool only_bg(void)
{
    for (int i = 0; i < V.w * V.h; i++) if (!is(pic[i], T.bg)) return false;
    return true;
}
static void odd_blocks(void)
{
    memset(&d, 0, sizeof d);
    view_t v = {500, 500, 0.4f, 400, 300};
    no_cells(0, 0);
    learned(210, 210, 2, true);
    cells[1] = 1;                               // version 1: what follows the cells isn't trip bits
    draw(v, &d, cells);
    check("cells of version 1: full strength", is(at(210, 210), T.muted));
    int16_t q[][4] = {{0, 0, 0, CH}, {0, 0, CW, 0}, {150, 0, CW, CH}, {0, 150, CW, CH}, {-161, 0, CW, CH}, {0, -161, CW, CH}};
    const char *what[] = {"w = 0: only the background", "h = 0: only the background", "cells past the grid's top: only the background",
                          "  past its left", "  past its bottom", "  past its right"};
    for (int i = 0; i < 6; i++) {
        no_cells(0, 0);
        memset(cells + 10, 0x55, CW * CH / 4);
        memcpy(cells + 2, q[i], 8);
        draw((view_t){3300, 3300, 0.04f, 300, 300}, &d, cells);
        check(what[i], only_bg());
    }
    no_cells(0, 0);
    memset(cells + 10, 0x55, CW * CH / 4);
    cells[0] = 'D';
    draw(v, &d, cells);
    check("not a map's bytes: only the background", only_bg());
}

// ---- lines, against the plain way of drawing them: a dot every px along all of each, every pixel of the dot checked ----
static uint16_t *ref;
static void ref_stroke(view_t v, float ax, float ay, float bx, float by, float wide, uint16_t c)
{
    float u = (v.y0 - ay) * v.k, w = (v.x0 - ax) * v.k, du = (v.y0 - by) * v.k - u, dw = (v.x0 - bx) * v.k - w, r = wide / 2;
    int n = (int)ceilf(fmaxf(fabsf(du), fabsf(dw)));
    for (int i = 0; i <= n; i++) {
        float f = n ? (float)i / n : 0, cu = u + du * f, cw = w + dw * f;
        for (int y = (int)floorf(cw - r); y <= (int)(cw + r); y++)
            for (int x = (int)floorf(cu - r); x <= (int)(cu + r); x++)
                if (x >= 0 && y >= 0 && x < v.w && y < v.h && (x + 0.5f - cu) * (x + 0.5f - cu) + (y + 0.5f - cw) * (y + 0.5f - cw) <= r * r) ref[y * v.w + x] = c;
    }
}
static void add_line(const int16_t (*p)[2], int n)
{
    int first = d.n_line ? d.line[d.n_line - 1].first + d.line[d.n_line - 1].n : 0;
    d.line[d.n_line++] = (line_t){SHAPE_EDGE, n, first};
    memcpy(d.pt[first], p, 4 * n);
}
static double cost(view_t v)            // s to draw d, the best of a few
{
    double best = 1e9;
    for (int i = 0; i < 5; i++) {
        clock_t from = clock();
        draw(v, &d, NULL);
        best = fmin(best, (double)(clock() - from) / CLOCKS_PER_SEC);
    }
    return best;
}
static void lines(void)
{
    // from everywhere to everywhere: most cross a border or a corner, or miss the picture
    view_t v = {300, 400, 0.4f, 320, 240};
    memset(&d, 0, sizeof d);
    unsigned seed = 3;
    for (int l = 0; l < LINES; l++) {
        int16_t p[12][2];
        for (int i = 0; i < 12; i++)
            for (int k = 0; k < 2; k++) {
                seed = seed * 1103515245 + 12345;
                p[i][k] = (int)((seed >> 16) % (l % 2 ? 6001 : 1601)) - (l % 2 ? 3000 : 800);
            }
        if (l == 0) { p[1][0] = p[0][0]; p[3][1] = p[2][1]; p[5][0] = p[4][0]; p[5][1] = p[4][1]; }     // straight up, across, a dot
        add_line((const int16_t (*)[2])p, 12);
    }
    draw(v, &d, NULL);
    ref = malloc(sizeof *ref * v.w * v.h);
    uint16_t bg, c = 0xFDA8;                            // caution as the picture has it
    draw((view_t){9000, 9000, 0.4f, 320, 240}, &d, NULL);
    bg = pic[0];
    for (int i = 0; i < v.w * v.h; i++) ref[i] = bg;
    for (int l = 0; l < d.n_line; l++)
        for (int k = d.line[l].first; k < d.line[l].first + 11; k++) ref_stroke(v, d.pt[k][0], d.pt[k][1], d.pt[k + 1][0], d.pt[k + 1][1], fmaxf(3, 8 * v.k), c);
    draw(v, &d, NULL);
    check("lines in and out of the picture: every pixel as the plain way has it", !memcmp(pic, ref, sizeof *ref * v.w * v.h));
    free(ref);

    // 600 points of lines far from a small desk: long ones beside it, and ones whose box holds it
    memset(&d, 0, sizeof d);
    view_t close = {150, 200, 1, 400, 300};
    double without = cost(close);
    for (int l = 0; l < 10; l++) {
        int16_t p[60][2];
        for (int i = 0; i < 60; i++) {
            if (l < 5) { p[i][0] = 2000 + l * 100; p[i][1] = i % 2 ? 3000 : -3000; }
            else { p[i][0] = i % 2 ? 3000 : -1000 - l * 10; p[i][1] = i % 2 ? -1000 - l * 10 : 3000; }
        }
        add_line((const int16_t (*)[2])p, 60);
    }
    double with = cost(close);
    printf("     %.1f ms without them, %.1f ms with\n", without * 1000, with * 1000);
    check("600 points far off the picture cost next to nothing", with - without < 0.01 && only_bg());
}

static bool plain(const char *in, const char *want)
{
    char *out = malloc(49);
    name_plain(in, out, 49);
    bool ok = !strcmp(out, want);
    if (!ok) printf("     \"%s\" -> \"%s\", not \"%s\"\n", in, out, want);
    free(out);
    return ok;
}
static void names(void)
{
    check("names: accents off", plain("Bucătărie ș", "Bucatarie s") && plain("ĂÂÎȘȚăâîșț ŞşŢţ", "AAISTaaist SsTt") && plain("Éàçñöüÿ Łódź Žofie", "Eacnouy Lodz Zofie"));
    check("  also when the accent is a sign of its own", plain("Buca\u0306ta\u0306rie", "Bucatarie"));
    check("  what her fonts have stays", plain("Desk 2 (top) ~°±·–—’", "Desk 2 (top) ~°±·–—’"));
    check("  anything else is a ?", plain("\U0001F600", "?") && plain("a\u2764\uFE0Fb", "a?b") && plain("ß€Ω×“x”", "?????x?"));
    check("  16 letters of 3 bytes", plain("€€€€€€€€€€€€€€€€", "????????????????") && plain("––––––––––––––––", "––––––––––––––––"));
    check("  a byte from the middle of a letter, on its own: ?", plain("\x80", "?") && plain("\xB0", "?") && plain("a\xB7" "b\xBF", "a?b?"));
    check("  nothing but accents: ?, and an empty name stays empty", plain("\u0306\u0301", "?") && plain("\uFE0F", "?") && plain("", ""));
    char *s = malloc(6);
    name_plain("ab––", s, 6);
    check("  cut to the room there is, never inside a letter", !strcmp(s, "ab–"));
    name_plain("abcdefgh", s, 6);
    bool ok = !strcmp(s, "abcde");
    name_plain("\xE2\x80", s, 6);
    check("  a broken letter doesn't read past the end", ok && !strcmp(s, "?"));
    free(s);
}

static int16_t xy[300][2], was[300][2];
static float off(int n)          // how far the furthest of was[] is from the line xy[0..n-1]
{
    float worst = 0;
    for (int i = 0; i < 255; i++) {
        float best = 1e9f;
        for (int k = 0; k + 1 < n; k++) {
            float ax = xy[k][0], ay = xy[k][1], dx = xy[k + 1][0] - ax, dy = xy[k + 1][1] - ay, L = dx * dx + dy * dy;
            float u = L ? fmaxf(0, fminf(1, ((was[i][0] - ax) * dx + (was[i][1] - ay) * dy) / L)) : 0;
            best = fminf(best, hypotf(was[i][0] - ax - u * dx, was[i][1] - ay - u * dy));
        }
        worst = fmaxf(worst, best);
    }
    return worst;
}
static void thinning(void)
{
    for (int i = 0; i < 200; i++) { xy[i][0] = i * 10; xy[i][1] = i * 5; }
    int n = line_thin(xy, 200, 52);
    check("a straight line of 200 points: 2", n == 2 && !xy[0][0] && !xy[0][1] && xy[1][0] == 1990 && xy[1][1] == 995);
    for (int i = 0; i < 255; i++) { was[i][0] = lroundf(300 * cosf(i * (float)M_PI / 127)); was[i][1] = lroundf(300 * sinf(i * (float)M_PI / 127)); }
    memcpy(xy, was, sizeof xy);
    n = line_thin(xy, 255, 51);
    check("a circle of 255 fits into 51, within 3 mm", n > 10 && n <= 51 && off(n) <= 3.01f);
    for (int i = 0; i < 255; i++) { was[i][0] = lroundf(2500 * cosf(i * (float)M_PI / 127)); was[i][1] = lroundf(2500 * sinf(i * (float)M_PI / 127)); }
    memcpy(xy, was, sizeof xy);
    n = line_thin(xy, 255, 51);
    check("  a big one: coarser, still within 25 mm", n > 10 && n <= 51 && off(n) > 3 && off(n) <= 25);
    for (int i = 0; i < 255; i++) { xy[i][0] = i * 4; xy[i][1] = i % 2 * 200; }
    memcpy(was, xy, sizeof xy);
    check("a scribble that can't: 0, and left as it was", line_thin(xy, 255, 51) == 0 && !memcmp(xy, was, sizeof xy));
    int16_t two[2][2] = {{1, 2}, {1, 2}};
    check("one or two points stay", line_thin(two, 1, 51) == 1 && line_thin(two, 2, 51) == 2 && line_thin(two, 0, 51) == 0 && two[1][1] == 2);
    int16_t loop[3][2] = {{0, 0}, {100, 0}, {0, 0}};
    check("there and back to the same spot keeps the far end", line_thin(loop, 3, 51) == 3);
}

// ---- own themes: what tells where she may drive is always seen ----
static int light(uint16_t p) { return (54 * ((p >> 11) * 255 / 31) + 183 * ((p >> 5 & 63) * 255 / 63) + 19 * ((p & 31) * 255 / 31)) / 256; }
static int gap(uint16_t a, uint16_t b) { return abs(light(a) - light(b)); }
static void own_themes(void)
{
    mapdef_t d = {.n_rect = 2, .rect = {{SHAPE_DESK, 0, 0, 1000, 1000}, {SHAPE_THING, 400, 400, 600, 600}}};
    no_cells(0, 0);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { learned(100 + 20 * i, 100 + 20 * j, 3, false); learned(100 + 20 * i, 300 + 20 * j, 3, true); learned(300 + 20 * i, 100 + 20 * j, 2, true); learned(700 + 20 * i, 100 + 20 * j, 1, false); learned(500 + 20 * i, 1100 + 20 * j, 1, false); }
    view_t v = view_fit(&d, cells, (spot_t){500, 1140, 0}, 180, 180);
    int least = 255, half = 255, tint = 255, mark = 255;
    for (int n = 0; n < 3000; n++) {
        six_t s;
        for (int k = 0; k < 18; k++) s.c[k / 3][k % 3] = n < 8 ? n * 36 : rand();       // also all six the same
        if (n % 3 == 1) memcpy(s.c[1], s.c[0], 3);      // eyes, warnings = background
        if (n % 3 == 2) memcpy(s.c[5], s.c[0], 3);
        TH = theme_make(&s); theme_panel(&TH);
        draw(v, &d, cells);
        uint16_t desk = at(800, 800), out = at(-40, 500), edge = at(-12, 500), q[] = {at(500, 500), at(140, 140), edge};
        int s8 = 0; for (int k = -3; k <= 3; k++) { int g = gap(at(140 + 8 * k, 140), desk); if (g > s8) s8 = g; }      // striped, maybe
        for (int k = 0; k < 3; k++) { int g = k == 1 ? s8 : gap(q[k], desk); if (g < least) least = g; }
        if (gap(edge, out) < least) least = gap(edge, out);
        int a = gap(desk, out), b = gap(at(740, 140), desk), c = gap(at(540, 1140), out), d_ = gap(at(500, 500), at(740, 140));
        tint = a < tint ? a : tint; tint = b < tint ? b : tint; tint = c < tint ? c : tint; if (d_ < mark) mark = d_;
        for (int k = 0; k < 2; k++) { int g = gap(k ? at(140, 340) : at(340, 140), desk); if (g < half) half = g; }
    }
    printf("     (least apart: %d, only for this trip: %d)\n", least, half);
    check("3000 own themes: edges and obstacles, drawn or learned, as far apart from the desk as words", least >= 65);
    printf("     (the desk, drawn or learned: %d, an obstacle beside what she learned: %d)\n", tint, mark);
    check("  the desk itself, drawn, learned, or both: to be seen", tint >= 8);
    check("  an obstacle on a desk that is both: as far as words", mark >= 65);
    check("  those only for this trip half as far", half >= 30);
    // edges hard to tell from things are striped: not so that a lone one is gone
    do { six_t s; for (int k = 0; k < 18; k++) s.c[k / 3][k % 3] = rand(); TH = theme_make(&s); theme_panel(&TH); } while (!view_alike(view_seen(TH.muted), view_seen(TH.caution)));
    bool all = true, some = false;
    for (int wide = 1000; wide <= 6000; wide += 500) for (int i = 0; i < 12; i++) {
        d = (mapdef_t){.n_rect = 1, .rect = {{SHAPE_DESK, 0, 0, wide, wide}}};
        no_cells(0, 0); v = view_fit(&d, cells, (spot_t){500, 500, 0}, 448, 280); draw(v, &d, cells);
        size_t size = sizeof *pic * v.w * v.h; uint16_t *bare = malloc(size); memcpy(bare, pic, size);
        learned(200 + 20 * i, 200 + 20 * (i * 5 % 12), 3, false); draw(v, &d, cells);
        int px = 0, full = 20 * v.k * 20 * v.k; for (int k = 0; k < v.w * v.h; k++) px += pic[k] != bare[k];
        all &= px > 0; some |= px && px < full * 3 / 4; free(bare);
    }
    check("a lone edge she learned: to be seen at every size, striped where there's room", all && some);
    TH = T;
}
int main(int argc, char **argv)
{
    TH = T;
    fit();
    drawing(argc > 1 ? argv[1] : ".");
    odd_blocks();
    lines();
    names();
    thinning();
    own_themes();
    free(pic);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
