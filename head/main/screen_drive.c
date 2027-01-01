// The Drive screen: tap an arrow, hands off, she drives a step. step.c drives it and ends it; here is what may start one: never
// under a finger, and only 1 s after the last one was gone.
#include "sheets.h"
#include <stdio.h>
#include "esp_timer.h"
#include "link.h"
#include "map.h"
#include "net.h"
#include "step.h"
#include "touch.h"

LV_FONT_DECLARE(inter_sb_96)
LV_FONT_DECLARE(inter_20)

#define WAIT 1000           // ms without a finger before she goes
#define LATE 400            // ms after a step: a touch now was still meant to stop her
#define OURS 3000           // ms after a step: the DRIVE she's in is that step's. The Pico stays in it for 1.5 s, standing
#define UNTOUCHED 120000

enum { CROSS = 4 };         // buttons 0-3: the arrows
static const struct { int16_t x, y; int8_t px, py; uint8_t dir, by; int16_t most; const char *enough; } A[4] = {     // px, py: where it points
    {180, 132, 0, -1, STEP_FWD, 10, 50, "50 cm is the most"},
    {180, 332, 0, 1, STEP_BACK, 10, 20, "20 cm is the most, she can't see behind her"},
    {16, 232, -1, 0, STEP_RIGHT, 45, 180, "180\xC2\xB0 is the most"},         // left and right as you see them, standing in front of her
    {344, 232, 1, 0, STEP_LEFT, 45, 180, "180\xC2\xB0 is the most"},
};
static const char *const UPDATE = NOT_NOW, *const START = "Tap, then hands off", *const NO_BODY = "Her body doesn't answer", *const NO_TOUCH = "My screen doesn't feel touches",
    *const NOT_ON = "She didn't go on. Try again";

static lv_obj_t *v_btn[5], *v_num, *v_unit, *v_line;
static int arrow, sum;      // cm or degrees, 0 = nothing tapped. Stays while she drives it
static unsigned stops;      // step_stops() as last seen: one more (a phone's Stop) and what's tapped is over
static bool going;          // the step is on, as far as this screen has seen
static bool dim;            // the arrows, as drawn
static const char *note;    // the line while nothing else is to be said
static int64_t last;        // ms: a finger was here
static bool finger;         // there was one since the last tick, however short: the second starts when it's gone
static bool many;           // more than one finger since it landed: somebody takes hold of her
static int64_t ended = -OURS;       // ms: the last step was over
static int64_t landed;      // ms: the last finger
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static void draw_mark(lv_event_t *e)        // an arrow's head, or the cross
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    float x = (a.x1 + a.x2) / 2.0f, y = (a.y1 + a.y2) / 2.0f;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = dim && i != CROSS ? lv_color_mix(lv_color_hex(TH.on_surface), lv_color_hex(TH.surface), 60) : lv_color_hex(TH.on_surface);
    d.width = i == CROSS ? 5 : 7;
    d.round_start = d.round_end = 1;
    for (int k = -1; k <= 1; k += 2) {
        if (i == CROSS) { d.p1.x = x - 11; d.p1.y = y - 11 * k; d.p2.x = x + 11; d.p2.y = y + 11 * k; }
        else {
            int px = A[i].px, py = A[i].py;
            d.p1.x = x + 10 * px; d.p1.y = y + 10 * py;
            d.p2.x = x - 10 * px + 20 * k * py; d.p2.y = y - 10 * py + 20 * k * px;
        }
        lv_draw_line(lv_event_get_layer(e), &d);
    }
}
static bool low(void) { body_t b = link_body(); return b.online && b.state == ST_LOWBATT; }
// something moves her or is about to, other than the end of our own step
static bool others(body_t b, int64_t now)
{
    bool ours = b.state == ST_DRIVE && !b.starting && now - ended < OURS;
    return (link_moving(b) && !ours) || map_info().nav == NAV_GOING;
}
static void show(void)
{
    bool moves = going || others(link_body(), now_ms());
    step_soon(sum && !going);
    set_text(v_line, moves ? "Touch her to stop" : !sum ? note : note == START ? "Hands off" : note);
    char s[8] = "";
    if (sum) snprintf(s, sizeof s, "%d", sum);
    bool turn = A[arrow].px;
    set_text(v_num, s);
    set_text(v_unit, !sum ? "" : turn ? "\xC2\xB0" : "cm");
    if (sum) {              // the two in the middle, cm on the number's line, the degree sign at its top
        lv_obj_update_layout(v_num);
        lv_obj_update_layout(v_unit);
        int w = lv_obj_get_width(v_num) + (turn ? 2 : 6), x = 240 - (w + lv_obj_get_width(v_unit)) / 2, y = 280 - inter_sb_96.line_height / 2;
        lv_obj_set_pos(v_num, x, y);
        lv_obj_set_pos(v_unit, x + w, turn ? y - 2 : y + inter_sb_96.line_height - inter_sb_96.base_line - inter_20.line_height + inter_20.base_line);
    }
    if (moves != dim) {
        dim = moves;
        for (int i = 0; i < 4; i++) lv_obj_invalidate(v_btn[i]);
    }
}
static void follow(int64_t now)             // is the step over?
{
    step_t s = step_info();
    if (!going || s.what == STEP_ON) return;
    going = false;
    ended = now;
    sum = 0;
    note = s.what == STEP_TOUCHED ? "Stopped" : s.what == STEP_BLOCKED ? why_text(s.why) : s.what == STEP_LOST ? s.why ? NO_TOUCH : link_body().online ? NOT_ON : NO_BODY : START;
}
static bool stopped(void)                   // before it set off
{
    unsigned n = step_stops();
    bool gone = sum && !going && n != stops;
    stops = n;
    if (gone) { sum = 0; note = "Stopped"; }
    return gone;
}
static void set_off(void)
{
    if (step_go(A[arrow].dir, sum * (A[arrow].px ? 1 : 10), stops)) { going = true; return; }
    if (stopped()) return;      // just now
    sum = 0;
    note = !link_body().online ? NO_BODY : low() ? why_text(6) : net_updating() ? UPDATE : !touch_alive() ? NO_TOUCH : "She's busy. Try again";
}

