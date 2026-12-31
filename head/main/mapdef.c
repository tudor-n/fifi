#include "mapdef.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"

#define SHAPE_MAX 3000      // mm: shapes stay within this; learned cells (the erase points) reach the grid's edge
#define GRID_MAX (MAP_N / 2 * MAP_CELL)
#define TOUCH 0.5f          // mm: what a float may be off

// ---- packing ----
static uint8_t *w16(uint8_t *p, int v) { *p++ = v & 255; *p++ = v >> 8 & 255; return p; }
static uint8_t *wspot(uint8_t *p, spot_t s) { return w16(w16(w16(p, s.x), s.y), s.h); }

int mapdef_pack(const mapdef_t *d, uint8_t id, uint8_t *out)
{
    uint8_t *p = out;
    int n = strlen(d->name);
    *p++ = 'D'; *p++ = 1; *p++ = id; *p++ = d->learn;
    p = w16(p, d->rev);
    *p++ = n;
    memcpy(p, d->name, n); p += n;
    *p++ = d->n_rect;
    for (int i = 0; i < d->n_rect; i++) {
        const rect_t *r = &d->rect[i];
        *p++ = r->kind;
        p = w16(w16(w16(w16(p, r->x0), r->y0), r->x1), r->y1);
    }
    *p++ = d->n_line;
    for (int i = 0; i < d->n_line; i++) {
        const line_t *l = &d->line[i];
        *p++ = l->kind; *p++ = l->n;
        for (int k = l->first; k < l->first + l->n; k++) p = w16(w16(p, d->pt[k][0]), d->pt[k][1]);
    }
    uint8_t *count = p++;
    *count = 0;
    for (int i = 0; i < STARTS; i++)
        if (d->starts >> i & 1) {
            ++*count;
            *p++ = i;
            p = wspot(p, d->start[i]);
        }
    *p++ = d->has_dock;
    if (d->has_dock) p = wspot(p, d->dock);
    return p - out;
}

// ---- unpacking: every read is checked, one bad value and the whole message is refused ----
typedef struct { const uint8_t *p, *end; bool bad; } in_t;
static const uint8_t *take(in_t *in, int n)     // NULL = not that much left
{
    if (in->bad || in->end - in->p < n) { in->bad = true; return NULL; }
    in->p += n;
    return in->p - n;
}
static int num(in_t *in, int lo, int hi)        // a byte, lo..hi
{
    const uint8_t *p = take(in, 1);
    if (!p || *p < lo || *p > hi) { in->bad = true; return lo; }
    return *p;
}
static int num16(in_t *in, int max)             // an int16, -max..max
{
    const uint8_t *p = take(in, 2);
    int v = p ? (int16_t)(p[0] | p[1] << 8) : 0;
    if (v < -max || v > max) in->bad = true;
    return v;
}
static spot_t spot(in_t *in)
{
    spot_t s;
    s.x = num16(in, SHAPE_MAX);
    s.y = num16(in, SHAPE_MAX);
    s.h = num16(in, 1800);
    return s;
}
// 1-16 characters of well formed UTF-8, none below 0x20, no " or backslash
static bool name_ok(const uint8_t *s, int n)
{
    int chars = 0;
    for (int i = 0; i < n; chars++) {
        uint8_t c = s[i++];
        if (c < 0x20 || c == '"' || c == '\\') return false;
        if (c < 0x80) continue;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
        uint32_t u = c & (0x3F >> more), least = more == 3 ? 0x10000 : more == 2 ? 0x800 : 0x80;
        if (c < 0xC0 || c > 0xF4 || n - i < more) return false;
        for (; more; more--, i++) {
            if ((s[i] & 0xC0) != 0x80) return false;
            u = u << 6 | (s[i] & 0x3F);
        }
        if (u < least || u > 0x10FFFF || (u >= 0xD800 && u <= 0xDFFF)) return false;
    }
    return chars >= 1 && chars <= 16;
}
static void read_def(in_t *in, mapdef_t *d, uint8_t *id)    // d is all zeros
{
    num(in, 'D', 'D');
    num(in, 1, 1);
    *id = num(in, 0, 255);
    if (*id >= MAPS && *id != 255) in->bad = true;
    d->learn = num(in, 0, 1);
    const uint8_t *rev = take(in, 2);
    if (rev) d->rev = rev[0] | rev[1] << 8;
    int n = num(in, 1, sizeof d->name - 1);
    const uint8_t *name = take(in, n);
    if (!name || !name_ok(name, n)) { in->bad = true; return; }
    memcpy(d->name, name, n);

    d->n_rect = num(in, 0, RECTS);
    for (int i = 0; i < d->n_rect; i++) {
        rect_t *r = &d->rect[i];
        r->kind = num(in, SHAPE_DESK, SHAPE_THING);
        r->x0 = num16(in, SHAPE_MAX); r->y0 = num16(in, SHAPE_MAX);
        r->x1 = num16(in, SHAPE_MAX); r->y1 = num16(in, SHAPE_MAX);
        if (r->x0 >= r->x1 || r->y0 >= r->y1) in->bad = true;
    }
    d->n_line = num(in, 0, LINES);
    for (int i = 0, used = 0; i < d->n_line && !in->bad; i++) {
        line_t *l = &d->line[i];
        l->kind = num(in, SHAPE_THING, SHAPE_EDGE);
        l->n = num(in, 2, 60);
        l->first = used;
        if (used + l->n > LINE_PTS) { in->bad = true; return; }
        for (int k = 0; k < l->n; k++, used++) {
            d->pt[used][0] = num16(in, SHAPE_MAX);
            d->pt[used][1] = num16(in, SHAPE_MAX);
        }
    }
    for (int i = num(in, 0, STARTS); i > 0; i--) {
        int letter = num(in, 0, STARTS - 1);
        if (d->starts >> letter & 1) in->bad = true;
        d->starts |= 1 << letter;
        d->start[letter] = spot(in);
    }
    d->has_dock = num(in, 0, 1);
    if (d->has_dock) d->dock = spot(in);
}

