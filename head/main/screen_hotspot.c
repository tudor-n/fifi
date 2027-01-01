// The hotspot's page: the QR code that joins her network "fifi", then, once a phone is on it, the one that opens her page there.
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "link.h"
#include "sheets.h"
#include "wifi.h"
#include "lvgl_private.h"          // draw buffer handlers

LV_FONT_DECLARE(inter_sb_30)
LV_FONT_DECLARE(inter_20)
#define PAGE "http://192.168.4.1"
#define BRIGHT (5 * 60 * 1000000LL)     // us without a touch: the code is forgotten, her light and her sleep are as on any page

typedef enum { V_START, V_JOIN, V_PAGE, V_FAILED } view_t;
static view_t view;                                 // what's drawn
static lv_obj_t *code;                              // the card with the code on it, NULL = none. A phone has to scan that, so no dimming
static char coded[64];                              // what it says
static int64_t used;                                // the page was opened, or touched last

static bool wanted(view_t *v)                       // false = nothing to show: off, and no failed start
{
    wifi_state_t w = wifi_state();
    if (w.what == W_SPOT_START) *v = V_START;
    else if (w.what == W_SPOT) *v = w.phones ? V_PAGE : V_JOIN;
    else if (w.what == W_SPOT_FAILED) *v = V_FAILED;
    else return false;
    return true;
}

// the code's picture goes to PSRAM: 7 KB, and LVGL's own heap would take that from internal memory (under 16 KB stays there)
static void *psram(size_t n, lv_color_format_t cf) { return heap_caps_malloc(n + LV_DRAW_BUF_ALIGN - 1, MALLOC_CAP_SPIRAM); }
static void psram_free(void *p) { heap_caps_free(p); }
// always black on white, whatever the theme. 225-232 px of code on 304 of white: 4 modules of border and a bit, corners too
static lv_obj_t *qr(lv_obj_t *p, const char *text)  // NULL = no memory for it: no white card either, the words are there
{
    static lv_draw_buf_handlers_t in_psram;
    in_psram = *lv_draw_buf_get_handlers();
    in_psram.buf_malloc_cb = psram;
    in_psram.buf_free_cb = psram_free;
    lv_draw_buf_t *buf = lv_draw_buf_create_ex(&in_psram, 240, 240, LV_COLOR_FORMAT_I1, LV_STRIDE_AUTO);
    if (!buf) return NULL;
    lv_obj_t *card = box(p, 88, 4, 304, 304, 8, 0xFFFFFF), *q = lv_qrcode_create(card);
    lv_draw_buf_t *small = lv_canvas_get_draw_buf(q);
    lv_canvas_set_draw_buf(q, buf);                 // freed with the object
    if (small) lv_draw_buf_destroy(small);
    lv_obj_set_pos(q, 32, 32);
    lv_qrcode_set_data(q, text);
    snprintf(coded, sizeof coded, "%s", text);
    return card;
}
static void words(lv_obj_t *p, int y, const char *s, const lv_font_t *f, uint32_t c)       // across the middle, wraps
{
    lv_obj_t *l = label(p, 16, y, s, f, c, 0);
    lv_obj_set_width(l, 448);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}
static void draw(void)
{
    char t[64];
    snprintf(t, sizeof t, "WIFI:T:WPA;S:fifi;P:%s;;", wifi_password());        // none of its characters needs escaping
    const char *text = view == V_JOIN ? t : view == V_PAGE ? PAGE : "";
    bool same = code && !strcmp(text, coded);       // only other colours: making it takes long, so it moves to the new page
    if (same) lv_obj_set_parent(code, lv_layer_top());
    lv_obj_t *s = sheet_new(&SCREEN_HOTSPOT, FACE_NONE), *x = box(s, 408, 8, 64, 64, 32, TH.surface);
    static const lv_point_precise_t A[2] = {{22, 22}, {42, 42}}, B[2] = {{42, 22}, {22, 42}};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *l = lv_line_create(x);
        lv_line_set_points(l, i ? B : A, 2);
        lv_obj_set_style_line_width(l, 4, 0);
        lv_obj_set_style_line_rounded(l, true, 0);
        lv_obj_set_style_line_color(l, lv_color_hex(TH.on_surface), 0);
        lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    }
    set_btn(0, x, TH.surface);
    if (same) lv_obj_set_parent(code, s); else code = *text ? qr(s, text) : NULL;
    if (view == V_JOIN) {
        words(s, 318, "Network: fifi", &inter_20, TH.on_bg);
        snprintf(t, sizeof t, "Password: %s", wifi_password());
        words(s, 346, t, &inter_20, TH.on_bg);
        words(s, 390, "If your phone says there's no internet, stay connected.", &inter_20, TH.muted);
    } else if (view == V_PAGE) {
        words(s, 326, "Now open her page", &inter_sb_30, TH.on_bg);
        words(s, 382, PAGE, &inter_20, TH.muted);
    } else words(s, view == V_START ? 220 : 190, view == V_START ? "Opening her network" : "Didn't work. She's looking for the home WiFi again", &inter_sb_30, TH.on_bg);
}
static void open(void) { used = esp_timer_get_time(); if (wanted(&view)) draw(); }
static bool touch(void) { used = esp_timer_get_time(); return false; }
static void tap(int btn, lv_point_t p) { if (btn == 0) sheet_close(); }
static void tick(void)
{
    view_t v;
    if (link_moving(link_body())) sheet_close();    // she's off: her face
    else if (!wanted(&v)) { if (view != V_FAILED) sheet_close(); }     // she gets home again by herself: the words stay until closed
    else if (v != view) { view = v; draw(); }
}
static void closed(void) { code = NULL; }           // it went with the page
static bool lit(void) { return code && esp_timer_get_time() - used < BRIGHT; }
const screen_t SCREEN_HOTSPOT = {.open = open, .tap = tap, .tick = tick, .closed = closed, .touch = touch, .draw = draw, .lit = lit};      // draw: the words of a failed start stay, open() wouldn't show them
