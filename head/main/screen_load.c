// "In me": what's in her, by hand. Two fingers held on her face open it (screens.c). Tap below to put in, tap a thing to take it out.
#include <stdio.h>
#include <string.h>
#include "esp_timer.h"
#include "link.h"
#include "load.h"
#include "map.h"
#include "mapview.h"
#include "sheets.h"
#include "touch.h"

LV_FONT_DECLARE(inter_sb_30)
LV_FONT_DECLARE(inter_sb_20)
LV_FONT_DECLARE(inter_20)
LV_FONT_DECLARE(inter_15)

#define UNTOUCHED 30000
#define NOTE_MS 3000
#define SLID_MS 400                     // the second tap of a double tap, or a finger on its way down
enum { B_PRESET = LOAD_MAX, B_MORE = B_PRESET + 3, B_CROSS };     // buttons 0-7: the things. With 4 presets the 4th is where More would be
static load_t l;                        // what's on the screen
static unsigned rev, drawn;             // drawn: goes up with every page, so a finger knows whether it still sees what it touched
static unsigned under;                  // the page the finger came down on
static int page;
static int64_t last, note_till;
static int64_t slid;                    // when another thing came to where one was
static lv_obj_t *v_note;
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static int wide(const char *s, const lv_font_t *f) { lv_point_t p; lv_text_get_size(&p, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); return p.x; }
void text_fit(const char *name, char *out, int max, const lv_font_t *f, int w)
{
    name_plain(name, out, max - 3);
    if (wide(out, f) <= w) return;
    int n = strlen(out);
    do {
        while (n && ((uint8_t)out[n - 1] & 0xC0) == 0x80) n--;
        if (n) n--;
        while (n && (out[n - 1] == ' ' || out[n - 1] == ',')) n--;
        strcpy(out + n, "...");
    } while (n && wide(out, f) > w);
}
void load_line(char *out, int max, const lv_font_t *f, int w)
{
    load_t a = load_get();
    char s[LOAD_MAX * (LOAD_NAME + 2)] = "";
    for (int i = 0, n = 0; i < a.things; i++) n += snprintf(s + n, sizeof s - n, "%s%s", i ? ", " : "", load_says(&a.thing[i]));
    text_fit(a.things ? s : "Nothing", out, max, f, w);
}

