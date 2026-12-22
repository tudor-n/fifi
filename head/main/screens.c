#include "screens.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "face.h"
#include "link.h"
#include "store.h"
#include "touch.h"
#include "lvgl_private.h"          // clip area, for the countdown ring

LV_FONT_DECLARE(inter_sb_136)
LV_FONT_DECLARE(inter_sb_96)
LV_FONT_DECLARE(inter_sb_52)
LV_FONT_DECLARE(inter_sb_30)
LV_FONT_DECLARE(inter_sb_26)
LV_FONT_DECLARE(inter_sb_22)
LV_FONT_DECLARE(inter_sb_20)
LV_FONT_DECLARE(inter_20)
LV_FONT_DECLARE(inter_15)
LV_FONT_DECLARE(mono_17)

static const char *TAG = "screens";
typedef enum { S_NONE, S_MENU, S_STATUS, S_THEME, S_DELIVERY, S_DEBUG } sheet_t;
static const struct { const char *name, *time; bool left; } PLACE[3] = {
    {"My seat", "20 s", true}, {"Desk 2 front", "55 s", false}, {"Arm desk", "1 min", false}};

static lv_obj_t *root, *sheet, *badge;
static sheet_t open_;
static int64_t opened, touched;
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static lv_color_t C(uint32_t c) { return lv_color_hex(c); }

// ---- building blocks ----
static lv_obj_t *label(lv_obj_t *p, int x, int y, const char *s, const lv_font_t *f, uint32_t c, int space)
{
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_text(l, s);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(c), 0);
    lv_obj_set_style_text_letter_space(l, space, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}
static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, int r, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, r, 0);
    lv_obj_set_style_bg_color(o, C(c), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}
// a touch target: the screen's own handler finds it by position
#define NBTN THEME_N
static struct { lv_obj_t *o; uint32_t c; } btn[NBTN];
static void set_btn(int i, lv_obj_t *o, uint32_t c) { btn[i].o = o; btn[i].c = c; }
static int hit(lv_point_t p)
{
    for (int i = 0; i < NBTN; i++) {
        if (!btn[i].o) continue;
        lv_area_t a;
        lv_obj_get_coords(btn[i].o, &a);
        if (p.x >= a.x1 && p.x <= a.x2 && p.y >= a.y1 && p.y <= a.y2) return i;
    }
    return -1;
}
static void press(int i)                            // -1 = none
{
    for (int k = 0; k < NBTN; k++)
        if (btn[k].o) lv_obj_set_style_bg_color(btn[k].o, k == i ? lv_color_mix(C(TH.muted), C(btn[k].c), 90) : C(btn[k].c), 0);
}
static void brand(const char *tag)
{
    label(sheet, 28, 24, "fifi", &inter_sb_22, TH.eye, 0);
    if (tag) label(sheet, 74, 27, tag, &inter_20, TH.caution, 0);
}

// ---- the sheets ----
static lv_obj_t *v_time, *v_ring, *v_pct, *v_sign, *v_state, *v_val[3], *v_dot[3], *v_dbg[8];
static int64_t deliver_end;
#define DELIVER_MS 30000

static void close_sheet(void)
{
    if (sheet) lv_obj_delete(sheet);
    sheet = NULL;
    memset(btn, 0, sizeof btn);
    open_ = S_NONE;
    face_place(FACE_IDLE);
}
static void new_sheet(sheet_t s, face_t eyes)
{
    close_sheet();
    open_ = s;
    opened = now_ms();
    face_place(eyes);
    sheet = box(root, 0, 0, 480, 480, 0, TH.bg);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_TRANSP, 0);
}
static void open_menu(void)
{
    new_sheet(S_MENU, FACE_MENU);
    brand(NULL);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = box(sheet, 16, 144 + 104 * i, 448, 96, 16, TH.surface);
        lv_obj_align(label(b, 0, 0, PLACE[i].name, &inter_sb_30, TH.eye, -1), LV_ALIGN_LEFT_MID, 28, 0);
        lv_obj_align(label(b, 0, 0, PLACE[i].time, &inter_20, TH.muted, 0), LV_ALIGN_RIGHT_MID, -28, 0);
        set_btn(i, b, TH.surface);
    }
}

