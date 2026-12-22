#include "face.h"
#include <math.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"

LV_FONT_DECLARE(grotesk_60)
LV_FONT_DECLARE(grotesk_40)
LV_FONT_DECLARE(grotesk_28)

// ---- colours ----
static const struct { const char *name; theme_t t; } THEMES[] = {
    {"appy",       {0x181816, 0xE8E6E6, 0x8E8E93, 0x2EC4B6, 0xFFB547, 0x242626, 0xE8E6E6, 0x181816, 0x2EC4B6}},
    {"appy-mono",  {0x181816, 0xE8E6E6, 0x8E8E93, 0xE8E6E6, 0xF0808A, 0x242626, 0xE8E6E6, 0x181816, 0xE8E6E6}},
    {"fifi",       {0x0E1116, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x0E1116, 0x2EC4B6}},
    {"fifi-black", {0x000000, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x000000, 0x2EC4B6}},
    {"system",     {0x000000, 0xF5F5F7, 0x8E8E93, 0x64A8FF, 0xFFD60A, 0x1C1C1E, 0xF5F5F7, 0x000000, 0x64A8FF}},
};
theme_t TH;
static int theme_i;
const char *theme_name(void) { return THEMES[theme_i].name; }
static uint32_t panel(uint32_t c)           // nearest colour the 16-bit panel can show (cutting off bits tints the greys)
{
    int r = ((c >> 16) * 31 + 127) / 255, g = ((c >> 8 & 255) * 63 + 127) / 255, b = ((c & 255) * 31 + 127) / 255;
    return (uint32_t)(r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
const char *theme_at(int i, theme_t *t)
{
    *t = THEMES[i].t;
    uint32_t *c = (uint32_t *)t;
    for (size_t k = 0; k < sizeof *t / sizeof *c; k++) c[k] = panel(c[k]);
    return THEMES[i].name;
}
bool theme_set(const char *n)
{
    for (int i = 0; i < THEME_N; i++) {
        if (strcmp(n, THEMES[i].name)) continue;
        theme_i = i;
        theme_at(i, &TH);
        return true;
    }
    return false;
}

// ---- eye shapes: CSS boxes from the design ----
enum { OVAL, ARC_UP, ARC_DOWN };
#define NOLID -60
#define NOCHEEK 260
typedef struct {
    float x, y, w, h;       // box
    float lid, slope;       // upper lid: height below the box top at its middle, and px per px (+ = lower on the right)
    float cheek;            // smile: top of the round cheek (r 74) below the box top
    float stroke;           // arcs only
} eye_t;
typedef struct { uint8_t kind[2]; eye_t e[2]; bool dim; } shape_t;
#define O(x, y, w, h) {x, y, w, h, NOLID, 0, NOCHEEK, 0}
#define A(x, y, w, h, s) {x, y, w, h, NOLID, 0, NOCHEEK, s}
#define LID(x, y, w, h, l, s) {x, y, w, h, l, s, NOCHEEK, 0}
static const shape_t SHAPE[FACE_ALL] = {
    [FACE_IDLE]     = {{OVAL, OVAL}, {O(114, 150, 108, 164), O(258, 150, 108, 164)}},
    [FACE_HAPPY]    = {{ARC_UP, ARC_UP}, {A(108, 200, 120, 68, 26), A(252, 200, 120, 68, 26)}},
    [FACE_DRIVING]  = {{OVAL, OVAL}, {LID(114, 150, 108, 164, 60.4f, 0.1405f), LID(258, 150, 108, 164, 60.4f, -0.1405f)}},
    [FACE_TURN_L]   = {{OVAL, OVAL}, {O(66, 144, 112, 176), O(216, 156, 92, 152)}},
    [FACE_TURN_R]   = {{OVAL, OVAL}, {O(172, 156, 92, 152), O(302, 144, 112, 176)}},
    [FACE_EDGE]     = {{OVAL, OVAL}, {LID(114, 208, 108, 164, 48, 0), LID(258, 208, 108, 164, 48, 0)}},
    [FACE_LIFT]     = {{OVAL, OVAL}, {O(114, 96, 108, 164), O(258, 96, 108, 164)}},
    [FACE_ARRIVED]  = {{OVAL, OVAL}, {O(104, 134, 128, 196), O(248, 134, 128, 196)}},
    [FACE_LOVE]     = {{OVAL, OVAL}, {{114, 112, 108, 164, NOLID, 0, 100, 0}, {258, 112, 108, 164, NOLID, 0, 100, 0}}},
    [FACE_STARTLED] = {{OVAL, OVAL}, {O(104, 168, 128, 128), O(248, 168, 128, 128)}},
    [FACE_LOW]      = {{OVAL, OVAL}, {LID(114, 176, 108, 152, 73.8f, -0.2867f), LID(258, 176, 108, 152, 73.8f, 0.2867f)}, true},
    [FACE_BOOP_L]   = {{ARC_UP, OVAL}, {A(108, 208, 120, 68, 26), O(258, 150, 108, 164)}},
    [FACE_BOOP_R]   = {{OVAL, ARC_UP}, {O(114, 150, 108, 164), A(252, 208, 120, 68, 26)}},
    [FACE_ASLEEP]   = {{ARC_DOWN, ARC_DOWN}, {A(118, 224, 100, 44, 16), A(262, 224, 100, 44, 16)}},
    [FACE_MENU]     = {{OVAL, OVAL}, {LID(181, 30, 54, 82, 28, 0), LID(245, 30, 54, 82, 28, 0)}},
    [FACE_STATUS]   = {{OVAL, OVAL}, {O(338, 28, 54, 82), O(402, 28, 54, 82)}},
    [FACE_DELIVERY] = {{ARC_UP, ARC_UP}, {A(148, 62, 84, 46, 20), A(248, 62, 84, 46, 20)}},
    [FACE_NONE]     = {{OVAL, OVAL}, {O(230, -60, 4, 4), O(246, -60, 4, 4)}},
};
static const char *NAMES[FACE_ALL] = {"idle", "happy", "driving", "turn-left", "turn-right", "edge", "lift", "arrived",
    "love", "startled", "low", "boop-left", "boop-right", "asleep", "(menu)", "(status)", "(delivery)", "(none)"};

// ---- drawing: every eye is a mask with soft edges, filled row by row ----
#define MW 144
#define MH 212
typedef struct { uint8_t *a; lv_image_dsc_t img; int x, y; } mask_t;
static mask_t eye_m[2], star_m[3];
static uint16_t row[MW];

static void mask_new(mask_t *m, int w, int h)
{
    m->a = heap_caps_calloc(1, w * h, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    m->img.header.magic = LV_IMAGE_HEADER_MAGIC;
    m->img.header.cf = LV_COLOR_FORMAT_A8;
    m->img.header.w = w; m->img.header.h = h; m->img.header.stride = w;
    m->img.data_size = w * h;
    m->img.data = m->a;
}
static void span(float l, float r, int w)               // adds a quarter row
{
    if (l < 0) l = 0;
    if (r > w) r = w;
    if (r <= l) return;
    int a = (int)l, b = (int)r;
    if (a == b) { row[a] += (uint16_t)((r - l) * 64); return; }
    row[a] += (uint16_t)((a + 1 - l) * 64);
    for (int i = a + 1; i < b; i++) row[i] += 64;
    if (b < w) row[b] += (uint16_t)((r - b) * 64);
}
static void put_row(uint8_t *d, int w) { for (int i = 0; i < w; i++) d[i] = row[i] > 255 ? 255 : row[i]; }

static void draw_mask(const eye_t *e, int kind, float sy, float dx, float dy, mask_t *m)
{
    float bx = e->x + dx, by = e->y + dy, mid = by + e->h / 2;
    m->x = (int)floorf(bx) - 1;
    m->y = (int)floorf(mid - e->h * sy / 2) - 1;
    float ox = bx - m->x, w = e->w, h = e->h;
    for (int py = 0; py < MH; py++) {
        memset(row, 0, sizeof row);
        for (int s = 0; s < 4; s++) {
            float y = (m->y + py + 0.125f + 0.25f * s - mid) / sy + h / 2;      // inside the unblinked box
            if (y < 0 || y >= h) continue;
            float l, r;
            if (kind == OVAL) {
                float t = 2 * y / h - 1, half = w / 2 * sqrtf(1 - t * t);
                l = w / 2 - half; r = w / 2 + half;
                float u = y - e->lid;
                if (fabsf(e->slope) < 0.002f) { if (u < 0) continue; }
                else if (e->slope > 0) r = fminf(r, w / 2 + u / e->slope);
                else l = fmaxf(l, w / 2 + u / e->slope);
                float c = y - e->cheek - 74;
                if (c > -74 && c < 74) {
                    float q = sqrtf(74 * 74 - c * c);
                    span(ox + l, ox + fminf(r, w / 2 - q), MW);
                    l = fmaxf(l, w / 2 + q);
                }
                span(ox + l, ox + r, MW);
            } else {
                float v = kind == ARC_UP ? y : h - y, st = e->stroke;
                float ro = fminf(w / 2, h), ri = ro - st, d = v < ro ? ro - sqrtf(ro * ro - (ro - v) * (ro - v)) : 0;
                l = d; r = w - d;
                if (v > st) {
                    float k = v - st, q = st + (k < ri ? ri - sqrtf(ri * ri - (ri - k) * (ri - k)) : 0);
                    span(ox + l, ox + q, MW);
                    l = w - q;
                }
                span(ox + l, ox + r, MW);
            }
        }
        put_row(m->a + py * MW, MW);
    }
}

#define SN 64
static void draw_star(mask_t *m, float cx, float cy, float size)      // size = the design's svg box (24 units)
{
    static const float P[8][2] = {{0, -10}, {2, -2}, {10, 0}, {2, 2}, {0, 10}, {-2, 2}, {-10, 0}, {-2, -2}};
    m->x = (int)floorf(cx) - SN / 2;
    m->y = (int)floorf(cy) - SN / 2;
    float k = size / 24, ox = cx - m->x, oy = cy - m->y;
    for (int py = 0; py < SN; py++) {
        memset(row, 0, sizeof row);
        for (int s = 0; s < 4; s++) {
            float y = (py + 0.125f + 0.25f * s - oy) / k, l = 99, r = -99;
            for (int i = 0; i < 8; i++) {                               // the star is one span on every row
                const float *a = P[i], *b = P[(i + 1) & 7];
                if ((a[1] <= y) == (b[1] <= y)) continue;
                float x = a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
                l = fminf(l, x); r = fmaxf(r, x);
            }
            if (r > l) span(ox + l * k, ox + r * k, SN);
        }
        put_row(m->a + py * SN, SN);
    }
}

static lv_color_t mix(uint32_t c, float a) { return lv_color_mix(lv_color_hex(c), lv_color_hex(TH.bg), (uint8_t)(255 * LV_CLAMP(0, a, 1))); }
static void blit(lv_layer_t *l, mask_t *m, lv_color_t c)
{
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = &m->img;
    d.recolor = c;
    d.recolor_opa = LV_OPA_COVER;
    lv_area_t a = {m->x, m->y, m->x + m->img.header.w - 1, m->y + m->img.header.h - 1};
    lv_draw_image(l, &d, &a);
}
static void box(lv_layer_t *l, float x, float y, float w, float h, int r, lv_color_t c, int border)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = r;
    if (border) { d.bg_opa = 0; d.border_width = border; d.border_color = c; d.border_opa = 255; }
    else d.bg_color = c;
    lv_area_t a = {lroundf(x), lroundf(y), lroundf(x + w) - 1, lroundf(y + h) - 1};
    lv_draw_rect(l, &d, &a);
}
static void line(lv_layer_t *l, float x1, float y1, float x2, float y2, int w, lv_color_t c)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1; d.p1.y = y1; d.p2.x = x2; d.p2.y = y2;
    d.width = w; d.color = c; d.round_start = d.round_end = 1;
    lv_draw_line(l, &d);
}
static void text(lv_layer_t *l, float x, float y, const char *s, const lv_font_t *f, lv_color_t c)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = s; d.font = f; d.color = c;
    lv_area_t a = {lroundf(x), lroundf(y), lroundf(x) + 120, lroundf(y) + f->line_height};
    lv_draw_label(l, &d, &a);
}

