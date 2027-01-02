#include "screens.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "battery.h"
#include "face.h"
#include "link.h"
#include "map.h"
#include "mapview.h"               // name_plain()
#include "net.h"
#include "settings.h"
#include "sheets.h"
#include "themes.h"
#include "touch.h"
#include "wifi.h"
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

typedef enum { S_NONE, S_MENU, S_STATUS, S_SETTINGS, S_THEME, S_BUBBLE, S_DELIVERY, S_DEBUG, S_SCREEN } sheet_t;    // S_SCREEN: one of sheets.h, kept in its own file
static const struct { const char *name, *note; uint8_t route; } PLACE[] = {{"Keyboard route", "from her corner", 1}};    // CMD_GO number
#define PLACES (int)(sizeof PLACE / sizeof PLACE[0])
static const struct { const char *name; const screen_t *s; } NEW[] = {{"Drive", &SCREEN_DRIVE}, {"Send her", &SCREEN_SEND}};
#define SCREENS (int)(sizeof NEW / sizeof NEW[0])

static lv_obj_t *root, *sheet, *badge;
static sheet_t open_;
static const screen_t *screen;                      // which one, while open_ == S_SCREEN
static bool eaten;                                  // the finger down now has done its job: no tap, swipe or slide from it
static bool taps;                                   // dealt with by the screen's touch(), but a tap of it counts
static bool two_ok;                                 // the finger down came onto her bare face, with nothing else to do: a second one may open what's in her
static bool two;                                    // it did get a second one
static int64_t two_since;                           // both down since, 0 = not
static int64_t tap_at;                              // one tap so far: it goes to the body when no second one follows. Not when a hand does, or much later
static int64_t opened, touched;
static int64_t arrived;                             // when `screen` took over, or its page: drawing itself anew doesn't count
static bool same;                                   // what gets made is the page that's there, in other colours
static bool unseen;                                 // another page, not drawn yet,
static int64_t seen;                                // or drawn since: a finger from before that was aimed at something else
static bool moved;                                  // she did, as last looked,
static int64_t stood;                               // and stands since: a finger from before that was meant to stop her
static bool asleep;                         // left alone for as long as the settings say: sleeping face, lowest brightness. A touch or any move wakes her
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static lv_color_t C(uint32_t c) { return lv_color_hex(c); }

// ---- building blocks ----
lv_obj_t *label(lv_obj_t *p, int x, int y, const char *s, const lv_font_t *f, uint32_t c, int space)
{
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_text(l, s);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(c), 0);
    lv_obj_set_style_text_letter_space(l, space, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}
lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, int r, uint32_t c)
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
lv_obj_t *cut(lv_obj_t *l, int w)                   // one line, "..." when it's longer
{
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(l, w, lv_obj_get_style_text_font(l, 0)->line_height);
    return l;
}
// a touch target: the screen's own handler finds it by position
static struct { lv_obj_t *o; uint32_t c; } btn[NBTN];
void set_btn(int i, lv_obj_t *o, uint32_t c) { btn[i].o = o; btn[i].c = c; }
int hit(lv_point_t p)
{
    for (int i = 0; i < NBTN; i++) {
        if (!btn[i].o) continue;
        lv_area_t a;
        lv_obj_get_coords(btn[i].o, &a);
        if (p.x >= a.x1 && p.x <= a.x2 && p.y >= a.y1 && p.y <= a.y2) return i;
    }
    return -1;
}
static lv_color_t pressed(lv_color_t c) { return lv_color_mix(C(TH.muted_s), c, 90); }
static void switch_held(int i);                     // the menu's switch: its track lights, not the place a thumb can hit
static void press(int i)                            // -1 = none
{
    for (int k = 0; k < NBTN; k++)
        if (btn[k].o) lv_obj_set_style_bg_color(btn[k].o, k == i ? pressed(C(btn[k].c)) : C(btn[k].c), 0);
    switch_held(i);
}
static void brand(const char *tag)
{
    label(sheet, 28, 24, "fifi", &inter_sb_22, TH.on_bg, 0);
    if (tag) label(sheet, 74, 27, tag, &inter_20, theme_word(TH.caution, TH.bg), 0);
}
static void version(int y)                          // small, on the right: from the git tags, see version.sh
{
    lv_obj_t *v = label(sheet, 0, 0, esp_app_get_description()->version, &inter_20, TH.muted, 0);
    if (!TH.own) lv_obj_set_style_text_opa(v, LV_OPA_60, 0);      // the owner's own colours may be just readable as they are
    lv_obj_align(v, LV_ALIGN_TOP_RIGHT, -28, y);
}

// ---- the sheets ----
static lv_obj_t *v_time, *v_ring, *v_pct, *v_sign, *v_state, *v_val[3], *v_dot[3], *v_dbg[8];
static int64_t deliver_end;
#define DELIVER_MS 30000

