// The Send her screen: her map on her own display. Tap a spot, a start point or the dock, or pick a saved line, then Go.
// Lost: "Where is she?" first. The name at the top opens the list of maps. Words as on the phone (web/page.html).
#include "sheets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "link.h"
#include "map.h"
#include "maps.h"
#include "mapview.h"
#include "net.h"
#include "touch.h"

LV_FONT_DECLARE(inter_sb_26)
LV_FONT_DECLARE(inter_sb_22)
LV_FONT_DECLARE(inter_sb_20)
LV_FONT_DECLARE(inter_20)

#define MAP_X 16
#define MAP_Y 84
#define MAP_W 448
#define MAP_H 280
#define LOST_H 200                                  // a row of start points under it
#define NEAR_PX 24
#define NONE (-1)
#define DOCK STARTS                                 // a place: 0 .. 5 = start point A .. F
#define SPOT (STARTS + 1)                           // anywhere else
enum { B_TOP, B_CLOSE, B_LEFT, B_GO, B_ROW };       // buttons. B_ROW + i: a place, or a row of a list
enum { P_MAP, P_MAPS, P_LINES };

// all of it in PSRAM, only while the screen is open. NULL then = no memory for it
static struct {
    mapdef_t d;                                     // the map she's on
    uint8_t cells[MAP_PACK_MAX];
    int16_t line[256][2];                           // the saved line: from where she stands, her way of looking = x
    uint16_t px[MAP_W * MAP_H];
} *mem;
typedef struct { int cur, lost, same, free, map; unsigned rev, lv; } now_t;     // what the page depends on (ints only: compared as bytes)
typedef struct { unsigned ver, rev; int cur, x, y, h, high, line; theme_t th; } drawn_t;      // what the picture shows (the same)
static now_t now;
static drawn_t key;
static view_t view;
static lv_image_dsc_t pic;
static int64_t pic_at;
static bool shown;
static int page, leaf, leaves;                      // leaf: which four of a list
static int row[4];                                  // the maps or lines in them
static int goal = NONE, pick = NONE;                // where to; lost: where she is
static int gx, gy, line_n, line_no;                 // line_no: another one for every line picked
static int use_i;                                   // the map she's changing to, since use_at (0 = none)
static int64_t use_at;
static const char *said, *said2;                    // a big and a small line on top, until the next tap
static lv_obj_t *img, *sub, *panel;
static char told[49];                               // what sub says
// begun here, t = still on. left: last seen on her way. over: seen ended, hand = she had been touched then. drove: a touch before this is settled, she has
// driven on since
static struct { lv_timer_t *t; bool line, moved, hand, dock; int bx, by; uint8_t why; int64_t at, heard, left, over, drove; } trip;

static int64_t ms(void) { return esp_timer_get_time() / 1000; }
static lv_color_t C(uint32_t c) { return lv_color_hex(c); }
static bool has(int k) { return k == DOCK ? mem->d.has_dock : k >= 0 && k < STARTS && mem->d.starts >> k & 1; }
static spot_t place(int k) { return k == DOCK ? mem->d.dock : mem->d.start[k]; }
static bool fits(int k) { return k == DOCK || mapdef_fits(&mem->d, mem->d.start[k]); }
static void metres(char *s, int max, float mm)
{
    int cm = lroundf(mm / 10);
    if (cm < 100) snprintf(s, max, "%d cm", cm); else snprintf(s, max, "%d.%d m", (cm + 5) / 100, (cm + 5) % 100 / 10);
}
static void line_text(char *s, int max, const int16_t (*xy)[2], int n)      // how long, and about how long that takes (the page's numbers)
{
    float L = 0;
    char m[12];
    for (int i = 1; i < n; i++) L += hypotf(xy[i][0] - xy[i - 1][0], xy[i][1] - xy[i - 1][1]);
    metres(m, sizeof m, L);
    snprintf(s, max, "%s, about %ld s", m, lroundf(L / 85 + 3));
}
static now_t look(void)
{
    now_t n;
    memset(&n, 0, sizeof n);
    maps_state_t m = maps_state();
    map_info_t i = map_info();
    body_t b = link_body();
    n.cur = m.cur; n.rev = m.rev; n.lv = m.lv;
    static now_t was;                               // maps_row() may have to wait a moment: only when it can be different
    if (!was.map || m.cur != was.cur || m.lv != was.lv) { was.cur = m.cur; was.lv = m.lv; was.map = maps_row(m.cur).there; }
    n.map = was.map;
    n.lost = i.lost;
    n.same = i.lost && i.same_ok;
    n.free = b.online && !b.starting && i.nav != NAV_GOING && !trip.t && (b.state == ST_IDLE || b.state == ST_DOCKED || b.state == ST_STOPPED);
    return n;
}
static void renew(now_t n)                          // something changed, not by a tap here
{
    if (n.cur != now.cur || n.rev != now.rev || n.map != now.map || n.lost != now.lost) { goal = pick = NONE; line_n = 0; }       // placed on what was there before
    now = n;
    if (!mem) return;
    if (!maps_def(n.cur, &mem->d)) memset(&mem->d, 0, sizeof mem->d);
    if (!n.lost) return;
    if (page == P_LINES) page = P_MAP;
    if (pick != NONE && has(pick)) return;
    pick = has(DOCK) ? DOCK : NONE;
    for (int k = 0; k < STARTS && pick == NONE; k++) if (has(k) && fits(k)) pick = k;
    for (int k = 0; k < STARTS && pick == NONE; k++) if (has(k)) pick = k;
}