// ---- state ----
static lv_obj_t *canvas;
static face_t base = FACE_IDLE, once = FACE_IDLE, place = FACE_IDLE, shown = FACE_IDLE;
static int64_t once_end, t_shown, next_blink, blink_t0 = -10000, next_look, close_t0;
static bool closing, manual, again;
static eye_t e[2];
static float dim, lookx, looky, fromx, fromy, wantx, wanty, mx, my, acc;
static int64_t look_t0; static int look_len = 1000;
static int batt = -1;
static lv_area_t last_eyes;

static int64_t ms_now(void) { return esp_timer_get_time() / 1000; }
static int rnd(int a, int b) { return a + (int)(esp_random() % (uint32_t)(b - a)); }
static float smooth(float t) { t = LV_CLAMP(0, t, 1); return t * t * (3 - 2 * t); }
static float key(float t, const float (*k)[2], int n)       // eased keyframes, t = 0..1
{
    for (int i = 1; i < n; i++)
        if (t <= k[i][0]) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * smooth((t - k[i - 1][0]) / (k[i][0] - k[i - 1][0]));
    return k[n - 1][1];
}
static float phase(int64_t now, int period) { return ((now - t_shown) % period) / (float)period; }

static void on_draw(lv_event_t *ev)
{
    lv_layer_t *l = lv_event_get_layer(ev);
    int64_t now = ms_now();
    if (shown == FACE_NONE) return;
    float breathe = shown == FACE_ASLEEP ? 1 - 0.125f * (1 - cosf(phase(now, 4200) * 2 * (float)M_PI)) : 1;
    lv_color_t c = lv_color_mix(lv_color_hex(0x8E979C), lv_color_hex(TH.eye), (uint8_t)(255 * dim));
    if (breathe < 0.999f) c = mix(TH.eye, breathe);
    blit(l, &eye_m[0], c);
    blit(l, &eye_m[1], c);
    if (acc < 0.02f) return;
    switch (shown) {
    case FACE_ARRIVED:
        for (int i = 0; i < 3; i++) blit(l, &star_m[i], mix(TH.accent, acc));
        break;
    case FACE_EDGE:
        for (int i = 0; i < 15; i++) box(l, 80 + 22 * i, 424, 12, 6, 0, mix(TH.caution, acc), 0);
        break;
    case FACE_LIFT: {
        float p = 0.5f - 0.5f * cosf(phase(now, 1100) * 2 * (float)M_PI), y = 318 + 6 - 12 * p, o = acc * (0.35f + 0.65f * p);
        for (int i = 1; i >= 0; i--) {
            lv_color_t k = mix(TH.accent, o * (i ? 0.45f : 1));
            line(l, 212, y + 52 + 28 * i, 240, y + 24 + 28 * i, 10, k);
            line(l, 240, y + 24 + 28 * i, 268, y + 52 + 28 * i, 10, k);
        }
        break; }
    case FACE_STARTLED:
        text(l, 364, 34, "?!", &grotesk_60, mix(TH.caution, acc));
        box(l, 60, 200, 8, 64, 4, mix(TH.caution, 0.7f * acc), 0);
        box(l, 412, 200, 8, 64, 4, mix(TH.caution, 0.7f * acc), 0);
        break;
    case FACE_LOW:
        box(l, 380, 44, 56, 28, 6, mix(TH.caution, acc), 3);
        box(l, 386, 50, 10, 16, 2, mix(TH.caution, acc), 0);
        box(l, 437, 52, 5, 12, 2, mix(TH.caution, acc), 0);
        break;
    case FACE_ASLEEP:
        for (int i = 0; i < 2; i++) {
            float t = phase(now + 1500 * i, 3000), o = t < 0.3f ? t / 0.3f : 1 - (t - 0.3f) / 0.7f;
            text(l, (i ? 384 : 352) + 14 * t, (i ? 56 : 96) + 10 - 36 * t, "z", i ? &grotesk_28 : &grotesk_40, mix(TH.accent, acc * o * (i ? 0.6f : 1)));
        }
        if (batt >= 0) {
            box(l, 120, 392, 240, 10, 5, mix(TH.surface, acc), 0);
            box(l, 120, 392, LV_MAX(10, 240 * batt / 100), 10, 5, mix(TH.accent, acc), 0);
        }
        break;
    default: break;
    }
}
static void dirty(int x1, int y1, int x2, int y2) { lv_area_t a = {x1, y1, x2, y2}; lv_obj_invalidate_area(canvas, &a); }