void sheet_close(void)
{
    const screen_t *was = open_ == S_SCREEN ? screen : NULL;
    if (sheet && !same) unseen = true;
    if (sheet) lv_obj_delete(sheet);
    sheet = NULL;
    memset(btn, 0, sizeof btn);
    open_ = S_NONE;
    face_place(FACE_IDLE);
    if (was) eaten = true;                          // a finger still down was the screen's: nothing of it for her face
    if (was && was->closed) was->closed();
}
static void new_sheet(sheet_t s, face_t eyes)
{
    sheet_close();
    open_ = s;
    opened = now_ms();
    if (!same) unseen = true;
    face_place(eyes);
    sheet = box(root, 0, 0, 480, 480, 0, TH.bg);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_TRANSP, 0);
}
const char *why_text(uint8_t why)                   // WHY in web/page.html: the same words
{
    static const char *T[] = {"", "The desk ends under her left corner", "The desk ends under her right corner", "Something's in front of her",
        "Her wheels are stuck", "She's been lifted or isn't standing level", "Her battery is low", "One of her sensors isn't answering",
        "You touched her", "Stopped from the phone", "", "Something went wrong", "She's stuck at an edge. Pull her back a little",
        "Something's at her left corner", "Something's at her right corner",
        "Her left corner sensor reads oddly. Is she at an edge, or has it moved?",
        "Her right corner sensor reads oddly. Is she at an edge, or has it moved?",
        "She couldn't get into the dock. Is it in its place, and nothing in front of it?"};
    return why < sizeof T / sizeof T[0] ? T[why] : "";
}
// a switch, 70 x 42. Off is the normal state: a neutral knob, no warning colour. grey: it can't be switched on now.
// In an own theme track and knob are as far apart from what they're on as words
typedef struct { lv_obj_t *track, *knob; } switch_t;
static switch_t new_switch(lv_obj_t *row, int y)
{
    lv_obj_t *t = box(row, 354, y, 70, 42, 21, TH.surface);
    return (switch_t){t, box(t, 4, 4, 34, 34, 17, TH.bg)};
}
static void paint_switch(switch_t s, bool on, bool grey, bool held)
{
    uint32_t ok = theme_word(TH.ok, TH.surface);
    lv_color_t c = on ? C(ok) : TH.own ? C(TH.muted_s) : lv_color_mix(C(TH.muted), C(TH.surface), 55);
    lv_obj_set_style_bg_color(s.track, held ? pressed(c) : c, 0);
    lv_obj_set_x(s.knob, on ? 32 : 4);
    lv_obj_set_style_bg_color(s.knob, C(on ? theme_word(TH.bg, ok) : grey ? TH.own ? TH.surface : TH.muted : theme_word(TH.eye, TH.own ? TH.muted_s : TH.surface)), 0);
}
// the menu's last row: her hotspot's switch, as on the phone page, and what goes with it
#define B_SWITCH (SCREENS + PLACES)                 // before the row: its part of it wins in hit()
#define B_SPOT (B_SWITCH + 1)
static lv_obj_t *v_spot, *v_note, *v_place;              // v_place: what the keyboard route's row says beside its name
static switch_t v_switch;
static int64_t lost_since;                          // looking for the home WiFi since, 0 = not
static bool sw_held;                                // a finger on the switch
static bool spot_on(void) { wifi_what w = wifi_state().what; return w == W_SPOT_START || w == W_SPOT; }
static void paint_spot(void) { bool on = spot_on(); paint_switch(v_switch, on, !on && !wifi_hotspot_ok(), sw_held); }
static void switch_held(int i)
{
    if (open_ != S_MENU) return;
    sw_held = i == B_SWITCH;
    paint_spot();
}
static void fill_spot(void)
{
    bool on = spot_on(), grey = !on && !wifi_hotspot_ok(), lost = !on && lost_since && now_ms() - lost_since > 15000;
    set_text(v_note, on ? "On" : grey ? "After the update" : lost ? "No WiFi" : "");
    lv_obj_set_style_text_color(v_note, C(lost && !grey ? theme_word(TH.caution, TH.surface) : TH.muted_s), 0);
    paint_spot();
    set_btn(B_SPOT, on ? v_spot : NULL, TH.surface);      // off: the row does nothing
}
static void spot_row(int y)
{
    v_spot = box(sheet, 16, y, 448, 76, 16, TH.surface);
    lv_obj_align(label(v_spot, 0, 0, "Hotspot", &inter_sb_30, TH.on_surface, -1), LV_ALIGN_LEFT_MID, 28, 0);
    v_note = label(v_spot, 0, 0, "", &inter_20, TH.muted_s, 0);
    lv_obj_align(v_note, LV_ALIGN_RIGHT_MID, -110, 0);
    v_switch = new_switch(v_spot, 17);
    lv_obj_t *t = box(v_spot, 318, 0, 130, 76, 0, TH.surface);      // what a thumb can hit
    lv_obj_set_style_bg_opa(t, LV_OPA_TRANSP, 0);
    set_btn(B_SWITCH, t, TH.surface);
    sw_held = false;
    fill_spot();
}
static void flip_spot(void)
{
    if (spot_on()) { wifi_hotspot(false); fill_spot(); }
    else if (wifi_hotspot_ok()) { wifi_hotspot(true); SCREEN_HOTSPOT.open(); }      // on: straight to the code that joins
}
static void open_menu(void)
{
    new_sheet(S_MENU, FACE_MENU);
    brand(NULL);
    version(27);
    for (int i = 0; i < SCREENS + PLACES; i++) {    // the new screens first, then the fixed routes
        lv_obj_t *b = box(sheet, 16, 140 + 84 * i, 448, 76, 16, TH.surface);
        lv_obj_align(label(b, 0, 0, i < SCREENS ? NEW[i].name : PLACE[i - SCREENS].name, &inter_sb_30, TH.on_surface, -1), LV_ALIGN_LEFT_MID, 28, 0);
        set_btn(i, b, TH.surface);
        if (i < SCREENS) continue;
        v_place = label(b, 0, 0, PLACE[i - SCREENS].note, &inter_20, TH.muted_s, 0);
        lv_obj_set_style_text_align(v_place, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(v_place, LV_ALIGN_RIGHT_MID, -28, 0);
    }
    spot_row(140 + 84 * (SCREENS + PLACES));
}

// ---- double-tap while the Pico is dead: she asks nicely ----
#define BUBBLE_MS 5000
static int bubble_s;                                // size, 256 = full
static void bubble_draw(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    float k = bubble_s / 256.0f, cx = 240, by = 178;    // grows out of the tail's tip
    if (k < 0.05f) return;
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = C(TH.on_bg);
    r.radius = (int)(44 * k);
    lv_area_t a = {(int)(cx - 160 * k), (int)(by - 146 * k), (int)(cx + 160 * k), (int)(by - 30 * k)};
    lv_draw_rect(l, &r, &a);
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.color = C(TH.on_bg);
    t.p[0].x = cx - 34 * k; t.p[0].y = by - 32 * k;
    t.p[1].x = cx + 6 * k;  t.p[1].y = by - 32 * k;
    t.p[2].x = cx;          t.p[2].y = by;
    lv_draw_triangle(l, &t);
    if (k < 0.9f) return;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &inter_sb_30; d.color = C(TH.bg); d.align = LV_TEXT_ALIGN_CENTER; d.letter_space = -1;
    d.text = "don\xE2\x80\x99t forget to\nfi-fi-fix me";
    int h = 2 * inter_sb_30.line_height, m = (a.y1 + a.y2) / 2;
    lv_area_t b = {a.x1, m - h / 2, a.x2, m - h / 2 + h};
    lv_draw_label(l, &d, &b);
}
static void bubble_grow(void *o, int32_t v) { bubble_s = v; lv_obj_invalidate(o); }
static void open_bubble(void)
{
    new_sheet(S_BUBBLE, FACE_IDLE);
    lv_obj_t *o = box(sheet, 0, 0, 480, 186, 0, TH.bg);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(o, bubble_draw, LV_EVENT_DRAW_MAIN, NULL);
    bubble_s = 0;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, bubble_grow);
    lv_anim_set_values(&a, 0, 256);
    lv_anim_set_duration(&a, 260);
    lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
    lv_anim_start(&a);
    face_play(FACE_HAPPY, BUBBLE_MS);
}
static void close_bubble(void) { sheet_close(); face_play(FACE_IDLE, 0); }