bool mapdef_unpack(const uint8_t *in, int len, mapdef_t *d, uint8_t *id, const uint8_t **erase, int *n_erase)
{
    if (len <= 0) return false;
    mapdef_t *t = heap_caps_calloc(1, sizeof *t, MALLOC_CAP_SPIRAM);
    if (!t) return false;
    in_t r = { in, in + len, false };
    uint8_t tid = 0;
    const uint8_t *points = NULL;
    int n = 0;
    read_def(&r, t, &tid);
    if (erase) {
        const uint8_t *c = take(&r, 2);
        n = c ? c[0] | c[1] << 8 : 0;
        if (n > ERASE_MAX) r.bad = true;
        points = r.p;
        for (int i = 0; i < 2 * n && !r.bad; i++) num16(&r, GRID_MAX);
    }
    bool ok = !r.bad && r.p == r.end;
    if (ok) {
        *d = *t;
        *id = tid;
        if (erase) { *erase = points; *n_erase = n; }
    }
    free(t);
    return ok;
}

// ---- her shell against the shapes ----
static bool on_desk(const mapdef_t *d, float x, float y)
{
    for (int i = 0; i < d->n_rect; i++) {
        const rect_t *r = &d->rect[i];
        if (r->kind == SHAPE_DESK && x >= r->x0 - TOUCH && x <= r->x1 + TOUCH && y >= r->y0 - TOUCH && y <= r->y1 + TOUCH) return true;
    }
    return false;
}
// do her shell (turned: c, s) and r share any ground? Two rectangles are apart if they're apart along a side of either
static bool hits(const rect_t *r, spot_t at, float c, float s)
{
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        float u = i & 1 ? SHELL_FRONT : -SHELL_BACK, v = i & 2 ? SHELL_SIDE : -SHELL_SIDE;     // her corner on the map
        float x = at.x + u * c - v * s, y = at.y + u * s + v * c;
        x0 = fminf(x0, x); x1 = fmaxf(x1, x); y0 = fminf(y0, y); y1 = fmaxf(y1, y);
        float dx = (i & 1 ? r->x1 : r->x0) - at.x, dy = (i & 2 ? r->y1 : r->y0) - at.y;       // the thing's corner, seen from her
        u = dx * c + dy * s; v = dy * c - dx * s;
        u0 = fminf(u0, u); u1 = fmaxf(u1, u); v0 = fminf(v0, v); v1 = fmaxf(v1, v);
    }
    return x0 < r->x1 - TOUCH && x1 > r->x0 + TOUCH && y0 < r->y1 - TOUCH && y1 > r->y0 + TOUCH
        && u0 < SHELL_FRONT - TOUCH && u1 > -SHELL_BACK + TOUCH && v0 < SHELL_SIDE - TOUCH && v1 > -SHELL_SIDE + TOUCH;
}
bool mapdef_fits(const mapdef_t *d, spot_t at)
{
    float a = at.h * (float)M_PI / 1800, c = cosf(a), s = sinf(a);
    bool desk = false;
    for (int i = 0; i < d->n_rect; i++) {
        if (d->rect[i].kind == SHAPE_DESK) desk = true;
        else if (hits(&d->rect[i], at, c, s)) return false;
    }
    if (!desk) return true;
    // her outline every 10 mm, each side from one corner up to the next
    const int8_t corner[5][2] = { { SHELL_FRONT, SHELL_SIDE }, { -SHELL_BACK, SHELL_SIDE }, { -SHELL_BACK, -SHELL_SIDE },
                                  { SHELL_FRONT, -SHELL_SIDE }, { SHELL_FRONT, SHELL_SIDE } };
    for (int i = 0; i < 4; i++) {
        int du = corner[i + 1][0] - corner[i][0], dv = corner[i + 1][1] - corner[i][1], len = abs(du) + abs(dv);
        for (int k = 0; k < len; k += 10) {
            float u = corner[i][0] + (float)du * k / len, v = corner[i][1] + (float)dv * k / len;
            if (!on_desk(d, at.x + u * c - v * s, at.y + u * s + v * c)) return false;
        }
    }
    return true;
}

