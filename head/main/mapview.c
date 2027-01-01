#include "mapview.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GRID_MM (MAP_N / 2 * MAP_CELL)
#define MARGIN 8            // px round what has to be seen: the desk's edge is drawn outside it
#define EDGE_PX 3
#define DESK_A 23           // of 255: 9 %, as on the phone
#define DESK_LIGHT 14       // and at least so much lighter or darker than the background, of 255 (the built-in themes have 18 and more)
#define HALF_A 128

// ---- what map_pack() sends (map.h) ----
typedef struct { int x0, y0, w, h; const uint8_t *two, *trip; } cells_t;       // x0, y0 in cells from the middle
static bool read_cells(const uint8_t *in, cells_t *c)
{
    int16_t q[4];
    if (!in || in[0] != 'M' || (in[1] != 1 && in[1] != 2)) return false;
    memcpy(q, in + 2, 8);
    *c = (cells_t){q[0], q[1], q[2], q[3], in + 10, NULL};
    if (c->w < 1 || c->h < 1 || c->x0 < -MAP_N / 2 || c->y0 < -MAP_N / 2 || c->x0 + c->w > MAP_N / 2 || c->y0 + c->h > MAP_N / 2) return false;
    if (in[1] == 2) c->trip = c->two + (c->w * c->h + 3) / 4;
    return true;
}
static int kind_at(const cells_t *c, int i, int j, bool *trip)  // 0 unknown 1 desk 2 thing 3 edge
{
    int k = (j - c->y0) * c->w + i - c->x0;
    *trip = c->trip && c->trip[k / 8] >> (k % 8) & 1;
    return c->two[k / 4] >> (k % 4 * 2) & 3;
}

// ---- which part of the map ----
typedef struct { float x0, y0, x1, y1; } bounds_t;
static void grow(bounds_t *b, float x, float y)
{
    b->x0 = fminf(b->x0, x); b->y0 = fminf(b->y0, y);
    b->x1 = fmaxf(b->x1, x); b->y1 = fmaxf(b->y1, y);
}
static void shell(spot_t s, float at[4][2])                     // the corners of her shell when she stands there
{
    float a = s.h * (float)M_PI / 1800, c = cosf(a), n = sinf(a);
    for (int i = 0; i < 4; i++) {
        float f = i == 0 || i == 3 ? SHELL_FRONT : -SHELL_BACK, l = i < 2 ? SHELL_SIDE : -SHELL_SIDE;
        at[i][0] = s.x + f * c - l * n;
        at[i][1] = s.y + f * n + l * c;
    }
}
static void grow_shell(bounds_t *b, spot_t s)
{
    float at[4][2];
    shell(s, at);
    for (int i = 0; i < 4; i++) grow(b, at[i][0], at[i][1]);
}
static void clip(float *lo, float *hi) { *lo = fmaxf(*lo, -GRID_MM); *hi = fminf(*hi, GRID_MM); }
view_t view_fit(const mapdef_t *d, const uint8_t *cells, spot_t her, int w, int h)
{
    bounds_t b = {her.x, her.y, her.x, her.y};
    grow_shell(&b, her);
    if (d->has_dock) grow_shell(&b, d->dock);
    bool desk = false;
    for (int i = 0; i < d->n_rect; i++) {
        const rect_t *r = &d->rect[i];
        if (r->kind != SHAPE_DESK) continue;
        desk = true;
        grow(&b, r->x0, r->y0); grow(&b, r->x1, r->y1);
    }
    if (!desk) {                                                // everything she knows of
        for (int i = 0; i < d->n_rect; i++) { grow(&b, d->rect[i].x0, d->rect[i].y0); grow(&b, d->rect[i].x1, d->rect[i].y1); }
        for (int i = 0; i < d->n_line; i++)
            for (int k = d->line[i].first; k < d->line[i].first + d->line[i].n; k++) grow(&b, d->pt[k][0], d->pt[k][1]);
        for (int i = 0; i < STARTS; i++) if (d->starts >> i & 1) grow(&b, d->start[i].x, d->start[i].y);
        cells_t c;
        bool trip;
        if (read_cells(cells, &c))
            for (int j = c.y0; j < c.y0 + c.h; j++)
                for (int i = c.x0; i < c.x0 + c.w; i++)
                    if (kind_at(&c, i, j, &trip)) { grow(&b, i * MAP_CELL, j * MAP_CELL); grow(&b, (i + 1) * MAP_CELL, (j + 1) * MAP_CELL); }
    }
    clip(&b.x0, &b.x1);                                         // the grid is 6.4 m: nothing of hers is further out
    clip(&b.y0, &b.y1);
    float k = w / 1000.f;                                       // at least 1 m across the picture
    if (b.y1 > b.y0) k = fminf(k, (w - 2 * MARGIN) / (b.y1 - b.y0));
    if (b.x1 > b.x0) k = fminf(k, (h - 2 * MARGIN) / (b.x1 - b.x0));
    return (view_t){(b.x0 + b.x1) / 2 + h / (2 * k), (b.y0 + b.y1) / 2 + w / (2 * k), k, w, h};
}
void view_px(view_t v, int x, int y, int *px, int *py)
{
    *px = (int)floorf((v.y0 - y) * v.k);
    *py = (int)floorf((v.x0 - x) * v.k);
}
void view_mm(view_t v, int px, int py, int *x, int *y)
{
    *x = lroundf(v.x0 - (py + 0.5f) / v.k);
    *y = lroundf(v.y0 - (px + 0.5f) / v.k);
}