// ---- her, the places and the way, on top of the picture ----
typedef struct { lv_layer_t *l; int x, y; } pen_t;
static lv_point_t at(const pen_t *p, int x, int y)      // mm -> the screen
{
    int u, v;
    view_px(view, x, y, &u, &v);
    return (lv_point_t){p->x + u, p->y + v};
}
static void stroke(const pen_t *p, float x0, float y0, float x1, float y1, int wide, uint32_t c)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = floorf(x0); d.p1.y = floorf(y0); d.p2.x = floorf(x1); d.p2.y = floorf(y1);     // as view_px()
    d.width = wide; d.color = C(c); d.round_start = d.round_end = 1;
    lv_draw_line(p->l, &d);
}
static void dot(const pen_t *p, lv_point_t m, int r, uint32_t c)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE; d.bg_color = C(c);
    lv_area_t a = {m.x - r, m.y - r, m.x + r - 1, m.y + r - 1};
    lv_draw_rect(p->l, &d, &a);
}
static void shell(const pen_t *p, spot_t s, uint32_t c, bool her)       // from above, a thick bar = her front
{
    float a = s.h * (float)M_PI / 1800, n = sinf(a), o = cosf(a), k = her ? fmaxf(view.k, 0.17f) : view.k;     // on a big map still big enough to see
    float mx = p->x + (view.y0 - s.y) * view.k, my = p->y + (view.x0 - s.x) * view.k, q[6][2];        // exact: it goes over the picture's dock
    static const int8_t E[6][2] = {{SHELL_FRONT, SHELL_SIDE}, {SHELL_FRONT, -SHELL_SIDE}, {-SHELL_BACK, -SHELL_SIDE}, {-SHELL_BACK, SHELL_SIDE}, {SHELL_FRONT, 32}, {SHELL_FRONT, -32}};
    for (int i = 0; i < 6; i++) { q[i][0] = mx - (E[i][0] * n + E[i][1] * o) * k; q[i][1] = my - (E[i][0] * o - E[i][1] * n) * k; }
    for (int i = 0; i < 4; i++) stroke(p, q[i][0], q[i][1], q[(i + 1) % 4][0], q[(i + 1) % 4][1], 3, c);
    if (her) stroke(p, q[4][0], q[4][1], q[5][0], q[5][1], 8, c);
}
static void mark(const pen_t *p, int k, uint32_t c)     // a start point: its letter, an arrow the way she looks there
{
    static const char *const L[STARTS] = {"A", "B", "C", "D", "E", "F"};
    spot_t s = place(k);
    lv_point_t m = at(p, s.x, s.y);
    float a = s.h * (float)M_PI / 1800, n = sinf(a), o = cosf(a);
    static const int8_t T[3][2] = {{15, 8}, {27, 0}, {15, -8}};
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.color = C(c);
    for (int i = 0; i < 3; i++) { t.p[i].x = lroundf(m.x - T[i][0] * n - T[i][1] * o); t.p[i].y = lroundf(m.y - T[i][0] * o + T[i][1] * n); }
    lv_draw_triangle(p->l, &t);
    dot(p, m, 16, c);
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &inter_sb_20; d.color = C(theme_word(TH.surface, c)); d.align = LV_TEXT_ALIGN_CENTER; d.text = L[k];
    int h = inter_sb_20.line_height;
    lv_area_t b = {m.x - 16, m.y - h / 2, m.x + 15, m.y - h / 2 + h - 1};
    lv_draw_label(p->l, &d, &b);
}
static void ring(const pen_t *p, int k, uint32_t c)
{
    spot_t s = place(k);
    lv_point_t m = at(p, s.x, s.y);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE; d.bg_opa = 0; d.border_width = 3; d.border_color = C(c);
    lv_area_t a = {m.x - 22, m.y - 22, m.x + 21, m.y + 21};
    lv_draw_rect(p->l, &d, &a);
}
static void line_at(int i, int *x, int *y)              // point i of the line, on the map
{
    float a = key.h * (float)M_PI / 1800, n = sinf(a), o = cosf(a);
    *x = key.x + lroundf(mem->line[i][0] * o - mem->line[i][1] * n);
    *y = key.y + lroundf(mem->line[i][0] * n + mem->line[i][1] * o);
}
static void over(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    pen_t p = {lv_event_get_layer(e), a.x1, a.y1};
    spot_t her = {key.x, key.y, key.h};
    const uint32_t ok = view_seen(TH.ok), grey = view_seen(TH.muted), hole = theme_word(TH.surface, ok);
    if (now.lost && now.same) { map_info_t i = map_info(); shell(&p, (spot_t){i.x, i.y, i.h}, grey, true); }      // "Not moved" = here
    const int chosen = now.lost ? pick : goal;
    for (int k = 0; k < STARTS; k++) if (has(k)) mark(&p, k, k == chosen ? ok : grey);
    if (chosen >= 0 && chosen < STARTS && has(chosen) && view_alike(ok, grey)) ring(&p, chosen, ok);        // an own theme: the colour doesn't tell
    if (goal == DOCK) shell(&p, place(DOCK), ok, false);
    if (goal != NONE) {                                 // dots from her to it
        lv_point_t m = at(&p, her.x, her.y), g = at(&p, gx, gy);
        float L = hypotf(g.x - m.x, g.y - m.y);
        for (int i = 14; i < L - 20; i += 14) dot(&p, (lv_point_t){m.x + (g.x - m.x) * i / L, m.y + (g.y - m.y) * i / L}, 3, ok);
        if (goal == SPOT) { dot(&p, g, 16, ok); dot(&p, g, 5, hole); }
    }
    lv_point_t was = {0};
    for (int i = 0, x, y; i < line_n; i++) {
        line_at(i, &x, &y);
        lv_point_t m = at(&p, x, y);
        if (i) stroke(&p, was.x, was.y, m.x, m.y, 7, ok);
        if (i == line_n - 1) { dot(&p, m, 10, ok); dot(&p, m, 4, hole); }
        was = m;
    }
    if (!now.lost || pick != NONE) shell(&p, her, view_seen(TH.on_bg), true);
}