static void ring_draw(lv_event_t *e)                // time left, clockwise from the top left corner
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = 0; d.radius = 12; d.border_width = 6; d.border_color = TH.own ? lv_color_mix(C(TH.on_bg), C(TH.bg), LV_OPA_30) : C(TH.surface);
    lv_area_t all = {4, 4, 475, 475}, was = l->_clip_area, c;
    lv_draw_rect(l, &d, &all);
    d.border_color = C(TH.on_bg);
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
    v_time = label(sheet, 0, 0, "0:30", &inter_sb_96, TH.on_bg, -4);
    lv_obj_align(v_time, LV_ALIGN_TOP_MID, 0, 188 - inter_sb_96.line_height / 2);
    lv_obj_align(label(sheet, 0, 0, "Your bottle's here. Then she heads home.", &inter_20, TH.muted, 0), LV_ALIGN_TOP_MID, 0, 256);
    static const char *T[2] = {"Stay", "Send back"};
    for (int i = 0; i < 2; i++) {
        uint32_t c = i ? TH.primary : TH.surface;
        lv_obj_t *b = box(sheet, 28 + 218 * i, 340, 206, 104, 52, c);
        lv_obj_center(label(b, 0, 0, T[i], &inter_sb_26, i ? TH.on_primary : TH.on_surface, -1));
        set_btn(i, b, c);
    }
}

