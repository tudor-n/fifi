#include "face.h"
#include <math.h>
#include "esp_random.h"
#include "esp_timer.h"

#define BG   lv_color_hex(0x0E1116)
#define EYE  lv_color_hex(0xEAF6F4)
#define CX   240
#define CY   234
#define TICK_MS 20

// what an eye looks like; every tick the shown pose glides towards the wanted one
typedef struct {
    float gap;         // half distance between the eye centres
    float rx, ry;      // half size
    float top;         // upper lid: share of the eye covered (0..1)
    float tilt;        // upper lid slope, px over the eye's width, + = lower at the nose (determined), - = droopy
    float bottom;      // squint from below: share covered by a round cheek (0..1)
    float asym;        // + = her left eye (screen right) bigger by this share, other one smaller
} pose_t;

static const pose_t POSES[MOOD_COUNT] = {
    [MOOD_IDLE]       = {73, 54, 82, 0.00f,   0, 0.00f, 0.00f},
    [MOOD_HAPPY]      = {76, 60, 74, 0.00f,   0, 0.58f, 0.00f},
    [MOOD_CURIOUS]    = {76, 54, 82, 0.00f,   0, 0.00f, 0.18f},
    [MOOD_DETERMINED] = {73, 56, 76, 0.24f,  34, 0.00f, 0.00f},
    [MOOD_WIDE]       = {82, 66, 98, 0.00f,   0, 0.00f, 0.00f},
    [MOOD_SLEEPY]     = {73, 56, 74, 0.52f, -14, 0.00f, 0.00f},
};
static const char *NAMES[MOOD_COUNT] = {"idle", "happy", "curious", "determined", "wide", "sleepy"};

static lv_obj_t *canvas;
static mood_t mood = MOOD_IDLE;
static pose_t p;
static float lookx, looky, wantx, wanty, blink, shake;
static bool manual;
static int64_t next_look, blink_t0, next_blink, mood_t0;
static lv_area_t last_area;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static int rnd(int a, int b) { return a + (int)(esp_random() % (uint32_t)(b - a)); }

static void fill(lv_layer_t *l, float x1, float y1, float x2, float y2, int radius, lv_color_t c)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.radius = radius;
    lv_area_t a = {(int)lroundf(x1), (int)lroundf(y1), (int)lroundf(x2), (int)lroundf(y2)};
    if (a.x2 > a.x1 && a.y2 > a.y1) lv_draw_rect(l, &d, &a);
}

static void tri(lv_layer_t *l, float x0, float y0, float x1, float y1, float x2, float y2)
{
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR >= 3
    d.color = BG;
#else
    d.bg_color = BG;
#endif
    d.p[0].x = x0; d.p[0].y = y0;
    d.p[1].x = x1; d.p[1].y = y1;
    d.p[2].x = x2; d.p[2].y = y2;
    lv_draw_triangle(l, &d);
}

static void draw_eye(lv_layer_t *l, int side)       // side -1 = screen left, +1 = screen right
{
    float s = 1 + side * p.asym;
    float open = 1 - blink;
    float rx = p.rx * s * (1 + 0.10f * blink), ry = fmaxf(5, p.ry * s * open);
    float cx = CX + side * p.gap + lookx * 46 + shake, cy = CY + looky * 40;
    fill(l, cx - rx, cy - ry, cx + rx, cy + ry, LV_RADIUS_CIRCLE, EYE);
    float x1 = cx - rx - 2, x2 = cx + rx + 2, ytop = cy - ry - 2;
    if (p.top > 0.01f && open > 0.3f) {
        float y = cy - ry + 2 * ry * p.top;
        float yl = y - side * -p.tilt / 2, yr = y + side * -p.tilt / 2;   // nose side lower when tilt > 0
        float ymin = fminf(yl, yr), ymax = fmaxf(yl, yr);
        fill(l, x1, ytop, x2, ymin, 0, BG);
        if (ymax - ymin > 1) {
            if (yl > yr) tri(l, x1, ymin, x2, ymin, x1, ymax);
            else         tri(l, x1, ymin, x2, ymin, x2, ymax);
        }
    }
    if (p.bottom > 0.01f && open > 0.3f) {
        float r = rx * 1.45f, y = cy + ry - 2 * ry * p.bottom;
        fill(l, cx - r, y, cx + r, y + 2 * r, LV_RADIUS_CIRCLE, BG);
    }
}