// ---- the picture under that: from tick(), never in a tap, twice a second at most. Other colours: at once, the
// marks on it have them already, but while a finger drags one on a phone drawing it takes a fifth of the time at most ----
static view_t widen(view_t v, int x0, int y0, int x1, int y1)       // so that this is on it too, mm
{
    const float edge = 20, far = MAP_N / 2 * MAP_CELL;     // px round it; the grid ends there
    float m = edge / v.k, t = v.x0, l = v.y0, b = t - v.h / v.k, r = l - v.w / v.k;
    if (x1 + m <= t && y1 + m <= l && x0 - m >= b && y0 - m >= r) return v;
    t = fmaxf(t, fminf(far, x1)); l = fmaxf(l, fminf(far, y1));
    b = fminf(b, fmaxf(-far, x0)); r = fminf(r, fmaxf(-far, y0));
    float k = fminf((v.w - 2 * edge) / (l - r), (v.h - 2 * edge) / (t - b));
    return (view_t){(t + b) / 2 + v.h / (2 * k), (l + r) / 2 + v.w / (2 * k), k, v.w, v.h};
}
static void picture(int64_t t)
{
    static int took;                                // ms, the last time it was drawn
    if (!mem || !img) return;
    bool anew = key.high && memcmp(&key.th, &TH, sizeof TH);
    if (t - pic_at < (anew ? LV_MIN(500, 5 * took) : 500)) return;
    int64_t since = ms();
    map_info_t i = map_info();
    drawn_t k;
    memset(&k, 0, sizeof k);
    spot_t s = {i.x, i.y, i.h};
    if (now.lost && pick != NONE) s = place(pick);
    else if (now.lost && !now.same) s = mem->d.n_rect ? (spot_t){(mem->d.rect[0].x0 + mem->d.rect[0].x1) / 2, (mem->d.rect[0].y0 + mem->d.rect[0].y1) / 2, 0} : (spot_t){0};     // nowhere: not drawn
    k.ver = i.ver; k.rev = now.rev; k.cur = now.cur; k.x = s.x; k.y = s.y; k.h = s.h; k.high = now.lost ? LOST_H : MAP_H; k.line = line_n ? line_no : 0; k.th = TH;
    if (!memcmp(&k, &key, sizeof k)) return;
    bool other = k.ver != key.ver || k.rev != key.rev || k.cur != key.cur || !key.high;
    key = k;
    if (other) map_pack(mem->cells);
    view_t v = view_fit(&mem->d, mem->cells, s, MAP_W, k.high);
    int x0 = s.x, y0 = s.y, x1 = s.x, y1 = s.y;
    if (now.lost && now.same) { x0 = LV_MIN(x0, i.x - 80); y0 = LV_MIN(y0, i.y - 80); x1 = LV_MAX(x1, i.x + 80); y1 = LV_MAX(y1, i.y + 80); }
    for (int n = 0, x, y; n < line_n; n++) { line_at(n, &x, &y); x0 = LV_MIN(x0, x); y0 = LV_MIN(y0, y); x1 = LV_MAX(x1, x); y1 = LV_MAX(y1, y); }
    v = widen(v, x0, y0, x1, y1);
    if (other || anew || memcmp(&v, &view, sizeof v)) { view = v; view_draw(v, &mem->d, mem->cells, mem->px); took = ms() - since; }
    pic.header = (lv_image_header_t){.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = MAP_W, .h = k.high, .stride = MAP_W * 2};
    pic.data = (const uint8_t *)mem->px;
    pic.data_size = MAP_W * 2 * k.high;
    lv_image_set_src(img, &pic);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(img);
    pic_at = t;
}