static face_t wanted(int64_t now)
{
    if (place != FACE_IDLE) return place;
    return now < once_end ? once : base;
}
static bool blinks(face_t f)
{
    return f == FACE_IDLE || f == FACE_DRIVING || f == FACE_LIFT || f == FACE_LOW || f == FACE_EDGE || f == FACE_MENU || f == FACE_STATUS;
}
static void show(face_t f, int64_t now)
{
    shown = f; t_shown = now; acc = 0;
    lv_obj_invalidate(canvas);
}

static void tick(lv_timer_t *t)
{
    int64_t now = ms_now();
    face_t w = wanted(now);
    const shape_t *a = &SHAPE[shown], *b = &SHAPE[w];
    if (w != shown && !closing) {
        if (memcmp(a->kind, b->kind, 2)) { closing = true; close_t0 = now; }       // oval <-> arc: change behind a blink
        else show(w, now);
    }
    if (closing && now - close_t0 >= 70) {
        closing = false;
        w = wanted(now);
        bool far = place != FACE_IDLE || shown >= FACE_COUNT;
        for (int i = 0; i < 2; i++) if (far || SHAPE[w].kind[i] != SHAPE[shown].kind[i]) e[i] = SHAPE[w].e[i];
        show(w, now);
        blink_t0 = now - 70;                         // = the opening half of a blink
        next_blink = now + rnd(2500, 6000);
    }
    b = &SHAPE[shown];
    // glide to the wanted shape: ease-out, ~200 ms
    float k = 0.24f;
    for (int i = 0; i < 2; i++) {
        float *v = &e[i].x; const float *g = &b->e[i].x;
        for (int j = 0; j < 8; j++) v[j] += (g[j] - v[j]) * k;
    }
    dim += ((b->dim ? 1 : 0) - dim) * k;
    if (!closing) acc += (1 - acc) * 0.16f;

    // blink: closes in 70 ms, opens in 120 ms, every 2.5-6 s, one in five twice; low battery slower
    if (blinks(shown) && !closing && now > next_blink) {
        blink_t0 = now;
        next_blink = again ? now + rnd(2500, 6000) : now + (rnd(0, 5) == 0 ? 260 : rnd(2500, 6000));
        again = next_blink - now < 300;
        if (shown == FACE_LOW) next_blink = now + 7000;
    }
    float slow = shown == FACE_LOW ? 3 : 1, d = (now - blink_t0) / slow, sy = 1;
    if (closing) sy = 1 - 0.93f * smooth((now - close_t0) / 70.0f);
    else if (d < 70) sy = 1 - 0.93f * smooth(d / 70);
    else if (d < 190) sy = 0.07f + 0.93f * smooth((d - 70) / 120);

    // looking around (idle only), or following a finger
    if (shown == FACE_IDLE && !manual && now > next_look) {
        int r = rnd(0, 100);
        fromx = lookx; fromy = looky; look_t0 = now; look_len = rnd(800, 1200);
        wantx = r < 45 ? 0 : r < 72 ? -30 : 26;
        wanty = r < 45 ? 0 : r < 72 ? -6 : 4;
        next_look = now + look_len + rnd(1200, 3200);
    }
    if (shown != FACE_IDLE && !manual) { lookx += (0 - lookx) * k; looky += (0 - looky) * k; wantx = wanty = fromx = fromy = 0; }
    else if (manual) { lookx += (wantx - lookx) * 0.3f; looky += (wanty - looky) * 0.3f; }
    else { float u = smooth((now - look_t0) / (float)look_len); lookx = fromx + (wantx - fromx) * u; looky = fromy + (wanty - fromy) * u; }

    mx = my = 0;
    int64_t since = now - t_shown;
    if (shown == FACE_HAPPY || shown == FACE_LOVE) my = -4 * (1 - cosf(phase(now, 1200) * 2 * (float)M_PI));
    if (shown == FACE_DRIVING) mx = -4 * cosf(phase(now, 3200) * 2 * (float)M_PI);
    if (shown == FACE_ASLEEP) my = 2.5f * (1 - cosf(phase(now, 4200) * 2 * (float)M_PI));
    if (shown == FACE_ARRIVED) {
        static const float B[][2] = {{0, 0}, {.14f, -34}, {.28f, 0}, {.38f, -14}, {.48f, 0}, {1, 0}};
        my = key(phase(now, 1600), B, 6);
    }
    if (shown == FACE_STARTLED && since < 420) {
        static const float B[][2] = {{0, 0}, {.2f, -12}, {.4f, 10}, {.6f, -7}, {.8f, 4}, {1, 0}};
        mx = key(since / 420.0f, B, 6);
    }

    // redraw only what moved
    static eye_t le[2]; static float ls, lx, ly, ld;
    float dx = lookx + mx, dy = looky + my, diff = 100 * fabsf(sy - ls) + fabsf(dx - lx) + fabsf(dy - ly) + 50 * fabsf(dim - ld);
    for (int i = 0; i < 2; i++) for (int j = 0; j < 8; j++) diff += fabsf((&e[i].x)[j] - (&le[i].x)[j]) * (j == 5 ? 60 : 1);
    if (diff > 0.12f) {
        memcpy(le, e, sizeof e); ls = sy; lx = dx; ly = dy; ld = dim;
        for (int i = 0; i < 2; i++) draw_mask(&e[i], b->kind[i], sy, dx, dy, &eye_m[i]);
        lv_area_t n = {eye_m[0].x, eye_m[0].y, eye_m[1].x + (int)e[1].w + 4, LV_MAX(eye_m[0].y + e[0].h, eye_m[1].y + e[1].h) + 4};
        n.y1 = LV_MIN(n.y1, eye_m[1].y);
        lv_obj_invalidate_area(canvas, &last_eyes);
        lv_obj_invalidate_area(canvas, &n);
        last_eyes = n;
    } else if (shown == FACE_ASLEEP) lv_obj_invalidate_area(canvas, &last_eyes);    // its brightness breathes
    static int odd;
    bool fading = acc < 0.98f;
    if (shown == FACE_ARRIVED) {
        static const float B[][2] = {{0, 1}, {.2f, 1.14f}, {.4f, .98f}, {1, 1}}, S3[3][3] = {{70, 74, 52}, {410, 98, 36}, {386, 386, 28}};
        float s = key(phase(now, 1300), B, 4);
        for (int i = 0; i < 3; i++) {
            draw_star(&star_m[i], S3[i][0], S3[i][1], S3[i][2] * s);
            dirty(star_m[i].x, star_m[i].y, star_m[i].x + SN, star_m[i].y + SN);
        }
    } else if (shown == FACE_LIFT && (odd++ & 1)) dirty(200, 318, 280, 420);
    else if (shown == FACE_ASLEEP && (odd++ & 1)) { dirty(346, 26, 430, 152); if (fading) dirty(116, 388, 364, 406); }
    else if (fading && shown == FACE_EDGE) dirty(76, 420, 404, 434);
    else if (fading && shown == FACE_STARTLED) { dirty(360, 30, 479, 110); dirty(56, 196, 72, 268); dirty(408, 196, 424, 268); }
    else if (fading && shown == FACE_LOW) dirty(376, 40, 446, 76);
}