// ---- drawing ----
static uint16_t rgb(uint32_t c) { return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F); }
static uint32_t mix(uint32_t under, uint32_t over, int a)       // 0xRRGGBB, a of 255 of over
{
    uint32_t c = 0;
    for (int s = 0; s < 24; s += 8) c |= (((under >> s & 255) * (255 - a) + (over >> s & 255) * a + 127) / 255) << s;
    return c;
}
static uint32_t rgb888(uint16_t p)
{
    int r = p >> 11, g = p >> 5 & 63, b = p & 31;
    return (uint32_t)(r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
static void rect(view_t v, const rect_t *r, int more, uint16_t c, uint16_t *px)     // more: px round it
{
    int l = lroundf((v.y0 - r->y1) * v.k), t = lroundf((v.x0 - r->x1) * v.k);
    int rt = lroundf((v.y0 - r->y0) * v.k), b = lroundf((v.x0 - r->x0) * v.k);
    if (rt <= l) rt = l + 1;                                    // a thin one doesn't vanish
    if (b <= t) b = t + 1;
    l -= more; t -= more; rt += more; b += more;
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (rt > v.w) rt = v.w;
    if (b > v.h) b = v.h;
    for (int y = t; y < b; y++)
        for (int x = l; x < rt; x++) px[y * v.w + x] = c;
}
// the part f0..f1 of u .. u + du that's within lo..hi. false = none of it
static bool within(float u, float du, float lo, float hi, float *f0, float *f1)
{
    if (!du) return u >= lo && u <= hi;
    float a = (lo - u) / du, b = (hi - u) / du;
    *f0 = fmaxf(*f0, fminf(a, b));
    *f1 = fminf(*f1, fmaxf(a, b));
    return *f0 <= *f1;
}
// from a to b (mm), `wide` px, round ends: a dot every px along it. Only the dots that can reach the picture are gone
// through: this runs in her drawing task, and most of a line can be far outside a small desk
static void stroke(view_t v, float ax, float ay, float bx, float by, float wide, uint16_t c, uint16_t *px)
{
    float u = (v.y0 - ay) * v.k, w = (v.x0 - ax) * v.k, du = (v.y0 - by) * v.k - u, dw = (v.x0 - bx) * v.k - w, r = wide / 2;
    float f0 = 0, f1 = 1;
    if (!within(u, du, -r - 1, v.w + r + 1, &f0, &f1) || !within(w, dw, -r - 1, v.h + r + 1, &f0, &f1)) return;
    int n = (int)ceilf(fmaxf(fabsf(du), fabsf(dw)));
    for (int i = (int)floorf(f0 * n), last = (int)ceilf(f1 * n); i <= last; i++) {
        float f = n ? (float)i / n : 0, cu = u + du * f, cw = w + dw * f;
        int l = (int)floorf(cu - r), t = (int)floorf(cw - r), rt = (int)(cu + r), b = (int)(cw + r);
        if (l < 0) l = 0;
        if (t < 0) t = 0;
        if (rt >= v.w) rt = v.w - 1;
        if (b >= v.h) b = v.h - 1;
        for (int y = t; y <= b; y++)
            for (int x = l; x <= rt; x++)
                if ((x + 0.5f - cu) * (x + 0.5f - cu) + (y + 0.5f - cw) * (y + 0.5f - cw) <= r * r) px[y * v.w + x] = c;
    }
}
static int desk_a(void)
{
    int far = abs(theme_light(TH.on_bg) - theme_light(TH.bg));
    return far * DESK_A >= 255 * DESK_LIGHT ? DESK_A : 255 * DESK_LIGHT / (far > 65 ? far : 65);
}
static uint32_t desk(void) { return mix(TH.bg, TH.on_bg, desk_a()); }
uint32_t view_seen(uint32_t c) { return theme_word(theme_word(c, TH.bg), mix(desk(), TH.on_bg, desk_a())); }      // on a desk she drove over too
bool view_alike(uint32_t a, uint32_t b)
{
    for (int s = 0; s <= 16; s += 8) if (abs((int)(a >> s & 255) - (int)(b >> s & 255)) >= 64) return false;
    return true;
}
// Per pixel, so nothing is blended twice. A pixel wider than a cell takes the strongest of the cells under it: none gets lost
static void learned(view_t v, const cells_t *c, uint16_t *px)
{
    const uint32_t col[4] = {0, TH.on_bg, view_seen(TH.muted), view_seen(TH.caution)};
    const int tint = desk_a();
    const bool striped = view_alike(col[2], col[3]) && MAP_CELL * v.k >= 4;        // edges: things are solid. A smaller cell could fall into a gap
    float step = 1 / v.k, half = fmaxf(0, step - MAP_CELL) / 2;
    for (int y = 0; y < v.h; y++) {
        float x = v.x0 - (y + 0.5f) * step;
        int i0 = (int)floorf((x - half) / MAP_CELL), i1 = (int)floorf((x + half) / MAP_CELL);
        if (i0 < c->x0) i0 = c->x0;
        if (i1 >= c->x0 + c->w) i1 = c->x0 + c->w - 1;
        if (i0 > i1) continue;
        for (int p = 0; p < v.w; p++) {
            float l = v.y0 - (p + 0.5f) * step;
            int j0 = (int)floorf((l - half) / MAP_CELL), j1 = (int)floorf((l + half) / MAP_CELL), best = 0;
            if (j0 < c->y0) j0 = c->y0;
            if (j1 >= c->y0 + c->h) j1 = c->y0 + c->h - 1;
            for (int j = j0; j <= j1; j++)
                for (int i = i0; i <= i1; i++) {
                    bool trip;
                    int k = kind_at(c, i, j, &trip), rank = k ? k * 2 + !trip : 0;
                    if (rank > best) best = rank;
                }
            if (!best) continue;
            int k = best / 2, a = best & 1 ? k == 1 ? tint : 255 : k == 1 ? (tint + 1) / 2 : HALF_A;        // what's only for this trip is half as strong
            if (striped && k == 3 && (p + y) % 6 >= 3) continue;
            uint16_t *at = &px[y * v.w + p];
            *at = rgb(a == 255 ? col[k] : mix(rgb888(*at), col[k], a));
        }
    }
}
void view_draw(view_t v, const mapdef_t *d, const uint8_t *cells, uint16_t *px)
{
    const uint16_t edge = rgb(view_seen(TH.caution)), thing = rgb(view_seen(TH.muted));
    for (int i = 0; i < v.w * v.h; i++) px[i] = rgb(TH.bg);
    // the edge goes round all desks together: every desk a bit bigger in its colour, then every desk itself over that
    for (int i = 0; i < d->n_rect; i++) if (d->rect[i].kind == SHAPE_DESK) rect(v, &d->rect[i], EDGE_PX, edge, px);
    for (int i = 0; i < d->n_rect; i++) if (d->rect[i].kind == SHAPE_DESK) rect(v, &d->rect[i], 0, rgb(desk()), px);
    for (int i = 0; i < d->n_rect; i++) if (d->rect[i].kind == SHAPE_THING) rect(v, &d->rect[i], 0, thing, px);
    for (int i = 0; i < d->n_line; i++) {
        const line_t *l = &d->line[i];
        bool solid = l->kind == SHAPE_THING;
        float wide = fmaxf(3, (solid ? 20 : 8) * v.k);          // the phone's widths
        for (int k = l->first; k < l->first + l->n - 1; k++)
            stroke(v, d->pt[k][0], d->pt[k][1], d->pt[k + 1][0], d->pt[k + 1][1], wide, solid ? thing : edge, px);
    }
    cells_t c;
    if (read_cells(cells, &c)) learned(v, &c, px);
    if (d->has_dock) {                                          // where she stands in it
        float at[4][2];
        shell(d->dock, at);
        for (int i = 0; i < 4; i++) stroke(v, at[i][0], at[i][1], at[(i + 1) % 4][0], at[(i + 1) % 4][1], 3, rgb(view_seen(TH.primary)), px);
    }
}

// ---- names ----
// U+00C0..U+00FF and U+0100..U+017F without their accents, ? = not a letter with an accent
static const char LATIN1[] = "AAAAAA?CEEEEIIIIDNOOOOO?OUUUUY??aaaaaa?ceeeeiiiidnooooo?ouuuuy?y";
static const char LATIN_A[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIi??JjKk?LlLlLlLlLlNnNnNn???OoOoOo??RrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZz?";
_Static_assert(sizeof LATIN1 == 65 && sizeof LATIN_A == 129, "one letter for each");
void name_plain(const char *utf8, char *out, int max)
{
    const uint8_t *s = (const uint8_t *)utf8;
    int n = 0;
    if (max <= 0) return;
    while (*s) {
        const uint8_t *from = s;
        uint32_t u = *s++;
        if (u >= 0xC0) u &= u >= 0xF0 ? 0x07 : u >= 0xE0 ? 0x0F : 0x1F;
        else if (u >= 0x80) u = '?';                            // from the middle of a letter, on its own
        while (*from >= 0xC0 && (*s & 0xC0) == 0x80) u = u << 6 | (*s++ & 0x3F);
        if ((u >= 0x300 && u < 0x370) || (u >= 0xFE00 && u < 0xFE10)) continue;    // an accent or a style on its own
        char one = '?';
        const char *add = &one;
        int len = 1;
        if ((u >= 0x20 && u < 0x7F)) one = u;
        else if (u == 0xB0 || u == 0xB1 || u == 0xB7 || u == 0x2013 || u == 0x2014 || u == 0x2019) { add = (const char *)from; len = s - from; }
        else if (u >= 0xC0 && u < 0x100) one = LATIN1[u - 0xC0];
        else if (u >= 0x100 && u < 0x180) one = LATIN_A[u - 0x100];
        else if (u >= 0x218 && u <= 0x21B) one = "SsTt"[u - 0x218];                 // ș ț with the comma below
        if (n + len >= max) break;
        memcpy(out + n, add, len);
        n += len;
    }
    if (!n && *utf8 && max > 1) out[n++] = '?';                // nothing but accents: still a name
    out[n] = 0;
}

// ---- lines ----
#define THIN_MAX 1024
static float apart(const int16_t *q, const int16_t *a, const int16_t *b)       // q from the piece a-b
{
    float dx = b[0] - a[0], dy = b[1] - a[1], L = hypotf(dx, dy);
    if (L < 1) return hypotf(q[0] - a[0], q[1] - a[1]);
    float u = fmaxf(0, fminf(1, ((q[0] - a[0]) * dx + (q[1] - a[1]) * dy) / L / L));
    return hypotf(q[0] - a[0] - u * dx, q[1] - a[1] - u * dy);
}
// Douglas-Peucker as thin() on the phone, without recursion: the furthest point between two kept ones is kept too, until none is further than tol
static int mark(int16_t (*xy)[2], int n, float tol, uint8_t *keep)
{
    int count = 2;
    memset(keep, 0, THIN_MAX / 8);
    keep[0] |= 1;
    keep[(n - 1) / 8] |= 1 << ((n - 1) % 8);
    for (int a = 0, b; a < n - 1;) {
        for (b = a + 1; !(keep[b / 8] >> (b % 8) & 1); b++) {}
        float worst = tol;
        int far = 0;
        for (int i = a + 1; i < b; i++) {
            float d = apart(xy[i], xy[a], xy[b]);
            if (d > worst) { worst = d; far = i; }
        }
        if (far) { keep[far / 8] |= 1 << (far % 8); count++; }
        else a = b;
    }
    return count;
}
int line_thin(int16_t (*xy)[2], int n, int max)
{
    uint8_t keep[THIN_MAX / 8];
    if (n < 3) return n <= max ? n : 0;
    if (n > THIN_MAX) return 0;
    float tol = 3;
    while (mark(xy, n, tol, keep) > max) {
        tol *= 1.3f;
        if (tol > 25) return 0;
    }
    int out = 0;
    for (int i = 0; i < n; i++)
        if (keep[i / 8] >> (i % 8) & 1) { memmove(xy[out], xy[i], sizeof xy[0]); out++; }
    return out;
}