// ---- the page ----
static void words(char *s, int max)                 // under the map's name
{
    body_t b = link_body();
    const char *t = "Where to? Tap a spot";
    *s = 0;
    if (!b.online) t = "Body's not answering";
    else if (trip.t) t = trip.line ? "Off she goes. Hands off" : "Finding a way. Hands off";
    else if (!now.free) t = b.state == ST_BOOT ? "Waking up" : b.state == ST_UPDATE ? "Updating" : b.state == ST_LOWBATT ? why_text(6) : "Not while she's moving";
    else if (now.lost) { if (pick != NONE && !fits(pick)) t = "She doesn't fit there any more"; else { name_plain(mem->d.name, s, max); return; } }
    else if (line_n) { line_text(s, max, mem->line, line_n); return; }
    else if (goal == DOCK) t = "To the dock";
    else if (goal == SPOT) { map_info_t i = map_info(); metres(s, max, hypotf(gx - i.x, gy - i.y)); strncat(s, " away", max - strlen(s) - 1); return; }
    else if (goal != NONE) { snprintf(s, max, "To %c", 'A' + goal); return; }
    snprintf(s, max, "%s", t);
}
static void button(lv_obj_t *s, int i, int x, int y, int w, int h, const char *t, const lv_font_t *f, bool main, bool on)     // off: dimmed, and it isn't found by a finger
{
    uint32_t c = main && on ? TH.primary : TH.surface;
    lv_obj_t *b = box(s, x, y, w, h, 16, c);
    lv_obj_center(label(b, 0, 0, t, f, !on ? TH.muted_s : main ? TH.on_primary : TH.on_surface, -1));
    if (on) set_btn(i, b, c);
}
static void map_page(lv_obj_t *s)
{
    static const lv_point_precise_t V[3] = {{0, 0}, {8, 8}, {0, 16}};       // ">", her fonts have no such sign
    char t[49];
    int high = now.lost ? LOST_H : MAP_H;
    lv_obj_t *b = box(s, 16, 6, 368, 72, 16, TH.surface);
    set_btn(B_TOP, b, TH.surface);
    name_plain(mem->d.name, t, sizeof t);
    cut(label(b, 20, 6, now.lost ? "Where is she?" : *t ? t : "Maps", &inter_sb_26, TH.on_surface, -1), 304);
    words(told, sizeof told);
    sub = cut(label(b, 20, 40, told, &inter_20, TH.muted_s, 0), 304);
    lv_obj_t *v = lv_line_create(b);
    lv_line_set_points(v, V, 3);
    lv_obj_set_style_line_width(v, 3, 0);
    lv_obj_set_style_line_color(v, C(TH.muted_s), 0);
    lv_obj_set_style_line_rounded(v, true, 0);
    lv_obj_set_pos(v, 338, 27);

    img = lv_image_create(s);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(img, MAP_X, MAP_Y);
    lv_obj_set_size(img, MAP_W, high);
    lv_obj_add_event_cb(img, over, LV_EVENT_DRAW_MAIN_END, NULL);
    if (key.high == high) lv_image_set_src(img, &pic);      // the one from before, until tick() has a newer one
    else { lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN); key.high = 0; }

    if (!now.lost) {
        button(s, B_LEFT, 16, 384, 220, 80, "Routes", &inter_sb_26, false, true);
        button(s, B_GO, 244, 384, 220, 80, "Go", &inter_sb_26, true, now.free && (goal != NONE || line_n));
        return;
    }
    int n = 0, x = 16;
    for (int k = 0; k <= DOCK; k++) n += has(k) ? k == DOCK ? 2 : 1 : 0;       // "Dock" is twice as wide
    int room = MAP_W - 8 * (__builtin_popcount(mem->d.starts) + has(DOCK) - 1), used = 0;
    for (int k = 0; k <= DOCK; k++) {
        if (!has(k)) continue;
        int from = room * used / n;
        used += k == DOCK ? 2 : 1;
        int w = room * used / n - from;
        bool ok = fits(k);
        uint32_t c = k != pick ? TH.surface : ok ? theme_word(TH.primary, TH.surface) : TH.muted_s;      // (the picked one has to show)
        b = box(s, x, 296, w, 72, 16, c);
        char letter[2] = {'A' + k};
        lv_obj_center(label(b, 0, 0, k == DOCK ? "Dock" : letter, &inter_sb_26, k == pick ? ok ? theme_word(TH.on_primary, c) : TH.surface : ok ? TH.on_surface : TH.muted_s, 0));
        set_btn(B_ROW + k, b, c);
        x += w + 8;
    }
    if (!n) lv_obj_align(label(s, 0, 0, "Draw a start point on the phone first", &inter_20, TH.on_bg, 0), LV_ALIGN_TOP_MID, 0, 332 - inter_20.line_height / 2);
    if (now.same) button(s, B_LEFT, 16, 384, 220, 80, "Not moved", &inter_sb_26, false, now.free);
    button(s, B_GO, now.same ? 244 : 16, 384, now.same ? 220 : 448, 80, "She's here", &inter_sb_26, true, now.free && pick != NONE && fits(pick));
}
static int listed(int i, char *name)                // > 0 = map or line i is there. name: room for 49
{
    if (page == P_LINES) return maps_line(i, name, mem->line + 1);
    maps_row_t r = maps_row(i);
    strcpy(name, r.name);
    return r.there;
}
static void list_page(lv_obj_t *s)
{
    char name[49], t[49];
    int n = 0, on = 0;
    bool maps = page == P_MAPS;
    for (int i = 0; i < (maps ? MAPS : SAVED); i++) if (listed(i, name)) { if (maps && i == now.cur) on = n; n++; }
    leaves = (n + 3) / 4;
    if (leaf < 0) leaf = on / 4;                    // just opened: where hers is
    if (leaf >= leaves) leaf = 0;
    cut(label(s, 28, 42 - inter_sb_26.line_height / 2, use_at ? "One moment" : maps ? "Maps" : "Routes", &inter_sb_26, TH.on_bg, -1), 240);
    if (leaves > 1) button(s, B_TOP, 280, 6, 104, 72, "More", &inter_sb_26, false, true);
    if (!n) lv_obj_align(label(s, 0, 0, maps ? "Draw a map on the phone first" : "No saved lines. Draw one on the phone", &inter_20, TH.on_bg, 0), LV_ALIGN_CENTER, 0, 0);
    for (int i = 0, k = 0, r = 0; i < (maps ? MAPS : SAVED); i++) {
        int pts = listed(i, name);
        if (!pts || k++ / 4 != leaf) continue;
        lv_obj_t *b = box(s, 16, 84 + 97 * r, 448, 88, 16, TH.surface);
        bool here = maps && i == now.cur;
        name_plain(name, t, sizeof t);
        maps_row_t m = {0};
        if (maps) m = maps_row(i);
        bool dim = maps && !here && !m.starts && !m.dock;
        cut(label(b, 24, 12, t, &inter_sb_26, dim ? TH.muted_s : TH.on_surface, -1), here ? 310 : 400);
        if (!maps) line_text(t, sizeof t, mem->line, pts + 1);
        else {
            int q = __builtin_popcount(m.starts);
            if (q) snprintf(t, sizeof t, "%s%d start point%s", m.learn ? "Auto learn, " : "", q, q == 1 ? "" : "s");
            else snprintf(t, sizeof t, "%s", !m.dock ? "No start point yet" : m.learn ? "Auto learn, dock" : "Dock");
        }
        cut(label(b, 24, 48, t, &inter_20, TH.muted_s, 0), here ? 310 : 400);
        if (here) lv_obj_align(label(b, 0, 0, "in use", &inter_20, TH.on_surface, 0), LV_ALIGN_RIGHT_MID, -24, 0);
        set_btn(B_ROW + r, b, TH.surface);
        row[r++] = i;
    }
}
static void draw(void)
{
    static const lv_point_precise_t X[2][2] = {{{0, 0}, {20, 20}}, {{20, 0}, {0, 20}}};
    lv_obj_t *s = sheet_new(&SCREEN_SEND, FACE_NONE);
    img = sub = panel = NULL;
    shown = true;
    lv_obj_t *b = box(s, 392, 6, 72, 72, 16, TH.surface);
    set_btn(B_CLOSE, b, TH.surface);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *l = lv_line_create(b);
        lv_line_set_points(l, X[i], 2);
        lv_obj_set_style_line_width(l, 4, 0);
        lv_obj_set_style_line_color(l, C(TH.on_surface), 0);
        lv_obj_set_style_line_rounded(l, true, 0);
        lv_obj_set_pos(l, 26, 26);
    }
    if (!mem) {
        label(s, 28, 42 - inter_sb_26.line_height / 2, "Send her", &inter_sb_26, TH.on_bg, -1);
        lv_obj_align(label(s, 0, 0, "Didn't work. Try again", &inter_20, TH.on_bg, 0), LV_ALIGN_CENTER, 0, 0);
        return;
    }
    if (page == P_MAP) map_page(s); else list_page(s);
    struct { int page, leaf, go; now_t now; } is;   // what its buttons do
    static __typeof__(is) was;
    memset(&is, 0, sizeof is);
    is.page = page; is.leaf = leaf; is.go = goal != NONE || line_n || pick != NONE; is.now = now;
    if (memcmp(&is, &was, sizeof is)) sheet_changed(is.page != was.page || is.now.lost != was.now.lost);
    was = is;
    if (!said) return;
    panel = box(s, 24, 0, 432, 10, 16, TH.surface);     // over the end of the map or the list
    lv_obj_set_style_border_width(panel, 2, 0);
    lv_obj_set_style_border_color(panel, C(TH.muted), 0);
    b = label(panel, 18, 12, said, &inter_sb_22, TH.on_surface, 0);
    lv_obj_set_width(b, 392);
    lv_obj_update_layout(b);
    int h = 12 + lv_obj_get_height(b);
    if (said2) {
        b = label(panel, 18, h + 4, said2, &inter_20, TH.muted_s, 0);
        lv_obj_set_width(b, 392);
        lv_obj_update_layout(b);
        h += 4 + lv_obj_get_height(b);
    }
    h += 16;
    lv_obj_set_size(panel, 432, h);
    lv_obj_set_y(panel, (page != P_MAP ? 464 : MAP_Y + (now.lost ? LOST_H : MAP_H)) - 8 - h);
}
static void say(const char *big, const char *small) { said = big; said2 = small; }
static void refused(maps_r r)
{
    static const char *const T[] = {[M_MOVING] = "Not while she's moving", [M_BUSY] = "She's still busy with the last one. Try again", [M_FULL] = "10 maps is the most",
        [M_OLD] = "It was changed on another phone. Try again", [M_BAD] = "That didn't work. Try again"};
    say(T[r], NULL);
}