static void ring_draw(lv_event_t *e)                // time left, clockwise from the top left corner
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = 0; d.radius = 12; d.border_width = 6; d.border_color = C(TH.surface);
    lv_area_t all = {4, 4, 475, 475}, was = l->_clip_area, c;
    lv_draw_rect(l, &d, &all);
    d.border_color = C(TH.eye);
    float left = (deliver_end - now_ms()) / (float)DELIVER_MS * 4;
    for (int i = 0; i < 4; i++) {
        int n = (int)(472 * LV_CLAMP(0, left - i, 1));
        if (n <= 0) break;
        const lv_area_t side[4] = {{4, 4, 3 + n, 9}, {470, 4, 475, 3 + n}, {476 - n, 470, 475, 475}, {4, 476 - n, 9, 475}};
        if (!lv_area_intersect(&c, &was, &side[i])) continue;
        l->_clip_area = c;
        lv_draw_rect(l, &d, &all);
        l->_clip_area = was;
    }
}
static void open_delivery(bool demo)
{
    new_sheet(S_DELIVERY, FACE_DELIVERY);
    deliver_end = now_ms() + DELIVER_MS;
    v_ring = box(sheet, 0, 0, 480, 480, 0, TH.bg);
    lv_obj_set_style_bg_opa(v_ring, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(v_ring, ring_draw, LV_EVENT_DRAW_MAIN, NULL);
    if (demo) brand("demo");
    v_time = label(sheet, 0, 0, "0:30", &inter_sb_96, TH.eye, -4);
    lv_obj_align(v_time, LV_ALIGN_TOP_MID, 0, 188 - inter_sb_96.line_height / 2);
    lv_obj_align(label(sheet, 0, 0, "Your bottle's here. Then she heads home.", &inter_20, TH.muted, 0), LV_ALIGN_TOP_MID, 0, 256);
    static const char *T[2] = {"Stay", "Send back"};
    for (int i = 0; i < 2; i++) {
        uint32_t c = i ? TH.primary : TH.surface;
        lv_obj_t *b = box(sheet, 28 + 218 * i, 340, 206, 104, 52, c);
        lv_obj_center(label(b, 0, 0, T[i], &inter_sb_26, i ? TH.on_primary : TH.eye, -1));
        set_btn(i, b, c);
    }
}

static int percent(int mv)                          // 2 Li-ion cells, resting voltage
{
    static const int V[][2] = {{6400, 0}, {6900, 6}, {7200, 14}, {7400, 32}, {7600, 54}, {7800, 68}, {8000, 82}, {8200, 95}, {8350, 100}};
    if (mv <= V[0][0]) return 0;
    for (int i = 1; i < 9; i++)
        if (mv < V[i][0]) return V[i - 1][1] + (V[i][1] - V[i - 1][1]) * (mv - V[i - 1][0]) / (V[i][0] - V[i - 1][0]);
    return 100;
}
static void set_text(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }
static void fill_status(void)
{
    body_t b = link_body();
    char s[16];
    bool on = b.online && b.mv > 3000;
    snprintf(s, sizeof s, "%d", percent(b.mv));
    set_text(v_pct, on ? s : "\xE2\x80\x93");
    lv_obj_set_style_text_opa(v_sign, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_align_to(v_sign, v_pct, LV_ALIGN_OUT_RIGHT_BOTTOM, 0, -(inter_sb_136.base_line - inter_sb_52.base_line));
    bool low = b.state == ST_LOWBATT;
    set_text(v_state, !b.online ? "Body offline" : b.state == ST_UPDATE ? "Updating" : low ? "Low battery" : "On battery");
    lv_obj_set_style_text_color(v_state, C(!b.online || low ? TH.caution : TH.ok), 0);
    const char *t[3] = {"No sensor yet", "Not built yet", !b.online ? "Offline" : b.state == ST_STOPPED ? "Stopped" : "Link OK"};
    for (int i = 0; i < 3; i++) {
        bool live = i == 2 && b.online;
        set_text(v_val[i], t[i]);
        lv_obj_set_style_text_color(v_val[i], C(live ? TH.eye : TH.muted), 0);
        lv_obj_align(v_val[i], LV_ALIGN_TOP_RIGHT, -24, 64 * i + 32 - inter_20.line_height / 2);
        lv_obj_set_style_bg_opa(v_dot[i], live ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_color(v_dot[i], C(b.state == ST_STOPPED ? TH.caution : TH.ok), 0);
        lv_obj_align_to(v_dot[i], v_val[i], LV_ALIGN_OUT_LEFT_MID, -10, 0);
    }
}
// Status and Theme share one page: two tabs at the top (tap, or swipe sideways)
#define TAB_H 78
#define TAB_X 112
static void tabs(int on)
{
    static const char *T[2] = {"Status", "Theme"};
    for (int i = 0; i < 2; i++) {
        int x = 28 + (i ? 96 : 0);
        lv_obj_t *l = label(sheet, x, 24, T[i], &inter_sb_22, i == on ? TH.eye : TH.muted, 0);
        lv_obj_update_layout(l);
        if (i == on) box(sheet, x, 54, lv_obj_get_width(l), 3, 1, TH.accent);
    }
}
static void open_theme(void)
{
    static const char *T[THEME_N] = {"appy", "appy mono", "fifi", "fifi black", "System"};
    new_sheet(S_THEME, FACE_STATUS);
    tabs(1);
    for (int i = 0; i < THEME_N; i++) {             // every tile in its own colours
        theme_t t;
        bool on = !strcmp(theme_at(i, &t), theme_name());
        lv_obj_t *b = box(sheet, 16 + 228 * (i % 2), 136 + 112 * (i / 2), 220, 104, 16, t.bg);
        lv_obj_set_style_border_width(b, on ? 4 : 2, 0);
        lv_obj_set_style_border_color(b, C(on ? TH.accent : TH.surface), 0);
        // children are placed inside the border: take it off again
        int o = on ? 4 : 2;
        for (int k = 0; k < 2; k++) box(b, 22 + 26 * k - o, 20 - o, 20, 30, LV_RADIUS_CIRCLE, t.eye);
        box(b, 160 - o, 28 - o, 14, 14, 7, t.accent);
        box(b, 182 - o, 28 - o, 14, 14, 7, t.caution);
        label(b, 22 - o, 64 - o, T[i], &inter_sb_20, t.eye, 0);
        set_btn(i, b, t.bg);
    }
}
static void pick_theme(const char *name)
{
    if (!theme_set(name)) return;
    store_theme_save(name);
    face_redraw();
}
static void open_status(void)
{
    static const char *T[3] = {"Bottle", "Lift", "Safety"};
    new_sheet(S_STATUS, FACE_STATUS);
    tabs(0);
    v_pct = label(sheet, 24, 146 - inter_sb_136.line_height / 2, "", &inter_sb_136, TH.eye, -5);
    v_sign = label(sheet, 0, 0, "%", &inter_sb_52, TH.muted, 0);
    v_state = label(sheet, 30, 214, "", &inter_sb_20, TH.ok, 0);
    lv_obj_t *c = box(sheet, 16, 268, 448, 194, 16, TH.surface);
    for (int i = 0; i < 3; i++) {
        if (i) lv_obj_set_style_bg_opa(box(c, 0, 64 * i, 448, 1, 0, 0xFFFFFF), 15, 0);
        label(c, 24, 64 * i + 32 - inter_20.line_height / 2, T[i], &inter_20, TH.muted, 0);
        v_val[i] = label(c, 0, 0, "", &inter_20, TH.eye, 0);
        v_dot[i] = box(c, 0, 0, 10, 10, 5, TH.ok);
    }
    fill_status();
}

static void fill_debug(void)
{
    static const char *ST[] = {"boot", "idle", "gesture", "route", "docked", "stopped", "low battery", "updater"};
    body_t b = link_body();
    char s[8][40];
    snprintf(s[0], 40, b.online ? "%d.%02d V" : "\xE2\x80\x93", b.mv / 1000, b.mv % 1000 / 10);
    snprintf(s[1], 40, "%s", b.online ? ST[b.state & 7] : "offline");
    snprintf(s[2], 40, "not sent yet");
    snprintf(s[3], 40, "%u ok \xC2\xB7 %u errors", b.ok, b.bad);
    snprintf(s[4], 40, "%d down \xC2\xB7 %u errors", touch_fingers(), touch_errors());
    snprintf(s[5], 40, "%u KB free", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    snprintf(s[6], 40, "%lld min", (long long)(now_ms() / 60000));
    char h[9] = "";
    esp_app_get_elf_sha256(h, sizeof h);
    snprintf(s[7], 40, "%s", h);
    for (int i = 0; i < 8; i++) {
        set_text(v_dbg[i], s[i]);
        lv_obj_set_style_text_color(v_dbg[i], C(i == 1 ? (b.online ? TH.ok : TH.caution) : i == 2 ? TH.caution : TH.eye), 0);
    }
}
static void open_debug(void)
{
    static const char *T[8] = {"vbat", "body", "motion", "i2c", "touch", "memory", "up", "version"};
    new_sheet(S_DEBUG, FACE_NONE);
    brand("debug");
    lv_obj_align(label(sheet, 0, 0, "I2C 20 Hz", &inter_15, TH.muted, 0), LV_ALIGN_TOP_RIGHT, -28, 31);
    for (int i = 0; i < 8; i++) {
        label(sheet, 28, 84 + 35 * i, T[i], &mono_17, TH.muted, 0);
        v_dbg[i] = label(sheet, 124, 84 + 35 * i, "", &mono_17, TH.eye, 0);
    }
    label(sheet, 28, 437, "Hold three fingers to close", &inter_15, TH.muted, 0);
    fill_debug();
}

// ---- a trip, on her face only ----
typedef struct { face_t f; int ms; } step_t;
static step_t trip[10];
static int trip_n, trip_i;
static int64_t step_t0, paused;
static bool trip_left, tour;
static void badge_show(bool on) { if (on) lv_obj_remove_flag(badge, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN); }
static void trip_end(void) { trip_n = 0; paused = 0; tour = false; badge_show(false); face_set(FACE_IDLE); }
static void trip_begin(const step_t *s, int n)
{
    close_sheet();
    memcpy(trip, s, n * sizeof *s);
    trip_n = n; trip_i = 0; paused = 0; step_t0 = now_ms(); tour = false;
    lv_obj_set_style_text_color(lv_obj_get_child(badge, 0), C(TH.eye), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(badge, 1), C(TH.caution), 0);
    badge_show(true);
    face_set(trip[0].f);
}
static void go(bool left)
{
    trip_left = left;
    face_t t = left ? FACE_TURN_L : FACE_TURN_R;
    const step_t s[] = {{FACE_HAPPY, 1200}, {t, 900}, {FACE_DRIVING, 4000}, {FACE_EDGE, 2500}, {FACE_DRIVING, 1500}, {FACE_ARRIVED, 3200}, {FACE_DELIVERY, 0}};
    trip_begin(s, 7);
    ESP_LOGI(TAG, "demo trip");
}
static void go_home(void)
{
    const step_t s[] = {{trip_left ? FACE_TURN_R : FACE_TURN_L, 900}, {FACE_DRIVING, 4000}, {FACE_ASLEEP, 6000}};
    trip_begin(s, 3);
}
static void trip_tick(int64_t now)
{
    if (!trip_n) return;
    if (paused) { if (now - paused > 20000) trip_end(); return; }
    if (trip[trip_i].ms == 0 || now - step_t0 < trip[trip_i].ms) return;
    if (++trip_i >= trip_n) { trip_end(); return; }
    step_t0 = now;
    if (trip[trip_i].f == FACE_DELIVERY) { badge_show(false); trip_n = 0; face_set(FACE_IDLE); open_delivery(true); }
    else face_set(trip[trip_i].f);
}
static void start_tour(void)
{
    static const face_t F[] = {FACE_HAPPY, FACE_DRIVING, FACE_TURN_L, FACE_TURN_R, FACE_EDGE, FACE_LIFT, FACE_ARRIVED, FACE_LOVE, FACE_STARTLED, FACE_LOW};
    step_t s[10];
    for (int i = 0; i < 10; i++) s[i] = (step_t){F[i], 3500};
    trip_begin(s, 10);
    tour = true;
}

// ---- touch ----
static void delivery_choice(int i) { close_sheet(); if (i == 0) face_play(FACE_LOVE, 2400); else go_home(); }
static void on_tap(lv_point_t p, bool twice)
{
    int h = hit(p);
    if (open_ == S_MENU) { if (h >= 0) go(PLACE[h].left); else if (p.y < 140) close_sheet(); return; }
    if (open_ == S_DELIVERY) { if (h >= 0) delivery_choice(h); return; }
    if ((open_ == S_STATUS || open_ == S_THEME) && p.y < TAB_H && p.x < 320) {
        if (p.x < TAB_X) { if (open_ != S_STATUS) open_status(); }
        else if (open_ != S_THEME) open_theme();
        return;
    }
    if (open_ == S_THEME && h >= 0) { theme_t t; pick_theme(theme_at(h, &t)); open_theme(); return; }
    if (open_ != S_NONE) return;
    if (twice) { open_menu(); return; }
    face_play(p.x < 240 ? FACE_BOOP_L : FACE_BOOP_R, 420);
    link_send(CMD_TAP, 0);
}
static void on_touch(lv_event_t *e)
{
    static int64_t t0, last_tap;
    static lv_point_t p0;
    static bool eaten;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int64_t now = now_ms();
    touched = now;
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        t0 = now; p0 = p; eaten = false;
        if (trip_n && !tour) {                      // any touch while moving: she stops and looks at you, again = carry on
            eaten = true;
            if (paused) { step_t0 += now - paused; paused = 0; face_set(trip[trip_i].f); }
            else { paused = now; face_set(FACE_IDLE); }
            break;
        }
        if (trip_n) { trip_end(); eaten = true; break; }
        press(hit(p));
        /* fall through */
    case LV_EVENT_PRESSING:
        if (eaten) break;
        if (touch_fingers() >= 3) { press(-1); break; }
        if (hit(p) != hit(p0)) press(-1);
        if (open_ == S_NONE && now - t0 > 120) face_look((p.x - 240) / 240.0f, (p.y - 240) / 240.0f);
        break;
    case LV_EVENT_RELEASED: {
        face_look_auto();
        press(-1);
        int dx = p.x - p0.x, dy = p.y - p0.y, ax = LV_ABS(dx), ay = LV_ABS(dy);
        if (eaten || now - t0 > 900) break;
        if (ax + ay < 30 && now - t0 < 450) {
            bool twice = now - last_tap < 380;
            last_tap = twice ? 0 : now;
            on_tap(p, twice);
        } else if (ay > 80 && ay > ax * 3 / 2) {
            if (dy < 0 && open_ == S_NONE) open_status();
            else if (dy > 0 && (open_ == S_STATUS || open_ == S_THEME || open_ == S_MENU)) close_sheet();
        } else if (ax > 100 && ax > ay * 3 / 2) {
            if (open_ == S_NONE) go(dx < 0);
            else if (open_ == S_STATUS && dx < 0) open_theme();
            else if (open_ == S_THEME && dx > 0) open_status();
        }
        break; }
    default: break;
    }
}
// follows the body, the clock and three fingers
static void tick(lv_timer_t *t)
{
    static uint8_t last = 255;
    static int64_t three;
    static bool held;
    static int n;
    int64_t now = now_ms();
    body_t b = link_body();
    uint8_t st = b.online ? b.state : 254;
    if (st != last && !trip_n) {
        if (st == ST_STOPPED) face_play(FACE_STARTLED, 1600);
        face_set(st == ST_ROUTE ? FACE_DRIVING : st == ST_GESTURE ? FACE_HAPPY : st == ST_LOWBATT ? FACE_LOW :
                 st == ST_DOCKED || st == ST_UPDATE ? FACE_ASLEEP : FACE_IDLE);
        if (last != 255 && (st == ST_ROUTE || st == ST_STOPPED || st == ST_LOWBATT)) { touched = now; if (open_ != S_NONE) close_sheet(); }
        last = st;
    }
    face_battery(b.online && b.mv > 3000 ? percent(b.mv) : -1);
    trip_tick(now);

    if (touch_fingers() >= 3) {
        if (!three) three = now;
        if (now - three > 2000 && !held) { held = true; touched = now; if (open_ == S_DEBUG) close_sheet(); else { trip_end(); open_debug(); } }
    } else { three = 0; held = false; }

    if (open_ == S_DELIVERY) {
        int left = (int)((deliver_end - now + 999) / 1000);
        char s[8];
        snprintf(s, sizeof s, "0:%02d", LV_CLAMP(0, left, 59));
        set_text(v_time, s);
        static const lv_area_t R[4] = {{0, 0, 479, 11}, {468, 0, 479, 479}, {0, 468, 479, 479}, {0, 0, 11, 479}};
        int side = LV_CLAMP(0, (int)((deliver_end - now) * 4 / DELIVER_MS), 3);
        lv_obj_invalidate_area(v_ring, &R[side]);
        if (side < 3) lv_obj_invalidate_area(v_ring, &R[side + 1]);
        if (now > deliver_end) delivery_choice(1);
    } else if (open_ == S_MENU && now - LV_MAX(opened, touched) > 20000) close_sheet();
    if (++n % 8 == 0) { if (open_ == S_STATUS) fill_status(); else if (open_ == S_DEBUG) fill_debug(); }

    bool busy = trip_n || open_ == S_DELIVERY || open_ == S_DEBUG || st == ST_ROUTE || st == ST_GESTURE;
    if (busy) touched = now;
    touch_backlight(now - touched > 60000 ? 30 : 100);
}

void screens_create(lv_obj_t *scr)
{
    root = scr;
    touched = now_ms();
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, on_touch, LV_EVENT_ALL, NULL);
    badge = box(scr, 28, 16, 120, 34, 0, TH.bg);
    lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
    label(badge, 0, 8, "fifi", &inter_sb_22, TH.eye, 0);
    label(badge, 46, 11, "demo", &inter_20, TH.caution, 0);
    badge_show(false);
    lv_timer_create(tick, 60, NULL);
}
bool screens_command(const char *c)
{
    touched = now_ms();
    int f = face_find(c);
    if (!strncmp(c, "theme ", 6)) {
        theme_t t;
        int i = 0;
        while (i < THEME_N && strcmp(c + 6, theme_at(i, &t))) i++;
        if (i == THEME_N) return false;
        trip_end(); close_sheet(); pick_theme(c + 6);
        return true;
    }
    if (f >= 0) { trip_end(); close_sheet(); face_set(f); return true; }
    if (!strcmp(c, "auto") || !strcmp(c, "close")) { trip_end(); close_sheet(); }
    else if (!strcmp(c, "tour")) start_tour();
    else if (!strcmp(c, "trip")) go(true);
    else if (!strcmp(c, "menu")) { trip_end(); open_menu(); }
    else if (!strcmp(c, "status")) { trip_end(); open_status(); }
    else if (!strcmp(c, "themes")) { trip_end(); open_theme(); }
    else if (!strcmp(c, "delivery")) { trip_end(); open_delivery(true); }
    else if (!strcmp(c, "debug")) { trip_end(); open_debug(); }
    else return false;
    return true;
}