// ---- into cells ----
static int cell_of(int mm) { return (mm >= 0 ? mm / MAP_CELL : -((-mm + MAP_CELL - 1) / MAP_CELL)) + MAP_N / 2; }   // rounds down
// cells i0..i1 x j0..j1; a thing doesn't cover an edge
static void paint(uint8_t *cells, int i0, int i1, int j0, int j1, uint8_t v)
{
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 >= MAP_N) i1 = MAP_N - 1;
    if (j1 >= MAP_N) j1 = MAP_N - 1;
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++)
            if (v != D_SURE || cells[j * MAP_N + i] != D_CLIFF) cells[j * MAP_N + i] = v;
}
void mapdef_draw(const mapdef_t *d, uint8_t *cells)
{
    bool desk = false;
    for (int i = 0; i < d->n_rect; i++) desk = desk || d->rect[i].kind == SHAPE_DESK;
    memset(cells, desk ? D_CLIFF : 0, MAP_N * MAP_N);
    for (int i = 0; i < d->n_rect; i++) {       // the desks: the cells whose middle is on one
        const rect_t *r = &d->rect[i];
        const int h = MAP_CELL / 2;
        if (r->kind == SHAPE_DESK) paint(cells, cell_of(r->x0 + h - 1), cell_of(r->x1 - h), cell_of(r->y0 + h - 1), cell_of(r->y1 - h), D_GROUND);
    }
    for (int i = 0; i < d->n_rect; i++) {       // the obstacles: every cell they touch
        const rect_t *r = &d->rect[i];
        if (r->kind == SHAPE_THING) paint(cells, cell_of(r->x0), cell_of(r->x1 - 1), cell_of(r->y0), cell_of(r->y1 - 1), D_SURE);
    }
    for (int i = 0; i < d->n_line; i++) {
        const line_t *l = &d->line[i];
        uint8_t v = l->kind == SHAPE_EDGE ? D_CLIFF : D_SURE;
        int wi = cell_of(d->pt[l->first][0]), wj = cell_of(d->pt[l->first][1]);        // the cell before
        for (int k = l->first; k < l->first + l->n - 1; k++) {
            float x = d->pt[k][0], y = d->pt[k][1], dx = d->pt[k + 1][0] - x, dy = d->pt[k + 1][1] - y;
            int steps = (int)ceilf(hypotf(dx, dy) / 5);
            for (int s = 0; s <= steps; s++) {
                float f = steps ? (float)s / steps : 0;
                int ci = cell_of((int)floorf(x + dx * f)), cj = cell_of((int)floorf(y + dy * f));
                if (ci != wi && cj != wj) paint(cells, ci, ci, wj, wj, v);      // no gap at a corner: she'd slip through it
                paint(cells, ci, ci, cj, cj, v);
                wi = ci; wj = cj;
            }
        }
    }
}