void set_text(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }
static void fill_status(void)
{
    body_t b = link_body();
    char s[16];
    bool on = b.online && b.mv > 3000;
    bool plugged = on && battery_charging();          // no number then: it'd be the charger's voltage
    snprintf(s, sizeof s, "%d", battery_percent());
    set_text(v_pct, on && !plugged ? s : "\xE2\x80\x93");
    lv_obj_set_style_text_opa(v_sign, on && !plugged ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_align_to(v_sign, v_pct, LV_ALIGN_OUT_RIGHT_BOTTOM, 0, -(inter_sb_136.base_line - inter_sb_52.base_line));
    bool low = b.state == ST_LOWBATT;
    set_text(v_state, !b.online ? "Body offline" : b.state == ST_UPDATE ? "Updating" : plugged ? "Charging" : low ? "Low battery" : "On battery");
    lv_obj_set_style_text_color(v_state, C(theme_word(!b.online || (low && !plugged) ? TH.caution : TH.ok, TH.bg)), 0);
    char in_her[200];
    load_line(in_her, sizeof in_her, &inter_20, 290);
    const char *t[3] = {in_her, "Not built yet", !b.online ? "Offline" : b.state == ST_STOPPED ? "Stopped" : "Link OK"};
    for (int i = 0; i < 3; i++) {
        bool live = i == 2 && b.online;
        set_text(v_val[i], t[i]);
        lv_obj_set_style_text_color(v_val[i], C(live || (i == 0 && strcmp(in_her, "Nothing")) ? TH.on_surface : TH.muted_s), 0);
        lv_obj_align(v_val[i], LV_ALIGN_TOP_RIGHT, -24, 64 * i + 32 - inter_20.line_height / 2);
        lv_obj_set_style_bg_opa(v_dot[i], live ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_color(v_dot[i], C(theme_word(b.state == ST_STOPPED ? TH.caution : TH.ok, TH.surface)), 0);
        lv_obj_align_to(v_dot[i], v_val[i], LV_ALIGN_OUT_LEFT_MID, -10, 0);
    }
}
// Status, Settings and Theme share one page: tabs at the top (tap, or swipe sideways)
#define TAB_H 78
static lv_obj_t *v_tab[3];
static void tabs(int on)
{
    static const char *T[3] = {"Status", "Settings", "Theme"};
    for (int i = 0, x = 28; i < 3; i++) {
        lv_obj_t *l = v_tab[i] = label(sheet, x, 24, T[i], &inter_sb_22, i == on ? TH.on_bg : TH.muted, 0);
        lv_obj_update_layout(l);
        if (i == on) box(sheet, x, 54, lv_obj_get_width(l), 3, 1, theme_word(TH.accent, TH.bg));
        x += lv_obj_get_width(l) + 24;
    }
}
static int tab_at(int x)                            // -1 = past the last one
{
    for (int i = 0; i < 3; i++) {
        lv_area_t a;
        lv_obj_get_coords(v_tab[i], &a);
        if (x <= a.x2 + (i < 2 ? 12 : 24)) return i;
    }
    return -1;
}
// Theme: six tiles a page, her own ones after the built-in five. Swipes go through the pages first, then to Settings
static int leaf, leaves;
static const char *t_id[6];                         // the tiles' themes
static const char *t_cur;                           // as drawn: the one in use,
static unsigned t_tv;                               // and the list
static void theme_page(void)
{
    new_sheet(S_THEME, FACE_STATUS);
    themes_state_t st = themes_state();
    // the list has changed under a finger: it was aimed at a tile that may be somewhere else now
    if (st.tv != t_tv && touch_fingers()) eaten = true;
    t_tv = st.tv; t_cur = st.id;
    leaves = (themes_count() + 5) / 6;
    leaf = LV_CLAMP(0, leaf, leaves - 1);
    tabs(2);
    for (int i = 0; i < 6; i++) {                   // every tile in its own colours
        theme_t t;
        char name[49], s[49];
        t_id[i] = themes_at(6 * leaf + i, &t, name);
        if (!t_id[i]) break;
        bool on = t_id[i] == t_cur;
        lv_obj_t *b = box(sheet, 16 + 228 * (i % 2), 136 + 112 * (i / 2), 220, 104, 16, t.bg);
        lv_obj_set_style_border_width(b, on ? 4 : 2, 0);
        lv_obj_set_style_border_color(b, C(on ? theme_word(TH.accent, TH.bg) : TH.surface), 0);
        // children are placed inside the border: take it off again
        int o = on ? 4 : 2;
        for (int k = 0; k < 2; k++) box(b, 22 + 26 * k - o, 20 - o, 20, 30, LV_RADIUS_CIRCLE, t.eye);
        box(b, 160 - o, 28 - o, 14, 14, 7, t.accent);
        box(b, 182 - o, 28 - o, 14, 14, 7, t.caution);
        name_plain(name, s, sizeof s);
        cut(label(b, 22 - o, 64 - o, s, &inter_sb_20, t.on_bg, 0), 176);
        set_btn(i, b, t.bg);
    }
    for (int i = 0, x = 240 - (14 * leaves + 6) / 2; leaves > 1 && i < leaves; i++) {       // which page: the long one
        box(sheet, x, 469, i == leaf ? 20 : 8, 6, 3, i == leaf ? TH.on_bg : TH.muted);
        x += i == leaf ? 26 : 14;
    }
}
static void open_theme(void)                        // on the page with the one in use
{
    const char *id = themes_state().id, *k;
    theme_t t;
    char name[49];
    for (int i = leaf = 0; (k = themes_at(i, &t, name)); i++) if (k == id) leaf = i / 6;
    theme_page();
}
static void open_status(void)
{
    static const char *T[3] = {"Carrying", "Lift", "Safety"};
    new_sheet(S_STATUS, FACE_STATUS);
    tabs(0);
    version(214);                                   // level with "On battery": her eyes are in the corner
    v_pct = label(sheet, 24, 146 - inter_sb_136.line_height / 2, "", &inter_sb_136, TH.on_bg, -5);
    v_sign = label(sheet, 0, 0, "%", &inter_sb_52, TH.muted, 0);
    v_state = label(sheet, 30, 214, "", &inter_sb_20, TH.on_bg, 0);
    lv_obj_t *c = box(sheet, 16, 268, 448, 194, 16, TH.surface);
    for (int i = 0; i < 3; i++) {
        if (i) lv_obj_set_style_bg_opa(box(c, 0, 64 * i, 448, 1, 0, 0xFFFFFF), 15, 0);
        label(c, 24, 64 * i + 32 - inter_20.line_height / 2, T[i], &inter_20, TH.muted_s, 0);
        v_val[i] = label(c, 0, 0, "", &inter_20, TH.on_surface, 0);
        v_dot[i] = box(c, 0, 0, 10, 10, 5, TH.ok);
    }
    fill_status();
}

// two bars: 0 volume, 1 brightness. Plain boxes, so every touch still lands in on_touch()
#define BAR_X 16
#define BAR_W 448
#define BAR_H 60
#define BAR_Y(i) ((int[]){160, 266, 400}[i])        // volume, brightness, minutes until she sleeps
#define NAP_Y 342                                   // over the last one, a row to tap: sleep when left alone
#define NAP_H 48
static lv_obj_t *v_bar[3], *v_num[2], *v_wait;
static switch_t v_nap;
static int drag = -1;                               // the bar under the finger: it keeps the press until the finger lifts
static int64_t told;                                // when the body last heard of this finger
static void fill_settings(void)
{
    settings_t s = settings_get();
    for (int i = 0; i < 2; i++) {
        int p = i ? s.light : s.volume;
        char t[8] = "Off";
        if (p) snprintf(t, sizeof t, "%d %%", p);
        set_text(v_num[i], t);
        lv_obj_set_width(v_bar[i], LV_MAX(32, BAR_W * p / 100));      // narrower would poke out of the round corners
        if (p) lv_obj_remove_flag(v_bar[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(v_bar[i], LV_OBJ_FLAG_HIDDEN);
    }
    char w[32];
    snprintf(w, sizeof w, "Sleep after %d min alone", s.wait);
    set_text(v_wait, s.sleep ? w : "Sleep when alone");
    lv_obj_set_width(v_bar[2], LV_MAX(32, BAR_W * s.wait / WAIT_MAX));
    lv_obj_set_style_bg_opa(v_bar[2], s.sleep ? LV_OPA_COVER : LV_OPA_30, 0);
    paint_switch(v_nap, s.sleep, false, false);
}
static void bar(int i)
{
    lv_obj_t *b = box(sheet, BAR_X, BAR_Y(i), BAR_W, BAR_H, 16, TH.surface);
    if (theme_word(TH.surface, TH.bg) != TH.surface) {      // an own theme, menus like the background: an edge, or there's nothing to grab when it's off
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_border_color(b, C(TH.muted), 0);
    }
    v_bar[i] = box(sheet, BAR_X, BAR_Y(i), BAR_W, BAR_H, 16, TH.muted_s);
}
static void open_settings(void)
{
    static const char *T[2] = {"Volume", "Brightness"};
    new_sheet(S_SETTINGS, FACE_STATUS);
    tabs(1);
    for (int i = 0; i < 2; i++) {
        label(sheet, 24, BAR_Y(i) - 34, T[i], &inter_20, TH.muted, 0);
        v_num[i] = label(sheet, 0, 0, "", &inter_20, TH.on_bg, 0);
        lv_obj_align(v_num[i], LV_ALIGN_TOP_RIGHT, -24, BAR_Y(i) - 34);
        bar(i);
    }
    lv_obj_t *r = box(sheet, BAR_X, NAP_Y, BAR_W, NAP_H, 16, TH.surface);
    v_wait = label(r, 0, 0, "", &inter_20, TH.on_surface, 0);
    lv_obj_align(v_wait, LV_ALIGN_LEFT_MID, 20, 0);
    bar(2);
    v_nap = new_switch(r, 3);
    fill_settings();
}
static int bar_at(lv_point_t p)
{
    for (int i = 0; open_ == S_SETTINGS && i < (settings_get().sleep ? 3 : 2); i++)
        if (p.x >= BAR_X && p.x < BAR_X + BAR_W && p.y >= BAR_Y(i) && p.y < BAR_Y(i) + BAR_H) return i;
    return -1;
}
static void slide(int x)                            // the held bar follows the finger, in steps of 5 or a minute
{
    if (drag == 2) { settings_wait(((x - BAR_X) * WAIT_MAX + BAR_W / 2) / BAR_W); fill_settings(); return; }
    int v = LV_CLAMP(drag ? 10 : 0, ((x - BAR_X) * 20 + BAR_W / 2) / BAR_W * 5, 100);
    settings_t s = settings_get();
    if (v == (drag ? s.light : s.volume)) return;
    if (drag) settings_light(v); else settings_volume(v, false);
    fill_settings();
}

static void fill_debug(void)
{
    static const char *ST[] = {"boot", "idle", "gesture", "route", "docked", "stopped", "low battery", "updater", "driven"};
    body_t b = link_body();
    char s[8][40];
    snprintf(s[0], 40, b.online ? "%d.%02d V" : "\xE2\x80\x93", b.mv / 1000, b.mv % 1000 / 10);
    snprintf(s[1], 40, "%s", b.online ? b.state < 9 ? ST[b.state] : "?" : "offline");
    snprintf(s[2], 40, "%d, %d mm \xC2\xB7 %d\xC2\xB0", b.x, b.y, b.h / 10);
    snprintf(s[3], 40, "%u ok \xC2\xB7 %u errors", b.ok, b.bad);
    snprintf(s[4], 40, "%d down \xC2\xB7 %u errors", touch_fingers(), touch_errors());
    snprintf(s[5], 40, "%u KB free", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    snprintf(s[6], 40, "%lld min", (long long)(now_ms() / 60000));
    char h[9] = "";
    esp_app_get_elf_sha256(h, sizeof h);
    snprintf(s[7], 40, "%s", h);
    for (int i = 0; i < 8; i++) {
        set_text(v_dbg[i], s[i]);
        lv_obj_set_style_text_color(v_dbg[i], C(i == 1 ? theme_word(b.online ? TH.ok : TH.caution, TH.bg) : TH.on_bg), 0);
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
        v_dbg[i] = label(sheet, 124, 84 + 35 * i, "", &mono_17, TH.on_bg, 0);
    }
    label(sheet, 28, 437, "Hold three fingers to close", &inter_15, TH.muted, 0);
    fill_debug();
}

// ---- the tour: every face in turn (from the PC) ----
typedef struct { face_t f; int ms; } show_t;
static show_t trip[10];
static int trip_n, trip_i;
static int64_t show_t0;
static bool tour;
static void badge_colours(void)
{
    lv_obj_set_style_text_color(lv_obj_get_child(badge, 0), C(TH.on_bg), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(badge, 1), C(theme_word(TH.caution, TH.bg)), 0);
}
static void badge_show(bool on) { if (on) lv_obj_remove_flag(badge, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN); }
static void trip_end(void) { trip_n = 0; tour = false; badge_show(false); face_set(FACE_IDLE); }
static void trip_begin(const show_t *s, int n)
{
    sheet_close();
    memcpy(trip, s, n * sizeof *s);
    trip_n = n; trip_i = 0; show_t0 = now_ms(); tour = false;
    badge_colours();
    badge_show(true);
    face_set(trip[0].f);
}
static void trip_tick(int64_t now)
{
    if (!trip_n) return;
    if (trip[trip_i].ms == 0 || now - show_t0 < trip[trip_i].ms) return;
    if (++trip_i >= trip_n) { trip_end(); return; }
    show_t0 = now;
    face_set(trip[trip_i].f);
}
static void start_tour(void)
{
    static const face_t F[] = {FACE_HAPPY, FACE_DRIVING, FACE_TURN_L, FACE_TURN_R, FACE_EDGE, FACE_LIFT, FACE_ARRIVED, FACE_LOVE, FACE_STARTLED, FACE_LOW};
    show_t s[10];
    for (int i = 0; i < 10; i++) s[i] = (show_t){F[i], 3500};
    trip_begin(s, 10);
    tour = true;
}

// ---- a screen of its own (sheets.h) ----
lv_obj_t *sheet_new(const screen_t *s, face_t eyes)
{
    if (trip_n) trip_end();
    bool anew = open_ == S_SCREEN && screen == s;   // the same one drawing itself again: it isn't gone, its finger stays
    bool was = eaten;
    bool colours = same;
    if (anew) { open_ = S_NONE; same = true; }
    new_sheet(S_SCREEN, eyes);
    same = colours;
    screen = s;
    touched = now_ms();                             // one that comes by itself wakes a dimmed screen
    if (anew) eaten = was;
    else {
        arrived = touched;
        eaten = true;                               // opened from a timer under a finger: it was aimed at something else
        tap_at = 0;                                 // nor does an emote go off under it
    }
    return sheet;
}
void touch_taps(void) { taps = true; }
void touch_pause(void) { link_pause(touch_behind() || net_updating() ? 0 : touch_at()); }      // while an update comes in: stop, never carry on
void sheet_changed(bool page) { unseen = true; if (page) arrived = now_ms(); }
bool sheet_free(void)
{
    body_t b = link_body();
    return open_ == S_NONE && !trip_n && !(b.online && b.state == ST_LOWBATT);
}

// ---- touch ----
static void on_drawn(lv_event_t *e) { if (unseen) { unseen = false; seen = now_ms(); } }
static bool early(int64_t t) { return unseen || t <= seen; }
static void watch_her(int64_t now)
{
    if (link_moving(link_body()) || map_info().nav == NAV_GOING) moved = true;
    else if (moved) { moved = false; stood = now; }
}
// a finger held on a bar knocks on her body long after the press: said again in time, or that's a tap on her (emote, motors on)
static void still_touching(int64_t now)
{
    body_t b = link_body();
    if (!b.online || link_moving(b)) return;
    link_touch();
    told = now;
}
// two fingers on her face: no tap or swipe from them, and after a second the screen with what's in her
static void two_fingers(int64_t now)
{
    int n = touch_fingers();
    if (n > 2) two_ok = false;                      // three: that's the debug screen's
    if (n != 2 || !two_ok) { two_since = 0; return; }
    if (!two_since) { two_since = now; two = eaten = true; tap_at = 0; face_look_auto(); }
    if (now - told >= 500) still_touching(now);
    if (now - two_since < 1000) return;
    two_ok = false;
    if (sheet_free() && !link_moving(link_body()) && map_info().nav != NAV_GOING) SCREEN_LOAD.open();
}
static void open_tab(int i) { if (i == 0) open_status(); else if (i == 1) open_settings(); else open_theme(); }
static void delivery_choice(int i) { sheet_close(); if (i == 0) face_play(FACE_LOVE, 2400); }
static void on_tap(lv_point_t p, bool twice, int64_t landed)
{
    int h = hit(p);
    if (open_ == S_SCREEN) {    // the second of a double tap that opened it (a menu row) isn't for it: on Drive that's a step
        if (screen->tap && !(twice && landed - arrived < 400)) screen->tap(h, p);
        return;
    }
    if (open_ == S_MENU) {
        if (h == B_SWITCH) flip_spot();
        else if (h == B_SPOT) SCREEN_HOTSPOT.open();
        else if (h >= SCREENS && net_updating()) set_text(v_place, "Not during\nan update");      // (NOT_NOW: in one line it would reach the name)
        else if (h >= SCREENS) { sheet_close(); map_stop(); map_blind(true); link_send(CMD_GO, PLACE[h - SCREENS].route); }
        else if (h >= 0) NEW[h].s->open();
        else if (p.y < 140) sheet_close();
        return;
    }
    if (open_ == S_DELIVERY) { if (h >= 0) delivery_choice(h); return; }
    if (open_ >= S_STATUS && open_ <= S_THEME && p.y < TAB_H) {
        int i = tab_at(p.x);
        if (i >= 0) { if (i != open_ - S_STATUS) open_tab(i); return; }
    }
    if (open_ == S_SETTINGS && p.y >= NAP_Y && p.y < NAP_Y + NAP_H) { settings_sleep(!settings_get().sleep); fill_settings(); return; }
    if (open_ == S_THEME && h >= 0) { if (themes_state().tv == t_tv) themes_use(t_id[h]); theme_page(); return; }     // another list by now: it only gets drawn
    if (open_ != S_NONE) return;
    tap_at = 0;
    if (twice) { if (link_body().online) open_menu(); else open_bubble(); return; }
    face_play(p.x < 240 ? FACE_BOOP_L : FACE_BOOP_R, 420);
    tap_at = now_ms();
}
static void on_touch(lv_event_t *e)
{
    static int64_t t0, last_tap;
    static lv_point_t p0;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int64_t now = now_ms();
    lv_event_code_t code = lv_event_get_code(e);
    // only a finger counts: LV_EVENT_ALL brings every redraw of hers here too
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED) touched = now;
    switch (code) {
    case LV_EVENT_PRESSED: {
        t0 = touch_at(); p0 = p; eaten = taps = two_ok = two = false; drag = -1;
        watch_her(now);
        // a new screen hears of the finger first. Not dealt with: everything below holds for it too
        if (open_ == S_SCREEN && screen->touch && screen->touch()) { eaten = !taps; tap_at = 0; if (taps && !early(t0)) press(hit(p)); break; }
        body_t b = link_body();
        bool plans = map_info().nav == NAV_GOING && !(b.online && b.state == ST_ROUTE);     // not on her way yet, or her link is gone
        if (link_moving(b) && !plans) {             // any touch while moving: she stops and looks at you, again = carry on
            eaten = true;
            tap_at = 0;
            touch_pause();
            break;
        }
        // she's thinking about the next way: enough, also while something else moves her: the plan would set her off after this touch.
        // Or her link is gone in the middle of one: the Stop is for when it's back
        if (plans) { map_stop(); link_send(CMD_STOP, 0); eaten = true; tap_at = 0; break; }
        if (link_body().online) link_send(CMD_TOUCH, 0);      // the body feels the knock too: this tells it what it was
        told = now;
        if (trip_n) { trip_end(); eaten = true; break; }
        if (asleep) { eaten = true; break; }        // this one only wakes her
        if (t0 <= stood) { eaten = true; break; }   // read late: she has stopped since
        if (!early(t0)) { press(hit(p)); drag = bar_at(p); two_ok = open_ == S_NONE; } }
        /* fall through */
    case LV_EVENT_PRESSING:
        two_fingers(now);
        if (now - t0 > 450) tap_at = 0;             // a hand that stays, no second tap
        if (eaten) break;
        // a bar's press is no tap or swipe; its sheet may be gone by now (she drove off)
        if (drag >= 0) {
            if (now - told >= 500) still_touching(now);
            if (open_ == S_SETTINGS && touch_fingers() < 3) slide(p.x);
            break;
        }
        if (touch_fingers() >= 3) { press(-1); break; }
        if (hit(p) != hit(p0)) press(-1);
        if (open_ == S_NONE && now - t0 > 120) face_look((p.x - 240) / 240.0f, (p.y - 240) / 240.0f);
        break;
    case LV_EVENT_RELEASED: {
        tap_at = 0;                                 // the second one of two (on_tap() sees to it), or no tap at all
        face_look_auto();
        press(-1);
        if (two) still_touching(now);               // the lift knocks too
        two_ok = false;
        two_since = 0;
        if (drag >= 0) {                            // let go: now she says it (not while driving)
            still_touching(now);                    // the lift knocks too
            if (drag == 0) settings_volume(settings_get().volume, !link_moving(link_body()));
            drag = -1;
            break;
        }
        int64_t up = touch_at();
        int dx = p.x - p0.x, dy = p.y - p0.y, ax = LV_ABS(dx), ay = LV_ABS(dy);
        if (open_ == S_BUBBLE && !eaten) {
            close_bubble();
            if (ax + ay < 30) { last_tap = 0; break; }
        }
        if (eaten || up - t0 > 900) break;
        if (ax + ay < 30 && up - t0 < 450) {
            if (early(t0)) break;
            bool twice = up - last_tap < 380;
            last_tap = twice ? 0 : up;
            on_tap(p, twice, t0);
        } else if (ay > 80 && ay > ax * 3 / 2) {
            if (dy < 0 && open_ == S_NONE) open_status();
            else if (dy > 0 && ((open_ >= S_STATUS && open_ <= S_THEME) || open_ == S_MENU || (open_ == S_SCREEN && screen == &SCREEN_HOTSPOT))) sheet_close();
        } else if (ax > 100 && ax > ay * 3 / 2) {
            int i = open_ - S_STATUS + (dx < 0 ? 1 : -1), to = leaf + (dx < 0 ? 1 : -1);
            if (open_ == S_THEME && to >= 0 && to < leaves) { leaf = to; theme_page(); }
            else if (open_ >= S_STATUS && open_ <= S_THEME && i >= 0 && i < 3) open_tab(i);
        }
        break; }
    default: break;
    }
}
// A sheet's colours are in its objects: it's made anew, where it was
void screens_redraw(void)
{
    int64_t since = opened, end = deliver_end;
    same = true;
    face_redraw();                                  // all 480 x 480, so the bubble, which is drawn with TH, too
    badge_colours();
    if (open_ == S_MENU) open_menu();
    else if (open_ == S_THEME) theme_page();
    else if (open_ == S_STATUS || open_ == S_SETTINGS) open_tab(open_ - S_STATUS);
    else if (open_ == S_DEBUG) open_debug();
    else if (open_ == S_DELIVERY) { open_delivery(true); deliver_end = end; }
    else if (open_ == S_SCREEN) { if (screen->draw) screen->draw(); else screen->open(); }
    if (sheet) lv_obj_update_layout(sheet);         // a tap may be read before it's drawn: hit() needs the places
    same = false;
    opened = since;
    touched = now_ms();                             // new colours are shown, not dimmed away
}
// follows the body, the clock and three fingers
static void tick(lv_timer_t *t)
{
    static uint8_t last = 255;
    static bool held;
    static int n;
    themes_draw_tick();
    int64_t now = now_ms();
    watch_her(now);
    body_t b = link_body();
    uint8_t st = b.online ? b.state : 254;
    // "No WiFi" in the menu counts from here, open or not. No address and not on her own network = still looking
    if (spot_on() || wifi_state().ip[0] != '-') lost_since = 0;
    else if (!lost_since) lost_since = now;
    static uint8_t mood = 255;
    static bool looks;
    int steer = st == ST_DRIVE ? link_steer() : 0;
    // driven from the phone: she picks the face herself, the eyes go where she turns (her left = the screen's right)
    uint8_t want = !b.online ? 255 : b.mood < FACE_COUNT ? b.mood : st == ST_DRIVE ? ((b.left > 15 && b.left < 200) || (b.right > 15 && b.right < 200) ? FACE_EDGE :
                   b.speed || steer ? FACE_DRIVING : FACE_IDLE) : 255;
    if ((st != last || want != mood) && !trip_n) {
        bool brief = want == FACE_STARTLED || (want == FACE_ARRIVED && st != ST_GESTURE);     // then she looks at you again
        bool again = brief && want == mood && (st == ST_GESTURE || last == ST_GESTURE);        // backing home after a stopped emote: said already
        face_set(brief ? FACE_IDLE : want != 255 ? want : st == ST_ROUTE ? FACE_DRIVING : st == ST_GESTURE ? FACE_HAPPY :
                 st == ST_LOWBATT ? FACE_LOW : st == ST_UPDATE ? FACE_ASLEEP : FACE_IDLE);
        if (brief && !again) face_play(want, want == FACE_ARRIVED ? 4000 : 2000);
        else if (last != 255 && want != mood && want != 255) face_play(FACE_IDLE, 0);
        if (last != 255 && st != last && (link_moving(b) || st == ST_STOPPED || st == ST_LOWBATT)) { touched = now; if (open_ != S_NONE && (open_ != S_SCREEN || st == ST_LOWBATT)) sheet_close(); }
        last = st;
        mood = want;
    }
    if (steer) { looks = true; face_look(-steer / 100.0f, 0); }
    else if (looks) { looks = false; face_look_auto(); }
    if (tap_at && now - tap_at > 400 && !touch_fingers()) {     // (a second one may still wait to be read)
        bool fresh = now - tap_at < 1000;           // she may have been busy drawing
        tap_at = 0;
        if (b.online && fresh && !net_updating()) link_send(CMD_TAP, 0);
    }
    face_battery(b.online && b.mv > 3000 ? battery_percent() : -1);
    face_charging(b.online && b.mv > 3000 && battery_charging());
    trip_tick(now);

    two_fingers(now);
    if (touch_three()) {
        if (touch_three() > 2000 && !held) { held = true; touched = now; if (open_ == S_DEBUG) sheet_close(); else { trip_end(); open_debug(); } }
    } else held = false;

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
    } else if (open_ == S_BUBBLE && now - opened > BUBBLE_MS) close_bubble();
    else if (open_ == S_MENU && now - LV_MAX(opened, touched) > 20000) sheet_close();
    else if (open_ == S_SCREEN && screen->tick) screen->tick();
    if (++n % 8 == 0) {
        if (open_ == S_STATUS) fill_status();
        else if (open_ == S_SETTINGS && drag < 0) fill_settings();     // a phone may have changed them
        else if (open_ == S_DEBUG) fill_debug();
        else if (open_ == S_THEME) { themes_state_t s = themes_state(); if (s.tv != t_tv || s.id != t_cur) theme_page(); }     // on a phone
        else if (open_ == S_MENU) { fill_spot(); if (!net_updating()) set_text(v_place, PLACE[0].note); }
    }

    bool busy = trip_n || open_ == S_DELIVERY || open_ == S_DEBUG || link_moving(b) || map_info().nav == NAV_GOING ||     // thinking about a way, standing, counts too
                (open_ == S_SCREEN && st != ST_LOWBATT && screen->lit && screen->lit());
    static uint8_t light;
    static uint8_t wait;
    settings_t now_set = settings_get();
    uint8_t set = now_set.light;
    if (busy || set != light || now_set.wait != wait) touched = now;        // a new brightness is shown, not dimmed away
    light = set;
    wait = now_set.wait;
    bool calm = st == ST_IDLE || st == ST_STOPPED || st == ST_DOCKED;
    bool shown = want == 255 || want == FACE_IDLE || want == FACE_STARTLED || want == FACE_ARRIVED;     // the Pico keeps asking for the face of her last stop
    bool nap = now_set.sleep && calm && shown && !busy && now - touched > now_set.wait * 60000;
    if (nap && !asleep && open_ != S_NONE) sheet_close();
    if (nap) face_set(FACE_ASLEEP);                 // every time: a change of state above may have set another
    else if (asleep && calm && !trip_n && face_now() == FACE_ASLEEP) face_set(FACE_IDLE);     // not over the face that woke her
    asleep = nap;
    int p = asleep ? 10 : now - touched > 60000 ? LV_MIN(30, set) : set;
    touch_backlight(p);
    battery_light(p);
}

void screens_create(lv_obj_t *scr)
{
    root = scr;
    touched = now_ms();
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, on_touch, LV_EVENT_ALL, NULL);
    lv_display_add_event_cb(lv_obj_get_display(scr), on_drawn, LV_EVENT_REFR_READY, NULL);
    badge = box(scr, 28, 16, 120, 34, 0, TH.bg);
    lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
    label(badge, 0, 8, "fifi", &inter_sb_22, TH.on_bg, 0);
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
        trip_end(); sheet_close(); themes_use(c + 6);
        return true;
    }
    if (f >= 0) { trip_end(); sheet_close(); face_set(f); return true; }
    if (!strcmp(c, "auto") || !strcmp(c, "close")) { trip_end(); sheet_close(); }
    else if (!strcmp(c, "tour")) start_tour();
    else if (!strcmp(c, "menu")) { trip_end(); open_menu(); }
    else if (!strcmp(c, "status")) { trip_end(); open_status(); }
    else if (!strcmp(c, "settings")) { trip_end(); open_settings(); }
    else if (!strcmp(c, "themes")) { trip_end(); open_theme(); }
    else if (!strcmp(c, "bubble")) { trip_end(); open_bubble(); }
    else if (!strcmp(c, "delivery")) { trip_end(); open_delivery(true); }
    else if (!strcmp(c, "load")) { trip_end(); SCREEN_LOAD.open(); }
    else if (!strcmp(c, "debug")) { trip_end(); open_debug(); }
    else return false;
    return true;
}