static void on_draw(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    draw_eye(l, -1);
    draw_eye(l, 1);
}

static void glide(float *v, float to, float k) { *v += (to - *v) * k; }

static void tick(lv_timer_t *t)
{
    int64_t now = now_ms();
    const pose_t *w = &POSES[mood];
    pose_t p0 = p;
    float lx0 = lookx, ly0 = looky, b0 = blink, s0 = shake;
    glide(&p.gap, w->gap, 0.22f);   glide(&p.rx, w->rx, 0.22f);       glide(&p.ry, w->ry, 0.22f);
    glide(&p.top, w->top, 0.22f);   glide(&p.tilt, w->tilt, 0.22f);
    glide(&p.bottom, w->bottom, 0.22f); glide(&p.asym, w->asym, 0.22f);
    if (!manual && now > next_look) {
        bool home = rnd(0, 100) < 45;
        wantx = home ? 0 : rnd(-80, 80) / 100.0f;
        wanty = home ? 0 : rnd(-50, 50) / 100.0f;
        if (mood == MOOD_SLEEPY) { wantx *= 0.3f; wanty = 0.3f; }
        next_look = now + rnd(900, 3800);
    }
    glide(&lookx, wantx, manual ? 0.35f : 0.18f);
    glide(&looky, wanty, manual ? 0.35f : 0.18f);
    int len = mood == MOOD_SLEEPY ? 700 : 170;
    if (now > next_blink) {
        blink_t0 = now;
        next_blink = now + len + (rnd(0, 100) < 15 ? 90 : rnd(2200, 6000));   // now and then a double blink
    }
    float ph = (now - blink_t0) / (float)len;
    blink = (ph >= 0 && ph < 1) ? sinf(ph * (float)M_PI) : 0;
    float sm = (now - mood_t0) / 1000.0f;
    shake = (mood == MOOD_WIDE && sm < 0.6f) ? 9 * sinf(sm * 60) * (1 - sm / 0.6f) : 0;

    // redraw only when something moved, and only that area
    if (fabsf(p.rx - p0.rx) + fabsf(p.ry - p0.ry) + fabsf(p.gap - p0.gap) + fabsf(p.tilt - p0.tilt) +
        100 * (fabsf(p.top - p0.top) + fabsf(p.bottom - p0.bottom) + fabsf(p.asym - p0.asym) +
               fabsf(lookx - lx0) + fabsf(looky - ly0) + fabsf(blink - b0)) + fabsf(shake - s0) < 0.15f) return;
    float m = 1 + fabsf(p.asym), hw = p.gap + p.rx * m * 1.1f + 6, hh = p.ry * m + 6;
    float cx = CX + lookx * 46 + shake, cy = CY + looky * 40;
    lv_area_t a = {(int)(cx - hw), (int)(cy - hh), (int)(cx + hw), (int)(cy + hh)};
    lv_obj_invalidate_area(canvas, &last_area);
    lv_obj_invalidate_area(canvas, &a);
    last_area = a;
}

void face_create(lv_obj_t *screen)
{
    lv_obj_set_style_bg_color(screen, BG, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    canvas = lv_obj_create(screen);
    lv_obj_remove_style_all(canvas);
    lv_obj_set_size(canvas, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas, on_draw, LV_EVENT_DRAW_MAIN, NULL);
    p = POSES[MOOD_IDLE];
    p.ry = 5;                                    // she wakes up: eyes open from a slit
    next_look = now_ms() + 1500;
    next_blink = now_ms() + 1200;
    blink_t0 = -10000;
    lv_timer_create(tick, TICK_MS, NULL);
}

void face_set_mood(mood_t m) { mood = m; mood_t0 = now_ms(); }
mood_t face_mood(void) { return mood; }
const char *face_mood_name(mood_t m) { return NAMES[m]; }
void face_look(float x, float y) { manual = true; wantx = x; wanty = y; }
void face_look_auto(void) { manual = false; next_look = now_ms() + 500; }