static void drive_tap(int i, lv_point_t p)
{
    (void)p;
    last = now_ms();
    many |= touch_fingers() > 1;            // (there and gone between two ticks)
    if (many) return;
    if (i == CROSS) {
        if (!sum) { sheet_close(); return; }
        sum = 0;
        note = START;
    } else if (i >= 0 && low()) {
        sum = 0;
        note = why_text(6);
    } else if (i >= 0 && net_updating()) {
        sum = 0;
        note = UPDATE;
    } else if (i >= 0) {
        if (i != arrow) sum = 0;
        stopped();
        if (landed <= step_stopped()) { show(); return; }       // that one is over too
        arrow = i;
        bool more = sum + A[i].by <= A[i].most;
        if (more) sum += A[i].by;
        note = more ? START : A[i].enough;
    }
    show();
}
static bool drive_touch(void)
{
    int64_t now = last = now_ms();
    landed = touch_at();
    finger = true;
    many = touch_fingers() > 1;
    if (step_info().what == STEP_ON) {      // first of all
        step_stop();
        touch_pause();
        follow(now);
        show();
        return true;
    }
    follow(now);
    body_t b = link_body();
    bool late = landed - ended < LATE;
    // (the speed may be an old one while she says "fi?": then a tap is taken for one more stop)
    if (others(b, now) || (link_moving(b) && (b.speed || link_steer()))) return false;      // the frame stops her
    // the Pico still listens to sticks that are let go: the frame would take that for driving and this finger for a stop. Nothing goes
    // to her: it'd take the place of why she stopped, and she hears no knocks there
    if (link_moving(b)) { if (!late) touch_taps(); return true; }
    if (landed - ended >= OURS) return false;       // she stands: a tap as on any screen
    link_send(CMD_TOUCH, 0);
    if (!late) touch_taps();
    return true;
}
static void drive_tick(void)
{
    int64_t now = now_ms();
    follow(now);
    if (!going && others(link_body(), now)) sum = 0;
    stopped();
    if (sum && !going && net_updating()) { sum = 0; note = UPDATE; }
    if (note == UPDATE && !net_updating()) note = START;
    if (note == NOT_ON && !link_body().online) note = NO_BODY;      // it was her body: known only now
    int n = touch_fingers();
    many |= n > 1;
    if (n || finger) last = now;
    finger = n;
    if (sum && !going && now - last >= WAIT) set_off();
    if (now - last > UNTOUCHED) { sheet_close(); return; }
    show();
}
static void drive_closed(void)
{
    step_stop();
    step_hold(false);
    if (going) ended = now_ms();
    going = false;
    sum = 0;
    step_soon(false);
}
static void page(void)                      // also when TH has changed: what's tapped, on and said stays as it is
{
    lv_obj_t *s = sheet_new(&SCREEN_DRIVE, FACE_MENU);
    for (int i = 0; i < 5; i++) {
        v_btn[i] = i == CROSS ? box(s, 16, 16, 72, 72, 16, TH.surface) : box(s, A[i].x, A[i].y, 120, 96, 16, TH.surface);
        lv_obj_add_event_cb(v_btn[i], draw_mark, LV_EVENT_DRAW_MAIN_END, (void *)(intptr_t)i);
        set_btn(i, v_btn[i], TH.surface);
    }
    v_num = label(s, 0, 0, "", &inter_sb_96, TH.on_bg, -4);
    v_unit = label(s, 0, 0, "", &inter_20, TH.muted, 0);
    v_line = label(s, 0, 0, "", &inter_20, TH.muted, 0);
    lv_obj_set_width(v_line, 448);
    lv_obj_set_style_text_align(v_line, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(v_line, LV_ALIGN_CENTER, 0, 454 - 240);            // stays there with two lines
    show();
}
static void drive_open(void)
{
    map_blind(false);
    step_hold(true);
    if (others(link_body(), now_ms())) { map_stop(); link_send(CMD_STOP, 0); }      // a phone sent her off while the finger was on the menu
    going = dim = finger = many = false;
    sum = 0;
    note = low() ? why_text(6) : START;
    last = now_ms();
    page();
}
const screen_t SCREEN_DRIVE = {drive_open, drive_tap, drive_tick, drive_closed, drive_touch, page};