// ---- a trip that began here: until it's over, also while her face is back ----
static void forget(void) { if (trip.t) lv_timer_delete(trip.t); trip.t = NULL; }
static void open_up(void)
{
    if (!mem) {
        mem = heap_caps_malloc(sizeof *mem, MALLOC_CAP_SPIRAM);
        if (mem) mem->line[0][0] = mem->line[0][1] = 0;     // every line starts where she stands
        memset(&key, 0, sizeof key);
    }
    page = P_MAP;
    use_at = 0;
    renew(look());
    draw();
}
static void over_with(const char *big, const char *small)      // it ended badly: the screen is there again and says why
{
    forget();
    if (!shown && !sheet_free()) return;            // something else is open, or her battery is low
    say(big, small);
    open_up();
}
static void watch(lv_timer_t *timer)
{
    int64_t t = ms();
    body_t b = link_body();
    map_info_t i = map_info();
    if (b.online) trip.heard = t;
    else { if (t - trip.heard > 5000) forget(); return; }
    if (!trip.moved && b.state == ST_ROUTE) {
        trip.moved = true;
        if (shown) sheet_close();
    }
    if (b.state == ST_ROUTE) trip.left = t;
    int64_t finger = t - lv_display_get_inactive_time(NULL);        // the last touch. She stops for it, asks and waits; then she drives on or it's over
    if (trip.moved && b.state == ST_ROUTE && !b.waiting && (b.speed > 0 || b.mood == FACE_DRIVING || b.mood == FACE_TURN_L || b.mood == FACE_TURN_R) && t - finger > 1000) trip.drove = t;
    bool touched = finger > trip.drove;
    if (trip.line ? i.nav == NAV_GOING || b.state == ST_DRIVE || b.state == ST_GESTURE : i.nav == NAV_NONE || i.bx != trip.bx || i.by != trip.by || i.to_dock != trip.dock) { forget(); return; }     // somebody else's by now
    bool on = trip.line ? b.starting || b.state == ST_ROUTE : i.nav == NAV_GOING;
    if (trip.line && !trip.moved && !touched && t - trip.at < 4000) on = true;
    if (on) { trip.over = 0; return; }
    if (!trip.over) { trip.over = t; trip.hand = touched; return; }   // twice: a heartbeat can be half old, half new
    bool why = why_text(b.why)[0] && b.why != 6 && b.why != 8 && b.why != 9;       // not for a touch, a phone's Stop or the battery
    if (!trip.line && i.nav == NAV_THERE) { forget(); return; }
    if (!trip.line && i.nav != NAV_STOPPED) {
        static const char *const T[][2] = {[NAV_NEAR] = {"As close as she can get", "Something's there, or it's too close to an edge"}, [NAV_NOWAY] = {"No way there", "It's blocked all round on her map, or the desk ends there"},
            [NAV_GAVE_UP] = {"She gave up", "Too many dead ends. Drive her closer, or pick another spot"}, [NAV_SHORT] = {"The desk ends sooner than you drew it", "Is she on the right start point?"}};
        over_with(T[i.nav][0], T[i.nav][1]);
    } else if (!trip.moved) {                       // she never set off. By a touch or a phone's Stop: that was meant
        if (t - trip.at < 4000 || trip.hand || (b.why != trip.why && (b.why == 8 || b.why == 9))) forget();
        else over_with("She didn't start", why ? why_text(b.why) : "Try again");
    } else {
        // an edge, a thing in the way, stuck: map.c looks for another way then. Ended in the middle of that, it was somebody's Stop (the why is
        // still the old one), or map.c gave up because she didn't set off for 4 s. A phone's Stop after those 4 s looks the same: then she says it too
        if (!trip.line && ((b.why >= 1 && b.why <= 4) || b.why == 13 || b.why == 14) && trip.over - trip.left < 4000) why = false;
        if (trip.hand) why = false;                   // stopped by hand, whatever came after: picked up, mostly
        if (why) over_with("She stopped", why_text(b.why)); else forget();
    }
}
static void go(void)
{
    if (now.lost) {
        maps_r r = pick == DOCK ? maps_put_dock() : maps_put(pick);
        if (r == M_BAD && pick != DOCK) say("That didn't work", "She doesn't fit there any more"); else if (r != M_OK) refused(r);
        return;
    }
    if (net_updating()) { say(NOT_NOW, NULL); return; }
    uint8_t was = link_body().why;
    map_blind(false);
    bool ok = line_n ? link_path(mem->line, line_n, 1) : goal == DOCK ? map_dock(1) : map_go(gx, gy, 1);
    if (!ok) { say("She didn't start", "Try again"); return; }
    map_info_t i = map_info();
    forget();
    trip.line = line_n; trip.moved = false; trip.over = 0; trip.dock = i.to_dock; trip.bx = i.bx; trip.by = i.by; trip.why = was; trip.at = trip.heard = trip.left = ms();
    trip.drove = trip.at + 100;                     // the finger on Go itself doesn't count
    trip.t = lv_timer_create(watch, 100, NULL);
}