void face_create(lv_obj_t *scr)
{
    theme_set(theme_name());                 // appy, or the saved one
    lv_obj_set_style_bg_color(scr, lv_color_hex(TH.bg), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 2; i++) mask_new(&eye_m[i], MW, MH);
    for (int i = 0; i < 3; i++) mask_new(&star_m[i], SN, SN);
    canvas = lv_obj_create(scr);
    lv_obj_remove_style_all(canvas);
    lv_obj_set_size(canvas, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas, on_draw, LV_EVENT_DRAW_MAIN, NULL);
    memcpy(e, SHAPE[FACE_IDLE].e, sizeof e);
    int64_t now = ms_now();
    closing = true; close_t0 = now + 300;            // she wakes up: closed, then the eyes open
    next_blink = now + 2500;
    next_look = now + 2000;
    lv_timer_create(tick, 20, NULL);
}
void face_set(face_t f) { if (f < FACE_COUNT) base = f; }
void face_play(face_t f, int ms) { if (f < FACE_COUNT) { once = f; once_end = ms_now() + ms; if (f == shown) t_shown = ms_now(); } }
void face_place(face_t f) { place = f >= FACE_MENU && f < FACE_ALL ? f : FACE_IDLE; if (place != FACE_IDLE) once_end = 0; }
face_t face_now(void) { return wanted(ms_now()); }
const char *face_name(face_t f) { return f < FACE_ALL ? NAMES[f] : "?"; }
int face_find(const char *n) { for (int i = 0; i < FACE_COUNT; i++) if (!strcmp(n, NAMES[i])) return i; return -1; }
void face_look(float x, float y) { manual = true; wantx = 40 * x; wanty = 30 * y; }
void face_look_auto(void)
{
    if (!manual) return;
    manual = false; fromx = lookx; fromy = looky; wantx = wanty = 0; look_t0 = ms_now(); look_len = 900; next_look = ms_now() + 2500;
}
void face_battery(int p) { batt = p; }
void face_redraw(void) { lv_obj_set_style_bg_color(lv_obj_get_parent(canvas), lv_color_hex(TH.bg), 0); lv_obj_invalidate(canvas); }