static void cross(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = lv_color_hex(TH.on_surface);
    d.width = 5;
    d.round_start = d.round_end = 1;
    for (int k = -1; k < 2; k += 2) {
        d.p1.x = x - 12; d.p1.y = y - 12 * k;
        d.p2.x = x + 12; d.p2.y = y + 12 * k;
        lv_draw_line(lv_event_get_layer(e), &d);
    }
}
static void note(const char *s)         // "" = what a tap does
{
    set_text(v_note, s[0] ? s : l.things ? "Tap one to take it out" : "");
    lv_obj_set_style_text_color(v_note, lv_color_hex(s[0] ? theme_word(TH.caution, TH.bg) : TH.muted), 0);
    note_till = s[0] ? now_ms() + NOTE_MS : 0;
}
static void draw(void)
{
    lv_obj_t *s = sheet_new(&SCREEN_LOAD, FACE_NONE);
    char t[LOAD_NAME + 8];
    uint16_t was[LOAD_MAX];
    int n_was = l.things;
    for (int i = 0; i < n_was; i++) was[i] = l.thing[i].id;
    rev = load_rev();
    l = load_get();
    for (int i = 0; i < n_was && i < l.things; i++) if (was[i] != l.thing[i].id) slid = now_ms();
    drawn++;
    label(s, 28, 22, "In me", &inter_sb_30, TH.on_bg, -1);
    v_note = label(s, 28, 62, "", &inter_20, TH.caution, 0);
    lv_obj_t *x = box(s, 392, 16, 72, 72, 16, TH.surface);
    lv_obj_add_event_cb(x, cross, LV_EVENT_DRAW_MAIN_END, NULL);
    set_btn(B_CROSS, x, TH.surface);
    for (int i = 0; i < l.things; i++) {
        const thing_t *a = &l.thing[i];
        lv_obj_t *b = box(s, 16 + 228 * (i % 2), 96 + 76 * (i / 2), 220, 72, 16, TH.surface);
        bool both = a->name[0] && a->kind[0];
        text_fit(load_says(a), t, sizeof t, &inter_sb_20, 188);
        lv_obj_align(label(b, 0, 0, t, &inter_sb_20, TH.on_surface, 0), LV_ALIGN_LEFT_MID, 16, both ? -11 : 0);
        text_fit(a->kind, t, sizeof t, &inter_15, 188);
        if (both) lv_obj_align(label(b, 0, 0, t, &inter_15, TH.muted_s, 0), LV_ALIGN_LEFT_MID, 16, 14);
        set_btn(i, b, TH.surface);
    }
    if (!l.things) lv_obj_align(label(s, 0, 0, l.presets ? "Nothing yet. Tap below to put something in" : "Nothing yet", &inter_20, TH.muted, 0), LV_ALIGN_CENTER, 0, 0);
    bool more = l.presets > 4;
    int n = more ? 4 : l.presets;
    if (page * 3 >= l.presets || !more) page = 0;
    for (int i = 0; i < n; i++) {
        bool is_more = more && i == 3;
        int k = page * 3 + i, w = (448 - 8 * (n - 1)) / n;
        if (!is_more && k >= l.presets) continue;
        char p[LOAD_NAME + 2];
        snprintf(p, sizeof p, n < 4 ? "+ %s" : "%s", is_more ? "" : l.preset[k]);        // four: no room for the plus
        text_fit(is_more ? "More" : p, t, sizeof t, &inter_sb_20, w - 16);
        uint32_t c = is_more ? TH.surface : TH.primary;
        lv_obj_t *b = box(s, 16 + (w + 8) * i, 404, w, 72, 36, c);
        lv_obj_center(label(b, 0, 0, t, &inter_sb_20, is_more ? TH.on_surface : TH.on_primary, 0));
        set_btn(B_PRESET + i, b, c);
    }
    note("");
}

static void colours(void)               // TH has changed: the same page, and a finger on it still sees what it touched
{
    unsigned d = drawn, r = rev;
    int64_t till = note_till;
    char s[64];
    snprintf(s, sizeof s, "%s", till ? lv_label_get_text(v_note) : "");
    draw();
    if (r == rev) drawn = d;
    note(s);
    note_till = till;
}
static void load_open(void)
{
    page = 0;
    last = now_ms();
    draw();
    slid = 0;
}
static bool load_touch(void)
{
    last = now_ms();
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int i = hit(p);
    under = i >= 0 && i < LOAD_MAX && slid && touch_at() - slid < SLID_MS ? 0 : drawn * 32 + i + 1;
    return false;                       // the frame does the rest: if she moves, it stops her
}
static void load_tap(int i, lv_point_t p)
{
    (void)p;
    if (i < 0 || under != drawn * 32 + i + 1) return;       // another page or another button than the finger came down on
    bool more = l.presets > 4;
    if (i == B_CROSS) { sheet_close(); return; }
    if (i < LOAD_MAX) { if (i < l.things) load_take(l.thing[i].id, BY_SCREEN); }
    else if (more && i == B_MORE) page++;
    else {
        int k = (more ? page * 3 : 0) + i - B_PRESET;
        if (k >= l.presets) return;
        bool ok = load_put("", l.preset[k], BY_SCREEN);
        if (!ok) { note("She's full. Take something out first"); return; }
    }
    draw();
}
static void load_tick_(void)
{
    int64_t now = now_ms();
    if (now - last > UNTOUCHED || link_moving(link_body()) || map_info().nav == NAV_GOING) { sheet_close(); return; }
    if (rev != load_rev()) draw();      // the phone or Appy
    if (note_till && now > note_till) note("");
}
const screen_t SCREEN_LOAD = {.open = load_open, .tap = load_tap, .tick = load_tick_, .touch = load_touch, .draw = colours};