// ---- taps ----
static int place_near(lv_point_t p)                 // the closest start point or dock within 24 px
{
    int best = NONE, d = NEAR_PX * NEAR_PX + 1;
    for (int k = 0, u, v; k <= DOCK; k++) {
        if (!has(k)) continue;
        view_px(view, place(k).x, place(k).y, &u, &v);
        u += MAP_X - p.x; v += MAP_Y - p.y;
        if (u * u + v * v < d) { d = u * u + v * v; best = k; }
    }
    return best;
}
static void tap_map(lv_point_t p)
{
    if (!key.high || p.x < MAP_X || p.x >= MAP_X + MAP_W || p.y < MAP_Y || p.y >= MAP_Y + key.high) return;
    int k = place_near(p);
    if (now.lost) { if (k != NONE) pick = k; return; }
    line_n = 0;
    goal = k == NONE ? SPOT : k;
    if (k == NONE) view_mm(view, p.x - MAP_X, p.y - MAP_Y, &gx, &gy);
    else { gx = place(k).x; gy = place(k).y; }
}
static void tap_row(int i)
{
    if (page == P_LINES) {
        char name[49];
        int n = maps_line(i, name, mem->line + 1);
        goal = NONE;
        line_n = n ? line_thin(mem->line, n + 1, ROUTE_MAX) : 0;
        line_no++;
        if (line_n) page = P_MAP; else if (n) say("Too many bends", "Draw it a bit simpler on the phone");
        return;
    }
    if (use_at) return;
    maps_row_t m = maps_row(i);
    if (i == now.cur) { page = P_MAP; return; }
    if (!m.starts && !m.dock) { say("Draw a start point on the phone first", NULL); return; }
    maps_r r = maps_use(i);
    if (r != M_OK) { refused(r); return; }
    use_i = i;
    use_at = ms();
}
static void on_tap(int b, lv_point_t p)
{
    now_t n = look();
    bool other = memcmp(&n, &now, sizeof n);
    if (b == B_CLOSE && (page == P_MAP || !mem)) { sheet_close(); return; }
    if (!mem) return;
    lv_area_t a = {0, 0, -1, -1};
    if (panel) lv_obj_get_coords(panel, &a);
    say(NULL, NULL);
    if (other) renew(n);                            // it changed under the finger: that tap meant something else
    else if (p.x >= a.x1 && p.x <= a.x2 && p.y >= a.y1 && p.y <= a.y2) {}      // only the words go
    else if (b == B_CLOSE) { page = P_MAP; use_at = 0; }
    else if (page != P_MAP) {
        if (b == B_TOP) leaf = (leaf + 1) % leaves;
        else if (b >= B_ROW) tap_row(row[b - B_ROW]);
    }
    else if (b == B_TOP || (b == B_LEFT && !now.lost)) {
        page = b == B_TOP ? P_MAPS : P_LINES;
        leaf = b == B_TOP ? -1 : 0;
        if (b == B_LEFT) line_n = 0;                // the list reads its lines into the same place
    }
    else if (b == B_LEFT) { if (!map_same()) refused(M_BAD); }
    else if (b == B_GO) go();
    else if (b >= B_ROW) pick = b - B_ROW;
    else tap_map(p);
    renew(look());
    draw();
}
static void tick(void)
{
    int64_t t = ms();
    if (!mem) return;
    now_t n = look();
    bool other = memcmp(&n, &now, sizeof n);
    if (!touch_fingers()) {                         // not under a finger: it would tap what wasn't there when it came
        if (use_at && n.cur == use_i) { use_at = 0; page = P_MAP; other = true; }
        else if (use_at && t - use_at > 5000) { use_at = 0; say("Didn't work. Try again", NULL); other = true; }
        if (other) { renew(n); draw(); }
    }
    if (sub) {                                      // (not compared with the label's own text: that one may end in dots)
        char s[49];
        words(s, sizeof s);
        if (strcmp(s, told)) lv_label_set_text(sub, strcpy(told, s));
    }
    picture(t);
}
static void closed(void)
{
    shown = false;
    img = sub = panel = NULL;
    say(NULL, NULL);
    line_n = 0;                                     // it began where she stood, and its points go
    heap_caps_free(mem);
    mem = NULL;
}
static void open_send(void)                         // from the menu
{
    goal = pick = NONE;
    line_n = 0;
    say(NULL, NULL);
    open_up();
}

const screen_t SCREEN_SEND = {open_send, on_tap, tick, closed, NULL, draw};
