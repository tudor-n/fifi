// The display's face and screens on the PC: ./run.sh OUTDIR -> one picture per state (same face.c / screens.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "lvgl.h"
#include "../main/battery.h"
#include "../main/face.h"
#include "../main/latch.h"
#include "../main/link.h"
#include "../main/load.h"
#include "../main/map.h"
#include "../main/sheets.h"
#include "sim.h"
map_info_t mapi;
map_info_t map_info(void) { return mapi; }
void map_stop(void) { mapi.nav = NAV_STOPPED; }
bool blind;
void map_blind(bool on) { blind = on; }
#include "../main/screens.h"
#include "../main/settings.h"
#include "../main/rec.h"
#include "../main/store.h"
#include "../main/themes.h"
int64_t us;
int fingers; lv_point_t pt;
body_t body;
int64_t esp_timer_get_time(void) { return us; }
uint32_t esp_random(void) { return rand(); }
body_t link_body(void) { return body; }
uint8_t cmd[64][2]; int cmds;
int starts;
void link_send(uint8_t c, uint8_t a) { starts += c == CMD_GO || c == CMD_TAP || c == CMD_PATH || (c == CMD_PAUSE && a); if (cmds < 64) { cmd[cmds][0] = c; cmd[cmds++][1] = a; } }
static int steer;
void link_pause(int64_t landed) { link_send(CMD_PAUSE, link_pause_arg(body, landed)); }   // (link.c: the same line)
void link_touch(void) { link_send(CMD_TOUCH, 0); }        // (link.c: only into an empty queue)
int link_steer(void) { return steer; }
int sent(uint8_t c) { int n = 0; for (int i = 0; i < cmds; i++) n += cmd[i][0] == c; return n; }
static latch_t chip;                                // the real one, fed every 5 ms
int touch_fingers(void) { return latch_fingers(&chip); }
int touch_three(void) { return latch_three(&chip); }
int64_t touch_at(void) { return chip.told.at; }
bool touch_behind(void) { return chip.told.behind; }
bool updating;
bool net_updating(void) { return updating; }
unsigned touch_errors(void) { return 0; }
int light; static int vol_p, vol_n, saves; static bool vol_say;
void touch_backlight(int p) { light = p; }
void link_volume(uint8_t p, bool say) { vol_p = p; vol_say = say; vol_n++; }
static settings_t kept; static bool stored;
bool store_settings_load(settings_t *s) { if (stored) *s = kept; return stored; }
void store_settings_save(settings_t s) { kept = s; saves++; }
static char saved[16];
bool store_theme_load(char id[16]) { return false; }
bool store_theme_save(const char *n) { snprintf(saved, sizeof saved, "%s", n); return true; }
int rec_read(int id, uint8_t *out, int max) { return 0; }       // themes_test.c has the flash
bool rec_write(int id, const uint8_t *data, int len) { return true; }
static uint32_t ms(void) { return us / 1000; }
static uint16_t fb[480 * 480];
static int drawing; static void (*acts)(void);          // play(): a redraw takes so long, and what goes on meanwhile
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { if (drawing && lv_display_flush_is_last(d)) redraws(drawing); lv_display_flush_ready(d); }
static void rd(lv_indev_t *i, lv_indev_data_t *d) { finger_t f = latch_read(&chip, us / 1000); d->point.x = f.x; d->point.y = f.y; d->state = f.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static void step5(void) { us += 5000; if (acts) acts(); latch_seen(&chip, fingers, LV_CLAMP(0, pt.x, 479), LV_CLAMP(0, pt.y, 479), us / 1000); }
void redraws(int t) { for (; t > 0; t -= 5) step5(); }      // she's drawing: only the touch task runs
void run(int t)
{
    for (; t > 0; t -= 5) {
        step5();
        if (body.online) battery_feed(body.mv, !link_moving(body), us / 1000);     // as link.c: before the screens see it
        lv_timer_handler();
    }
}
static const char *dir;
void shot(const char *n)
{
    char f[300]; snprintf(f, 300, "%s/%s.ppm", dir, n);
    FILE *o = fopen(f, "wb"); fprintf(o, "P6 480 480 255\n");
    for (int i = 0; i < 480 * 480; i++) { int c = fb[i]; uint8_t p[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(p, 1, 3, o); }
    fclose(o);
}
void tap(int x, int y) { pt.x = x; pt.y = y; fingers = 1; run(60); fingers = 0; run(60); }
void swipe(int x, int y, int dx, int dy) { fingers = 1; for (int i = 0; i <= 10; i++) { pt.x = x + dx * i / 10; pt.y = y + dy * i / 10; run(20); } fingers = 0; run(60); }
static int bad;
void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
// the battery %: fed directly, a read every 500 ms as link.c would
static void reads(int mv, bool still, int t) { for (; t > 0; t -= 500) { us += 500000; battery_feed(mv, still, us / 1000); } }
static int settled(int mv) { reads(mv, true, 60000); return battery_percent(); }
lv_obj_t *find(lv_obj_t *o, const char *text)    // the label that says it
{
    if (lv_obj_check_type(o, &lv_label_class) && !strcmp(lv_label_get_text(o), text)) return o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) { lv_obj_t *f = find(lv_obj_get_child(o, i), text); if (f) return f; }
    return NULL;
}
static bool row(const char *name, int i)                // a menu row: 448 x 76 at y = 140 + 84 i
{
    lv_obj_t *l = find(lv_screen_active(), name);
    if (!l) return false;
    lv_area_t a;
    lv_obj_get_coords(lv_obj_get_parent(l), &a);
    return a.x1 == 16 && a.x2 == 463 && a.y1 == 140 + 84 * i && a.y2 == 215 + 84 * i;
}
static void menu_checks(void)
{
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; run(2500);
    screens_command("menu"); run(500);
    check("menu: Drive, Send her, Keyboard route", row("Drive", 0) && row("Send her", 1) && row("Keyboard route", 2));
    check("menu: her version in the corner", find(lv_screen_active(), "fi2.5.7"));
    lv_obj_t *note = find(lv_screen_active(), "from her corner");
    check("  with today's note on the keyboard route", note && lv_obj_get_parent(note) == lv_obj_get_parent(find(lv_screen_active(), "Keyboard route")));
    cmds = 0; tap(240, 220); run(500); tap(240, 304); run(500); tap(8, 190); run(500);
    check("  between and beside the rows: nothing", face_now() == FACE_MENU && row("Drive", 0) && !sent(CMD_GO));
    tap(240, 178); run(21000); check("Drive opens its screen (no 20 s limit of the menu)", face_now() == FACE_MENU && !find(lv_screen_active(), "Send her") && !sent(CMD_GO));
    screens_command("auto"); run(500); screens_command("menu"); run(500);
    tap(240, 262); run(500); check("Send her opens its screen, no eyes", face_now() == FACE_NONE && !sent(CMD_GO));
    screens_command("auto"); run(500); screens_command("menu"); run(500);
    tap(240, 346); run(300); check("Keyboard route = go 1", sent(CMD_GO) == 1 && cmd[cmds - 1][1] == 1 && face_now() == FACE_IDLE);
    body = (body_t){0}; run(500);
}
// a screen of the sim's own: what screens.c does with the new kind, whatever the real ones become
static struct { int opens, taps, ticks, closes, touches, btn; lv_point_t at; bool eats; int redraw, shut; } pr;    // redraw / shut: once, from its 1 tap, 2 tick, 3 touch
static const screen_t PROBE, PROBE2;
static void probe_open(void)
{
    lv_obj_t *s = sheet_new(&PROBE, FACE_NONE), *b = box(s, 40, 200, 100, 80, 8, TH.surface);
    label(b, 0, 0, "probe", lv_font_get_default(), TH.eye, 0);
    set_btn(NBTN - 1, b, TH.surface);
    pr.opens++;
}
static void probe_acts(int from)
{
    if (pr.redraw == from) { pr.redraw = 0; probe_open(); }
    if (pr.shut == from) { pr.shut = 0; sheet_close(); }
}
static void probe_tap(int b, lv_point_t p) { pr.taps++; pr.btn = b; pr.at = p; probe_acts(1); }
static void probe_tick(void) { pr.ticks++; probe_acts(2); }
static void probe_closed(void) { pr.closes++; sheet_close(); }        // (closing again from in here: harmless)
static bool probe_touch(void) { pr.touches++; probe_acts(3); return pr.eats; }
static void bare_open(void) { sheet_new(&PROBE2, FACE_MENU); }
static const screen_t PROBE = {probe_open, probe_tap, probe_tick, probe_closed, probe_touch}, PROBE2 = {.open = bare_open};
static void later(lv_timer_t *t) { probe_open(); }
static void probe_later(int t) { lv_timer_set_repeat_count(lv_timer_create(later, t, NULL), 1); }
static void idle_body(void) { body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; }
static void frame_checks(void)
{
    idle_body(); run(2500); cmds = 0;
    probe_open(); run(100); check("new screen: its eyes", face_now() == FACE_NONE && find(lv_screen_active(), "probe"));
    tap(90, 240); check("  a tap on its button, nothing of it to her as a tap", pr.taps == 1 && pr.btn == NBTN - 1 && sent(CMD_TOUCH) == 1);
    run(500); tap(300, 40); tap(300, 40); run(600); check("  taps beside = -1, two quick ones are two, no menu", pr.taps == 3 && pr.btn == -1 && pr.at.x == 300 && pr.at.y == 40 && !sent(CMD_TAP) && face_now() == FACE_NONE);
    swipe(240, 100, 0, 250); swipe(240, 400, 0, -250); swipe(400, 120, -250, 0); run(300); check("  swipes don't close it or count", pr.taps == 3 && !pr.closes && face_now() == FACE_NONE);
    int n = pr.ticks; run(600); check("  ticks every 60 ms", pr.ticks - n >= 9 && pr.ticks - n <= 11);
    n = pr.touches; pt.x = 90; pt.y = 240; fingers = 1; run(40); check("  hears of a finger as it lands", pr.touches == n + 1); run(1000); check("  once", pr.touches == n + 1); fingers = 0; run(60);
    pr.taps = 0; cmds = 0; pr.eats = true; tap(90, 240); check("finger it dealt with: no tap, nothing to her", !pr.taps && !cmds);
    mapi.nav = NAV_GOING; tap(90, 240); check("  also while she plans: its business", mapi.nav == NAV_GOING && !cmds);
    pr.eats = false; tap(90, 240); check("  not dealt with: a touch while she plans stops, no tap", mapi.nav == NAV_STOPPED && sent(CMD_STOP) == 1 && !pr.taps);
    mapi = (map_info_t){0};
    body.state = ST_ROUTE; run(300); check("stays open while she moves", !pr.closes && face_now() == FACE_NONE);
    cmds = 0; tap(90, 240); check("  a touch then stops her, that finger is gone", sent(CMD_PAUSE) == 1 && cmds == 1 && !pr.taps);
    cmds = 0; pr.eats = true; tap(90, 240); check("  unless the screen dealt with it", !cmds && !pr.taps); pr.eats = false;
    body.state = ST_DRIVE; run(300); body.state = ST_STOPPED; run(300); body.state = ST_IDLE; run(300); body = (body_t){0}; run(300);
    check("  driven, stopped, idle, offline: still there", !pr.closes && face_now() == FACE_NONE);
    idle_body(); run(300); body.state = ST_LOWBATT; run(300); check("low battery closes it", pr.closes == 1 && face_now() == FACE_LOW && !find(lv_screen_active(), "probe"));
    n = pr.ticks; run(300); check("  no more ticks", pr.ticks == n);
    idle_body(); run(2500);
    probe_open(); pr.closes = 0; probe_open(); run(100); check("drawing itself anew: not closed", !pr.closes && find(lv_screen_active(), "probe"));
    sheet_close(); run(100); check("sheet_close: closed once", pr.closes == 1 && face_now() == FACE_IDLE && hit((lv_point_t){90, 240}) == -1);
    sheet_close(); check("  nothing open: nothing to tell", pr.closes == 1);
    probe_open(); screens_command("status"); run(100); check("another sheet over it: closed", pr.closes == 2 && face_now() == FACE_STATUS);
    probe_later(200); run(400); check("opens itself from a timer over another sheet", face_now() == FACE_NONE && find(lv_screen_active(), "probe") && !find(lv_screen_active(), "Bottle"));
    bare_open(); run(600); tap(90, 240); run(100); check("another screen over it: closed; a screen with only open() is fine", pr.closes == 3 && face_now() == FACE_MENU);
    screens_command("auto"); run(300); probe_later(200); run(400); check("and from a timer with none open", face_now() == FACE_NONE);
    fingers = 3; run(2300); fingers = 0; run(500); check("three fingers over it = debug, closed", pr.closes == 4 && find(lv_screen_active(), "debug"));
    screens_command("auto"); run(2500);
    pr.taps = 0; cmds = 0; probe_later(100); pt.x = 90; pt.y = 240; fingers = 1; run(250); fingers = 0; run(700);
    check("opens under a finger: that finger taps nothing", face_now() == FACE_NONE && !pr.taps);
    screens_command("auto"); run(2500); cmds = 0; tap(100, 240); probe_open(); run(900); check("a single tap not sent yet: no emote over it", !sent(CMD_TAP));
    screens_command("tour"); probe_open(); run(4000); check("opening ends the demo trip", face_now() == FACE_NONE);
    sheet_close(); run(4000); check("  for good", face_now() == FACE_IDLE);
    static const uint8_t ST[] = {ST_ROUTE, ST_STOPPED};
    for (int i = 0; i < 2; i++) {
        screens_command("menu"); run(300); body.state = ST[i]; run(300); check("the menu still closes when she moves or stops", !find(lv_screen_active(), "Send her")); idle_body(); run(2500);
        screens_command("settings"); run(300); body.state = ST[i]; run(300); check("  so does settings", !find(lv_screen_active(), "Volume")); idle_body(); run(2500);
    }
    body = (body_t){0}; run(500);
}
// what's drawn: every object's place, colours and words, and what lies under them. Not the eyes: they blink as they like
static unsigned look(lv_obj_t *o)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    bool words = lv_obj_check_type(o, &lv_label_class), on = lv_obj_get_style_bg_opa(o, 0), edge = lv_obj_get_style_border_width(o, 0);
    const uint32_t v[] = {a.x1, a.y1, a.x2, a.y2, lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN), on ? lv_color_to_u32(lv_obj_get_style_bg_color(o, 0)) : 0,
                          edge ? lv_color_to_u32(lv_obj_get_style_border_color(o, 0)) : 0, words ? lv_color_to_u32(lv_obj_get_style_text_color(o, 0)) : 0};
    unsigned h = 5381;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++) h = h * 33 ^ v[i];
    for (const char *s = words ? lv_label_get_text(o) : ""; *s; s++) h = h * 33 ^ (uint8_t)*s;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) h = h * 33 ^ look(lv_obj_get_child(o, i));
    return h;
}
static uint16_t px(uint32_t c) { return (c >> 19) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); }
static int anew;                                        // the probe's own draw()
static void probe_draw(void) { anew++; probe_open(); }
static const screen_t PROBE3 = {.open = bare_open, .draw = probe_draw};
static void theme_checks(void)                          // the theme changes from a phone while something is open
{
    static const char *const OPEN[] = {"close", "menu", "status", "settings", "themes", "debug", "delivery"};
    six_t six = {{{0xF0, 0xF4, 0xFF}, {0x20, 0x30, 0x80}, {0xC8, 0xD0, 0xE8}, {0xA0, 0x20, 0x60}, {0x10, 0x90, 0x50}, {0xD0, 0x40, 0x10}}};
    idle_body(); screens_command("auto"); run(2500);
    for (int i = 0; i < 7; i++) {
        char w[80], f[40];
        screens_command("theme appy"); run(200); screens_command(OPEN[i]); run(600);
        unsigned was = look(lv_screen_active());
        face_t f0 = face_now();
        themes_try(&six); run(70);
        uint16_t bg = fb[470 * 480 + 470];
        run(600); snprintf(f, sizeof f, "try-%s", OPEN[i]); shot(f);
        unsigned here = look(lv_screen_active());
        screens_command(OPEN[i]); run(600);             // opened in the new colours: that's how it has to look
        bool same = i == 6 || here == look(lv_screen_active());                 // (its seconds run on)
        snprintf(w, sizeof w, "a theme is tried, open: %s", OPEN[i]);
        check(w, same && here != was && face_now() == f0 && TH.own && (bg == px(TH.bg) || i == 6));
        themes_end(); run(600); snprintf(w, sizeof w, "  over: as it was");
        check(w, i == 6 || look(lv_screen_active()) == was);
    }
    screens_command("delivery"); run(10000); themes_try(&six); run(300); themes_end(); run(300);
    check("her countdown goes on", find(lv_screen_active(), "0:20")); screens_command("auto"); run(600);
    screens_command("menu"); for (int i = 0; i < 12; i++) { six.c[1][0]++; themes_try(&six); run(1500); } check("the menu stays while a phone picks colours", find(lv_screen_active(), "Drive"));
    themes_end(); run(21000); check("  and then goes away as always", !find(lv_screen_active(), "Drive"));
    pt.x = 240; pt.y = 216; screens_command("settings"); run(300); fingers = 1; run(200); themes_try(&six); run(200); pt.x = 400; run(100); fingers = 0; run(100);
    check("a finger on a bar keeps it", settings_get().volume == 85 && find(lv_screen_active(), "85 %")); settings_volume(100, false); screens_command("auto"); run(300);
    pt.x = 90; pt.y = 240; probe_open(); run(300); pr.opens = pr.closes = pr.taps = 0; fingers = 1; run(100); themes_end(); run(100); fingers = 0; run(100);
    check("a new screen: opened again in them, not closed, the finger still taps", pr.opens == 1 && !pr.closes && pr.taps == 1); sheet_close(); run(300);
    sheet_new(&PROBE3, FACE_NONE); run(100); themes_try(&six); run(200); check("  with a draw() of its own: that one", anew == 1); sheet_close();
    themes_end(); run(61000); settings_light(100); run(100); run(61000); check("dimmed", light == 30);
    themes_try(&six); run(200); check("  a new colour wakes her", light == 100); run(1000); bool there = TH.own && fb[470 * 480 + 470] == px(TH.bg);
    run(5000); check("the phone has gone: her own colours after 5 s", there && fb[470 * 480 + 470] == px(TH.bg) && !TH.own);
    screens_command("tour"); themes_try(&six); run(200); check("the demo's words too", lv_color_eq(lv_obj_get_style_text_color(find(lv_screen_active(), "demo"), 0), lv_color_hex(TH.caution)) && TH.own);
    themes_end(); screens_command("auto"); screens_command("theme appy"); run(600); body = (body_t){0}; run(500);
}
static void finger(int x, int y, int t) { pt.x = x; pt.y = y; fingers = 1; run(t); }
static void lift(void) { fingers = 0; run(60); }
static bool booped(void) { return face_now() == FACE_BOOP_L || face_now() == FACE_BOOP_R; }
static void again_checks(void)
{
    idle_body(); screens_command("auto"); run(2500); pr.eats = false;
    // the second tap of a double tap belongs to what was there before
    tap(300, 40); probe_open(); pr.taps = 0; tap(90, 240); check("a double tap's second tap doesn't reach a screen just opened", !pr.taps);
    run(500); tap(90, 240); tap(90, 240); tap(90, 240); check("  later quick taps all count", pr.taps == 3);
    run(500); probe_open(); pr.taps = 0; tap(90, 240); tap(90, 240); check("  also right after it drew itself anew", pr.taps == 2);
    pr.taps = 0; run(500); pr.redraw = 1; tap(90, 240); tap(90, 240); check("  and when a tap makes it draw anew", pr.taps == 2);
    // drawing anew leaves the finger alone
    run(500); pr.taps = 0; finger(90, 240, 100); probe_open(); run(60); lift(); check("redraw under a finger: it still taps", pr.taps == 1);
    run(500); pr.taps = 0; pr.closes = 0; pr.redraw = 1; tap(90, 240); run(100); check("anew from its tap: once, not closed", pr.taps == 1 && !pr.closes && find(lv_screen_active(), "probe"));
    run(500); pr.taps = 0; finger(90, 240, 100); pr.redraw = 2; run(120); lift(); check("anew from its tick, finger down: not closed, it still taps", !pr.redraw && pr.taps == 1 && !pr.closes);
    run(500); pr.taps = 0; pr.redraw = 3; tap(90, 240); check("anew from its touch: it still taps", !pr.redraw && pr.taps == 1 && !pr.closes);
    run(500); pr.taps = 0; pr.redraw = 3; pr.eats = true; tap(90, 240); check("  dealt with: it doesn't", !pr.redraw && !pr.taps); pr.eats = false;
    // a screen that closes itself takes the finger with it
    run(500); cmds = 0; pr.shut = 1; tap(90, 240); run(100); check("closes from its tap", pr.closes == 1 && face_now() == FACE_IDLE && !find(lv_screen_active(), "probe"));
    run(900); probe_open(); run(500); finger(90, 240, 100); pr.shut = 2; run(120); lift(); check("closes from its tick, finger down: no boop", pr.closes == 2 && !booped());
    run(600); check("  nothing told to her on the lift either", !sent(CMD_TAP));
    run(900); probe_open(); run(500); finger(240, 400, 100); pr.shut = 2; run(120);
    for (int y = 400; y >= 150; y -= 25) finger(240, y, 20);
    lift(); run(300); check("  no swipe up to Status", face_now() == FACE_IDLE && !find(lv_screen_active(), "Bottle"));
    probe_open(); run(500); cmds = 0; pr.shut = 3; tap(90, 240); check("closes from its touch: no boop", face_now() == FACE_IDLE); run(900); check("  no emote", !sent(CMD_TAP));
    probe_open(); run(500); cmds = 0; body.state = ST_ROUTE; run(100); pr.shut = 3; tap(90, 240); check("  while she moves, not dealt with: she still stops", sent(CMD_PAUSE) == 1); idle_body(); run(2500);
    cmds = 0; tap(100, 240); check("the next finger is as ever", booped()); run(900); check("  emote and all", sent(CMD_TAP) == 1);
    // a screen arrives under a finger that's on a bar
    screens_command("settings"); run(500); settings_volume(100, false); finger(240, 216, 100); pr.taps = 0; probe_open(); run(100); finger(400, 216, 700); lift();
    check("screen arrives under a bar's finger: the bar lets go", settings_get().volume == 50 && !pr.taps && face_now() == FACE_NONE);
    sheet_close(); settings_volume(100, false); run(2500);
    // coming back wakes her screen
    run(61000); int dim = light; probe_open(); run(100); check("a new screen wakes a dimmed screen", dim == 30 && light == 100);
    sheet_close(); body = (body_t){0}; run(500);
}
static void free_checks(void)
{
    idle_body(); screens_command("auto"); run(2500); check("free: nothing open", sheet_free());
    static const char *C[] = {"menu", "status", "settings", "themes", "bubble", "delivery", "debug", "tour"};
    for (int i = 0; i < 8; i++) {
        char f[40]; snprintf(f, 40, "  not with %s", C[i]);
        screens_command(C[i]); run(100); check(f, !sheet_free());
        screens_command("auto"); run(100);
    }
    probe_open(); run(100); check("  not with a screen open", !sheet_free()); sheet_close(); check("  free again once closed", sheet_free());
    body.state = ST_LOWBATT; run(300); check("  not on a low battery", !sheet_free());
    body.state = ST_ROUTE; run(300); check("  driving is no reason", sheet_free());
    body = (body_t){.state = ST_LOWBATT}; run(300); check("  nor is an old state of a body that's gone", sheet_free());
    body = (body_t){0}; run(500);
}
// ---- own themes: every screen in hard ones, and her Theme tab with up to 13 ----
static const struct { const char *name; six_t six; } HARD[WEARS - THEME_N] = {       // background, eyes, menus, buttons, accent, warnings
    {"eyes",  {{{0x20, 0x28, 0x60}, {0x20, 0x28, 0x60}, {0x38, 0x40, 0x80}, {0xF0, 0xC0, 0x30}, {0x28, 0x30, 0x68}, {0x30, 0x20, 0x60}}}},     // eyes, accent and warnings (nearly) the background
    {"menus", {{{0x00, 0x00, 0x00}, {0xFF, 0xFF, 0xFF}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x40, 0xE0, 0xC0}, {0xFF, 0xB0, 0x40}}}},     // menus and buttons = background
    {"light", {{{0xF4, 0xF1, 0xEA}, {0x1B, 0x1B, 0x1B}, {0xFF, 0xFF, 0xFF}, {0x1B, 0x1B, 0x1B}, {0xFF, 0xE0, 0x40}, {0xF8, 0xD8, 0xB0}}}},     // and a light accent on it
    {"red",   {{{0xC0, 0x10, 0x10}, {0xFF, 0xD0, 0xD0}, {0x80, 0x00, 0x00}, {0xFF, 0x50, 0x50}, {0xD0, 0x20, 0x20}, {0xE0, 0x30, 0x10}}}},
    {"grey",  {{{0x80, 0x80, 0x80}, {0x80, 0x80, 0x80}, {0x80, 0x80, 0x80}, {0x80, 0x80, 0x80}, {0x80, 0x80, 0x80}, {0x80, 0x80, 0x80}}}}};
const char *wear(int i)
{
    static const six_t *on;
    theme_t t;
    int k;
    const char *id = theme_at(i < 0 ? 0 : i % THEME_N, &t);
    if (on) { themes_delete(0); on = NULL; }
    if (i >= THEME_N) { on = &HARD[i - THEME_N].six; if (themes_save(255, on, HARD[i - THEME_N].name, &k) != M_OK || k) check("the theme is there", false); id = "own0"; }
    themes_use(id);
    run(100);
    return i >= THEME_N ? HARD[i - THEME_N].name : id;
}
void pick_colours(void)
{
    static uint8_t n;
    n += 8;
    six_t s = {{{n, 0x20, 0x40}, {0xFF, 0xFF, n}, {0x30, n, 0x60}, {0x80, 0x90, n}, {0x10, 0xC0, n}, {0xF0, n, 0x10}}};
    themes_try(&s);
}
static int light_of(uint32_t c) { return (54 * (c >> 16 & 255) + 183 * (c >> 8 & 255) + 19 * (c & 255)) / 256; }
static uint32_t shown(uint16_t p) { return lv_color_to_u32(lv_color_make((p >> 11) * 255 / 31, (p >> 5 & 63) * 255 / 63, (p & 31) * 255 / 31)) & 0xFFFFFF; }
int gap(int x, int y, int u, int v) { return abs(light_of(shown(fb[y * 480 + x])) - light_of(shown(fb[v * 480 + u]))); }
static uint16_t mostly(const lv_area_t *a)              // the colour there's most of: what the words stand on
{
    static int n[65536];
    int best = 0;
    memset(n, 0, sizeof n);
    for (int y = LV_MAX(0, a->y1); y <= LV_MIN(479, a->y2); y++) for (int x = LV_MAX(0, a->x1); x <= LV_MIN(479, a->x2); x++) if (++n[fb[y * 480 + x]] > n[best]) best = fb[y * 480 + x];
    return best;
}
static int lost_words(lv_obj_t *o)
{
    bool word = lv_obj_check_type(o, &lv_label_class), line = lv_obj_check_type(o, &lv_line_class);
    int n = 0;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return 0;
    if (line || (word && *lv_label_get_text(o) && lv_obj_get_style_text_opa(o, 0))) {
        lv_area_t a;
        lv_obj_get_coords(line ? lv_obj_get_parent(o) : o, &a);      // (a small line is most of its own place)
        uint32_t c = lv_color_to_u32(line ? lv_obj_get_style_line_color(o, 0) : lv_obj_get_style_text_color(o, 0)) & 0xFFFFFF, on = shown(mostly(&a));
        if (abs(light_of(c) - light_of(on)) < READS) { printf("     %06X on %06X: %s\n", (unsigned)c, (unsigned)on, word ? lv_label_get_text(o) : "a line"); n++; }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) n += lost_words(lv_obj_get_child(o, i));
    return n;
}
void seen(const char *screen, int i)
{
    char f[60];
    theme_t t;
    const char *name = i < THEME_N ? theme_at(i, &t) : HARD[i - THEME_N].name;
    lv_refr_now(NULL);
#ifdef ALL_PICTURES
    snprintf(f, sizeof f, "wear-%s-%s", name, screen); shot(f);
#endif
    snprintf(f, sizeof f, "%s, theme %s: every word can be read", screen, name);
    if (i >= THEME_N) check(f, !lost_words(lv_screen_active()));
}
static bool any(int x0, int y0, int x1, int y1)         // something there that can be seen against its corner
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (gap(x0, y0, x, y) >= READS) return true;
    return false;
}
static void wears(void)
{
    static const char *const SHEET[] = {"menu", "status", "settings", "themes", "debug", "delivery"};
    char f[80];
    for (int i = WEAR_FROM; i < WEARS; i++) {
        const char *name = wear(i);
        bool own = i >= THEME_N;
#define OWN(what, ok) do { if (own) { snprintf(f, sizeof f, "  %s: %s", name, what); check(f, ok); } } while (0)
        idle_body(); settings_volume(60, false); settings_light(30); settings_wait(8); screens_command("auto"); run(2500);
        for (int k = 0; k < 6; k++) { screens_command(SHEET[k]); run(1500); seen(SHEET[k], i);
            if (k == 1) OWN("the tab that's on, its dot", gap(40, 55, 40, 62) >= READS);
            if (k == 2) {
                OWN("volume and brightness: how far", gap(100, 190, 440, 190) >= READS && gap(100, 296, 440, 296) >= READS && gap(100, 430, 440, 430) >= READS);
                OWN("sleep switched on: its track, its knob", gap(374, 366, 360, 366) >= READS && gap(421, 366, 395, 366) >= READS);
                settings_sleep(false); run(600); seen("settings-off", i);
                OWN("  off", gap(435, 366, 445, 366) >= READS && gap(391, 366, 419, 366) >= READS); settings_sleep(true);
            }
            if (k == 5) { run(8000); seen("delivery-later", i); OWN("the time that's left", gap(472, 300, 460, 300) >= READS && gap(472, 300, 7, 300) >= 40); }
        }
        settings_volume(0, false); screens_command("settings"); run(600); seen("settings-mute", i); OWN("volume off: its bar is still there", any(8, 158, 471, 222));
        body = (body_t){0}; screens_command("status"); run(600); seen("status-offline", i);
        screens_command("auto"); run(1000); screens_command("bubble"); run(700); seen("bubble", i); OWN("the bubble, its words", gap(100, 90, 20, 90) >= READS && any(90, 60, 390, 130));
        screens_command("auto"); run(6000); screens_command("tour"); run(300); seen("tour", i);
        screens_command("low"); run(1500); seen("low", i); OWN("the battery sign", any(370, 36, 446, 80));
        screens_command("edge"); run(1500); seen("edge", i); OWN("the edge", any(76, 418, 404, 434));
        screens_command("startled"); run(1500); seen("startled", i); OWN("?!", any(360, 30, 460, 110));
        screens_command("arrived"); run(1500); seen("arrived", i); OWN("a star", any(20, 30, 110, 120));
        idle_body(); body.state = ST_UPDATE; body.mv = 7600; run(4000); seen("asleep", i);
        OWN("asleep: her battery's level", gap(150, 397, 150, 380) >= READS && gap(150, 397, 350, 397) >= 40 && gap(350, 397, 350, 380) >= 15);
        idle_body(); screens_command("auto"); run(1000);
    }
#undef OWN
    wear(-1); settings_light(100); settings_volume(100, false); settings_wait(3); run(300);
}
// plugged in, as she shows it
static int bar_end(void)                                // how far the bar under her sleeping eyes is filled: the last column like its start
{
    int x = 125;
    while (x < 356 && gap(125, 397, x, 397) < 12) x++;
    return x;
}
static void charging_checks(void)
{
    idle_body(); body.mv = 7600; screens_command("auto"); run(70000);
    check("on her battery: no bolt", !battery_charging() && !any(388, 30, 440, 92));
    char pct[8]; screens_command("status"); run(600); snprintf(pct, 8, "%d", battery_percent()); check("  status: On battery, her %", find(lv_screen_active(), "On battery") && find(lv_screen_active(), pct));
    body.mv = 8000; run(15000); check("plugged in: status says Charging", find(lv_screen_active(), "Charging") && !find(lv_screen_active(), "On battery"));
    check("  and no number, it'd be the charger's", find(lv_screen_active(), "\xE2\x80\x93") && (snprintf(pct, 8, "%d", battery_percent()), !find(lv_screen_active(), pct))); shot("status-charging");
    screens_command("auto"); run(1500); check("  a bolt beside her eyes", any(388, 30, 440, 92)); shot("charging");
    screens_command("low"); run(1500); check("  not over the battery sign", any(370, 36, 446, 80)); shot("charging-low"); screens_command("auto");
    screens_command("asleep"); run(1500); shot("charging-asleep");
    int lo = 480, hi = 0, back = 0, was = bar_end(), jumps = 0;
    for (int i = 0; i < 150; i++) {                     // 6 s
        run(40); int e = bar_end(); lo = LV_MIN(lo, e); hi = LV_MAX(hi, e);
        if (e < was - 100) back++; else if (e < was - 3) jumps++;
        was = e;
    }
    check("asleep: her bar fills from the left to the end, over and over", lo < 170 && hi > 340 && back >= 2); check("  never backwards in between", !jumps);
    body.mv = 7600; run(15000); lo = 480; hi = 0;
    for (int i = 0; i < 100; i++) { run(40); int e = bar_end(); lo = LV_MIN(lo, e); hi = LV_MAX(hi, e); }
    check("pulled out while asleep: her level again, still", hi - lo <= 1 && abs(lo - (120 + 240 * battery_percent() / 100)) <= 6);
    screens_command("auto"); run(1500); check("  awake: no bolt", !any(388, 30, 440, 92));
    body = (body_t){0}; run(1500);
}
// her Theme tab. Slots 0..5: two in a row, from the top
static lv_obj_t *tile_in(lv_obj_t *o, const char *name, int x, int y)
{
    lv_area_t a;
    if (lv_obj_check_type(o, &lv_label_class) && !strcmp(lv_label_get_text(o), name)) {
        lv_obj_get_coords(lv_obj_get_parent(o), &a);
        return a.x1 == x && a.y1 == y && lv_area_get_width(&a) == 220 && lv_area_get_height(&a) == 104 ? lv_obj_get_parent(o) : NULL;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) { lv_obj_t *f = tile_in(lv_obj_get_child(o, i), name, x, y); if (f) return f; }
    return NULL;
}
static lv_obj_t *tile(const char *name, int slot) { return tile_in(lv_screen_active(), name, 16 + 228 * (slot % 2), 136 + 112 * (slot / 2)); }      // NULL = it isn't there
static lv_obj_t *begins(lv_obj_t *o, const char *text)  // (a name that's cut is changed in its label)
{
    if (lv_obj_check_type(o, &lv_label_class) && !strncmp(lv_label_get_text(o), text, strlen(text))) return o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) { lv_obj_t *f = begins(lv_obj_get_child(o, i), text); if (f) return f; }
    return NULL;
}
static bool marked(const char *name, int slot) { lv_obj_t *b = tile(name, slot); return b && lv_obj_get_style_border_width(b, 0) == 4; }
static int tiles(void) { int n = 0; for (int i = 0; i < 6; i++) n += hit((lv_point_t){120 + 228 * (i % 2), 190 + 112 * (i / 2)}) >= 0; return n; }
static bool dots(void) { lv_area_t a = {180, 466, 300, 478}; uint16_t m = mostly(&a); for (int y = 466; y < 479; y++) for (int x = 180; x < 300; x++) if (fb[y * 480 + x] != m) return true; return false; }
static void tap_tile(int slot) { tap(120 + 228 * (slot % 2), 190 + 112 * (slot / 2)); run(600); }
static void left(void) { swipe(400, 110, -250, 0); run(500); }      // (between the tabs and the tiles or bars)
static void right(void) { swipe(100, 110, 250, 0); run(500); }
static bool in_settings(void) { return find(lv_screen_active(), "Volume"); }
static int add(int n, const char *name)                 // another one of her own, no two alike
{
    int k = -1;
    six_t s = {{{20 * n, 60, 90}, {250, 250, 20 * n}, {50, 40 + 20 * n, 60}, {200, 90, 20 * n}, {250 - 20 * n, 200, 30}, {250, 120, 20 * n}}};
    return themes_save(255, &s, name, &k) == M_OK ? k : -1;
}
// ---- a redraw longer than a tap: nothing a finger did in there is lost ----
static int lands, lifts, tips; static lv_point_t where[9];
static void count(lv_event_t *e)
{
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED && lands < 9) lv_indev_get_point(lv_indev_active(), &where[lands]);
    lands += c == LV_EVENT_PRESSED; lifts += c == LV_EVENT_RELEASED;
    if (c == LV_EVENT_PRESSED || c == LV_EVENT_PRESSING) tips = LV_MAX(tips, touch_fingers());
}
static void down(int n, int x, int y, int t) { fingers = n; pt.x = x; pt.y = y; redraws(t); }
static void still(void) { run(1000); lands = lifts = tips = cmds = 0; }
static bool says(const char *s) { return find(lv_screen_active(), s); }
static void gaps(void)
{
    lv_obj_add_event_cb(lv_screen_active(), count, LV_EVENT_ALL, NULL);
    idle_body(); body.state = ST_ROUTE; still(); down(1, 300, 200, 40); down(0, 0, 0, 60); run(30);
    check("a tap while she's drawing, and driving: she stops, once", sent(CMD_PAUSE) == 1 && lands == 1 && where[0].x == 300 && where[0].y == 200);
    run(100); check("  lifted after that", lifts == 1 && lands == 1 && sent(CMD_PAUSE) == 1);
    idle_body(); run(2000); SCREEN_DRIVE.open(); still(); down(1, 240, 180, 30); down(0, 0, 0, 40); down(1, 240, 180, 30); down(0, 0, 0, 30); run(200);
    check("two taps in one redraw: both count", lands == 2 && lifts == 2 && says("20")); sheet_close();
    still(); down(1, 100, 300, 30); down(0, 0, 0, 30); down(1, 380, 100, 30); down(0, 0, 0, 30); run(200);
    check("  each at its own place", lands == 2 && where[0].x == 100 && where[0].y == 300 && where[1].x == 380 && where[1].y == 100); screens_command("auto");
    still(); fingers = 1; pt.x = 100; pt.y = 300; run(300); down(0, 0, 0, 30); down(1, 380, 100, 30); run(50); bool split = lands == 2 && lifts == 1; run(300); fingers = 0; run(60);
    check("lifted and landed again between two reads: two touches, not a long one", split && lands == 2 && lifts == 2 && where[1].x == 380);
    still(); down(1, 240, 240, 100); run(20); redraws(100); run(1000); redraws(300); check("a long press with redraws in it: one", lands == 1 && !lifts && touch_fingers() == 1); fingers = 0; run(700);
    check("  no tap when it ends, or later", lands == 1 && lifts == 1 && !sent(CMD_TAP));
    still(); for (int i = 0; i < 12; i++) { down(1, 40 * i, 240, 20); down(0, 0, 0, 20); } run(1000); check("12 taps in one redraw: the first two, and nothing stays down", lands == 2 && lifts == 2 && !touch_fingers()); screens_command("auto");
    // a finger that hasn't been read counts already, a second one that was there briefly is seen with its touch
    still(); down(1, 240, 240, 30); down(0, 0, 0, 10); bool one = touch_fingers() == 1; run(100); check("a tap not read yet is a finger on her, then no more", one && !touch_fingers());
    SCREEN_DRIVE.open(); still(); down(1, 240, 180, 15); down(2, 240, 180, 20); down(1, 240, 180, 15); down(0, 0, 0, 20); run(300); check("two fingers on an arrow in one redraw: no tap, as ever", lands == 1 && tips == 2 && !says("10"));
    still(); fingers = 1; run(25); down(2, 240, 180, 30); down(0, 0, 0, 20); run(300); check("  the second one only after the first was read", lands == 1 && !says("10")); sheet_close();
    // three fingers for 2 s
    still(); fingers = 3; run(1000); redraws(1100); run(60); check("three fingers for 2 s, half of it she draws: debug", says("debug")); fingers = 0; run(200); screens_command("auto");
    still(); fingers = 3; run(1000); redraws(400); down(0, 0, 0, 40); down(3, 240, 240, 700); run(100); check("  lifted for a moment while she draws: not yet", !says("debug")); run(1400); check("    2 s after that", says("debug")); fingers = 0; run(200); screens_command("auto");
    still(); fingers = 3; run(1000); fingers = 2; run(15); fingers = 3; run(1100); check("  the chip loses one for a moment: still", says("debug")); fingers = 0; run(200); screens_command("auto");
    still(); fingers = 3; run(1000); fingers = 2; run(300); fingers = 3; run(1100); check("  one lifted for longer: not", !says("debug")); fingers = 0; run(200); screens_command("auto");
    // the chip itself: no news for 250 ms
    latch_t l = {0}; latch_seen(&l, 1, 50, 60, 1000); latch_read(&l, 1000); latch_quiet(&l, 1250); bool yet = latch_read(&l, 1250).down; latch_quiet(&l, 1251); finger_t f = latch_read(&l, 1290); latch_read(&l, 1300);
    check("no news of a finger for 250 ms: gone, where it was", yet && !f.down && f.x == 50 && f.y == 60 && !latch_fingers(&l));
    latch_seen(&l, 1, 70, 80, 2000); latch_quiet(&l, 2300); f = latch_read(&l, 2310); check("  lost before it was read: still a touch", f.down && f.x == 70 && !latch_read(&l, 2340).down);
    lv_obj_remove_event_cb(lv_screen_active(), count); screens_command("auto"); body = (body_t){0}; run(2500);
}
// ---- old touches: every turn of LVGL's comes T ms after the last, she draws all of it in between, and the touch task goes on. Nothing she's
// sent may start her, or make her carry on, for a finger that couldn't know ----
const int TS[8] = {20, 50, 80, 110, 140, 170, 200, 300};
static const finger_at *script; static int script_n; static int64_t script_us; static void (*world)(int t);
static void stage(void)                                 // every 5 ms: the fingers of the script, and what she does
{
    int t = (us - script_us) / 1000 - 5;                // (the first step counts as 0)
    for (int i = 0; i < script_n; i++) if (t >= script[i].at && t < script[i].at + 5) { fingers = script[i].n; pt.x = script[i].x; pt.y = script[i].y; }
    if (world) world(t);
}
void play(int T, int phase, const finger_at *f, int n, int ms, void (*w)(int t))
{
    starts = cmds = 0; script = f; script_n = n; world = w; script_us = us; acts = stage;
    redraws(phase);
    for (drawing = T; us - script_us < ms * 1000LL;) { int64_t t = us; lv_obj_invalidate(lv_screen_active()); lv_timer_handler(); if (us == t) redraws(T); }
    drawing = 0; acts = NULL; fingers = 0; run(600);
}
static int pause_at;                                    // when her first PAUSE went out, -1 = not yet
static void asks(int t) { if (t >= 450 && !body.waiting) { body.waiting = true; body.asked = us / 1000; } }
static void asks_early(int t) { if (t >= 250 && !body.waiting) { body.waiting = true; body.asked = us / 1000; } }
static void halts(int t) { if (pause_at < 0 && sent(CMD_PAUSE)) pause_at = t; if (pause_at >= 0 && t >= pause_at + 100) body.state = ST_IDLE; }
static void drags(int t) { if (t % 60 < 5) pick_colours(); }
static int stops_(void) { int n = 0; for (int i = 0; i < cmds; i++) n += cmd[i][0] == CMD_PAUSE && !cmd[i][1]; return n; }
#define TAP(at, x, y) {at, 1, x, y}, {(at) + 60, 0, x, y}
#define PLAY(f, ms, w) play(T, ph, f, sizeof f / sizeof *f, ms, w)
static void late(void)
{
    static const finger_at ONE[] = {TAP(0, 240, 180)}, THREE[] = {TAP(0, 240, 180), TAP(200, 240, 180), TAP(400, 240, 180)}, LATER[] = {TAP(0, 240, 180), TAP(1500, 240, 180)},
        LOST[] = {{0, 1, 240, 180}, {300, 0, 240, 180}, {310, 1, 242, 181}, {900, 0, 240, 180}}, TWO[] = {TAP(0, 240, 180), TAP(120, 240, 180)}, QUICK[] = {{0, 1, 240, 180}, {50, 0}, {90, 1, 240, 180}, {140, 0}},
        HALT[] = {TAP(0, 240, 180), TAP(100, 240, 180)}, MENU[] = {TAP(0, 240, 346), TAP(120, 240, 346), TAP(240, 240, 346)};
    for (int i = 0; i < 8; i++) {
        int T = TS[i], n = 0, one = 0, three = 0, later = 0, lost = 0, menu = 0, quick = 0, row_ = 0, halt = 0, third = 0, tapped = 0, up = 0, upup = 0, colours = 0;
        char f[120];
        for (int ph = 0; ph < T; ph += 10) {
            n++;
#define ROUTE() do { screens_command("auto"); idle_body(); body.state = ST_ROUTE; body.speed = 100; run(700); } while (0)
#define STANDS() do { screens_command("auto"); idle_body(); run(3600); } while (0)
            ROUTE(); PLAY(ONE, 1000, NULL); one += stops_() == 1 && !starts;
            ROUTE(); PLAY(THREE, 2500, asks); three += stops_() >= 1 && !starts;
            ROUTE(); PLAY(LATER, 3500, asks); later += stops_() == 1 && starts == 1 && cmd[1][0] == CMD_PAUSE && cmd[1][1] == 1;
            ROUTE(); PLAY(LOST, 2000, asks_early); lost += stops_() == 1 && !starts;
            STANDS(); PLAY(TWO, 2000, NULL); menu += says("Keyboard route") && !starts;
            STANDS(); PLAY(QUICK, 2000, NULL); quick += says("Keyboard route") && !starts;
            STANDS(); PLAY(ONE, 2500, NULL); tapped += sent(CMD_TAP) == 1 && starts == 1;
            STANDS(); screens_command("menu"); run(600); PLAY(TWO, 4000, NULL); row_ += !starts && says("Tap, then hands off");
            STANDS(); PLAY(MENU, 3000, NULL); third += !starts;
            STANDS(); SCREEN_DRIVE.open(); body.state = ST_ROUTE; body.speed = 100; run(700); pause_at = -1; PLAY(HALT, 5000, halts); halt += stops_() >= 1 && !starts;
            STANDS(); SCREEN_DRIVE.open(); run(600); play(T, ph, ONE, 2, 900, NULL); bool ten = says("10"); run(2500); up += ten && starts == 1;
            STANDS(); SCREEN_DRIVE.open(); run(600); play(T, ph, TWO, 4, 900, NULL); ten = says("20"); run(2500); upup += ten && starts == 1;
            STANDS(); SCREEN_DRIVE.open(); run(600); play(T, ph, TWO, 4, 900, drags); ten = says("20"); run(2500); colours += ten && starts == 1; themes_end();
        }
#define CHECK(what, ok) do { snprintf(f, sizeof f, "  T %3d: %s", T, what); check(f, (ok) == n); } while (0)
        CHECK("one tap stops her", one); CHECK("three taps, \"fi?\" after the third: she stays", three); CHECK("a tap after \"fi?\": she carries on", later); CHECK("the chip loses a finger for 10 ms: one touch", lost);
        CHECK("a double tap on \"Drive\" taps no arrow", row_); CHECK("a second tap that was still meant to stop her taps no arrow", halt); if (T >= 50) CHECK("a third tap as the menu comes: no route", third);
        if (T <= 110) { CHECK("a double tap on her face: the menu", menu); CHECK("  a quick one", quick); CHECK("one tap on her face", tapped); CHECK("one on an arrow: 10 cm, she goes", up); CHECK("two: 20 cm", upup); CHECK("  also while a phone picks colours", colours); }
    }
    latch_t l = {0}; latch_seen(&l, 1, 9, 9, 100); latch_seen(&l, 0, 0, 0, 160); latch_seen(&l, 1, 9, 9, 260); bool a = !latch_read(&l, 300).behind; latch_read(&l, 320); finger_t b = latch_read(&l, 340); check("a landing behind one that wasn't read yet is known as that", a && b.down && b.behind && b.at == 260);
    l = (latch_t){0}; latch_seen(&l, 1, 9, 9, 100); latch_read(&l, 105); latch_seen(&l, 0, 0, 0, 200); a = latch_read(&l, 215).down; latch_seen(&l, 1, 20, 9, 224); b = latch_read(&l, 300); check("gone for 24 ms: the same touch, since it landed", a && b.down && b.at == 100 && !l.waits);
    latch_seen(&l, 0, 0, 0, 400); latch_seen(&l, 1, 90, 9, 424); a = !latch_read(&l, 425).down; b = latch_read(&l, 430); check("  back somewhere else: another one", a && b.down && b.at == 424);
    latch_seen(&l, 0, 0, 0, 500); latch_seen(&l, 1, 90, 9, 536); a = !latch_read(&l, 540).down; b = latch_read(&l, 545); check("  gone for 36 ms: another one", a && b.down && b.at == 536);
    screens_command("auto"); body = (body_t){0}; run(2500);
    sim_drive_late(); sim_send_late();
}
// an update is coming in: nothing of hers may set her off, a stop works as ever
static void update_checks(void)
{
    idle_body(); screens_command("auto"); run(3000); updating = true;
    cmds = starts = 0; tap(100, 240); bool boop = booped(); run(1500); check("an update comes in: a tap on her face, no emote", boop && !starts && !sent(CMD_TAP));
    screens_command("menu"); run(500); cmds = starts = 0; tap(240, 346); run(500);
    check("  Keyboard route: says why not, and stays", !starts && !sent(CMD_GO) && says("Not during\nan update") && says("Keyboard route") && mapi.nav == NAV_NONE); shot("menu-update");
    lv_obj_update_layout(lv_screen_active());
    lv_area_t a = {0}, b = {0}; lv_obj_t *l = find(lv_screen_active(), "Keyboard route"), *m = find(lv_screen_active(), "Not during\nan update");
    if (l && m) { lv_obj_get_coords(l, &a); lv_obj_get_coords(m, &b); } check("    beside its name", b.x1 > a.x2 + 8 && b.x2 <= 440);
    updating = false; run(700); check("  over: as it was", says("from her corner") && !says("Not during\nan update")); cmds = 0; tap(240, 346); run(300); check("    and it goes", sent(CMD_GO) == 1);
    idle_body(); screens_command("auto"); run(3000); updating = true; body.state = ST_ROUTE; run(300); cmds = starts = 0; tap(240, 240); check("  she moves after all: a touch stops her", sent(CMD_PAUSE) == 1 && !starts);
    body.waiting = true; body.asked = us / 1000; run(500); cmds = starts = 0; tap(240, 240); check("    and a second one doesn't make her carry on", sent(CMD_PAUSE) == 1 && !starts);
    updating = false; run(500); cmds = starts = 0; tap(240, 240); check("    after the update it does", starts == 1);
    mapi = (map_info_t){0}; body = (body_t){0}; screens_command("auto"); run(2500);
}
// one tap, then a hand on her that stays: the tap's emote must not go off as the hand lifts
static void hand_after_a_tap(void)
{
    static const int AT[] = {150, 300, 450}, T[] = {20, 110, 300};
    char f[120];
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) {
        int all = 0, n = 0;
        for (int ph = 0; ph < T[k]; ph += 10, n++) {
            finger_at F[] = {{0, 1, 100, 240}, {60, 0}, {AT[i], 1, 240, 200}, {AT[i] + 3000, 0}};
            screens_command("auto"); idle_body(); run(3000 + ph); cmds = starts = 0;
            play(T[k], ph, F, 4, 6000, NULL); all += !sent(CMD_TAP) && !starts;
        }
        snprintf(f, sizeof f, "a tap, a hand on her %d ms after it for 3 s, a redraw takes %d ms: no emote", AT[i], T[k]); check(f, all == n);
    }
    idle_body(); run(3000); cmds = 0; tap(100, 240); run(200); swipe(100, 240, 90, 0); run(1000); check("a tap, then a finger that moves: no emote", !sent(CMD_TAP));
    run(3000); cmds = 0; tap(100, 240); pt.x = 240; fingers = 1; run(700); fingers = 0; run(1000); check("  one let go late: no emote", !sent(CMD_TAP));
    run(3000); cmds = 0; tap(100, 240); redraws(1100); run(1000); check("a tap, then she's busy drawing for over a second: too late for an emote", !sent(CMD_TAP));
    run(3000); cmds = 0; tap(100, 240); run(1000); check("  and the next tap is one again", sent(CMD_TAP) == 1);
    body = (body_t){0}; run(500);
}
static void pages(void)
{
    static const char *const MINE[8] = {"Mine 1", "C\xC4\x83p\xC8\x99un\xC4\x83", "WWWWWWWWWWWWWWWW", "Mine 4", "Mine 5", "Mine 6", "Mine 7", "Mine 8"};
    idle_body(); screens_command("auto"); themes_use("appy"); run(1000);
    screens_command("themes"); run(600);
    check("5 themes: one page, no dots", tiles() == 5 && !dots() && marked("appy", 0) && tile("appy mono", 1) && tile("fifi", 2) && tile("fifi black", 3) && tile("System", 4));
    left(); check("  a swipe on goes nowhere", tile("appy", 0)); right(); check("  back: Settings", in_settings());
    add(0, MINE[0]); left(); check("6: still one page", tiles() == 6 && !dots() && tile("Mine 1", 5)); tap_tile(5);
    check("  hers is used", !strcmp(theme_name(), "own0") && TH.own && marked("Mine 1", 5)); tap_tile(0); check("  and appy again", !strcmp(theme_name(), "appy") && !TH.own && marked("appy", 0));
    add(1, MINE[1]); run(600); check("a 7th, made on a phone while the tab is open: dots", tiles() == 6 && dots() && tile("appy", 0));
    left(); check("  page 2: without its accents", tiles() == 1 && dots() && tile("Capsuna", 0) && !find(lv_screen_active(), "appy")); left(); check("  that's the last one", tile("Capsuna", 0));
    tap_tile(3); check("  beside it: nothing", !strcmp(theme_name(), "appy")); tap_tile(0); check("  a tap uses that one, the page stays", !strcmp(theme_name(), "own1") && marked("Capsuna", 0) && tiles() == 1);
    right(); check("  a swipe back: page 1", tiles() == 6 && tile("appy", 0) && !marked("appy", 0)); right(); check("  and then Settings", in_settings());
    left(); check("  from there: the page with the one in use", marked("Capsuna", 0)); tap(60, 40); run(300); tap(280, 40); run(600); check("  by its tab as well", marked("Capsuna", 0));
    for (int i = 2; i < 8; i++) add(i, MINE[i]);
    themes_use("system"); run(600); check("13, another one in use from a phone: the page stays", tiles() == 6 && tile("Capsuna", 0) && !marked("Capsuna", 0)); shot("themes-13-page2");
    lv_obj_t *l = tile("Mine 4", 2) ? begins(lv_screen_active(), "WWWW") : NULL;
    check("  a long name ends in ...", l && strstr(lv_label_get_text(l), "...") && lv_obj_get_width(l) <= 176);
    left(); check("  page 3", tiles() == 1 && tile("Mine 8", 0)); shot("themes-13-page3"); left(); check("  the last", tile("Mine 8", 0));
    right(); right(); check("  two back: page 1", marked("System", 4) && tile("Mine 1", 5)); shot("themes-13-page1"); right(); check("  then Settings", in_settings()); left(); check("  the page with System", marked("System", 4));
    static const char *const AT[13] = {"appy", "appy-mono", "fifi", "fifi-black", "system", "own0", "own1", "own2", "own3", "own4", "own5", "own6", "own7"};
    bool all = true;
    for (int i = 0; i < 13; i++) { themes_use("appy"); screens_command("themes"); run(300); for (int k = 0; k < i / 6; k++) left(); tap_tile(i % 6); all &= !strcmp(theme_name(), AT[i]); }
    check("  a tap uses the right one on every page", all);
    for (int i = THEME_N; i < 13; i++) { themes_use(AT[i]); run(200); screens_command("themes"); run(400); char f[40]; snprintf(f, sizeof f, "  13 tiles in %s: names can be read", AT[i]); check(f, !lost_words(lv_screen_active())); }
    // a phone tries colours meanwhile
    themes_use("own2"); run(200); screens_command("themes"); run(300); left(); for (int i = 0; i < 30; i++) { pick_colours(); run(60); }
    check("a phone picks colours: the page stays", tile("Mine 8", 0) && TH.own); themes_end(); run(300); check("  and after", tile("Mine 8", 0) && !strcmp(theme_name(), "own2"));
    pt.x = 120; pt.y = 190; fingers = 1; for (int i = 0; i < 5; i++) { pick_colours(); run(60); } fingers = 0; run(60); check("  a finger down meanwhile still taps", !strcmp(theme_name(), "own7"));
    // one is deleted on a phone
    themes_use("system"); run(300); themes_delete(7); run(700); check("the only one of page 3 deleted on a phone: page 2", tiles() == 6 && tile("Capsuna", 0) && tile("Mine 7", 5));
    pt.x = 120; pt.y = 190; fingers = 1; run(40); themes_delete(1); run(20); fingers = 0; run(100); check("deleted under a finger, not seen yet: nothing is used", !strcmp(theme_name(), "system")); run(600); check("  the others move up", tile("Mine 7", 4) && tiles() == 5 && !find(lv_screen_active(), "Capsuna"));
    pt.x = 348; pt.y = 190; fingers = 1; run(100); themes_delete(2); run(550); fingers = 0; run(100); check("  a finger held while they move: nothing either", !strcmp(theme_name(), "system") && tile("Mine 5", 1));
    themes_use("own3"); run(300); pt.x = 120; pt.y = 190; fingers = 1; run(100); themes_delete(3); run(200); fingers = 0; run(100);
    check("the one in use deleted under a finger: appy, and nothing else", !strcmp(theme_name(), "appy") && !TH.own && tile("Mine 5", 0)); tap_tile(0); check("  the next tap uses what's there", !strcmp(theme_name(), "own4"));
    for (int i = 0; i < 8; i++) themes_delete(i);
    run(700); check("all gone: page 1, appy", tiles() == 5 && !dots() && marked("appy", 0)); right(); check("  a swipe back: Settings", in_settings());
    screens_command("auto"); body = (body_t){0}; run(500);
}
static void why_checks(void)                           // her screen and the phone page say the same
{
    static char page[1 << 20];
    FILE *f = fopen("../web/page.html", "rb");          // run.sh is in head/sim
    size_t len = f ? fread(page, 1, sizeof page - 1, f) : 0;
    if (f) fclose(f);
    page[len] = 0;
    char *p = strstr(page, "const WHY=[");
    int n = 0, off = 0;
    for (p = p ? p + 11 : NULL; p && *p == '"'; n++) {
        char *end = strchr(p + 1, '"');
        *end = 0;
        if (strcmp(why_text(n), p + 1)) { printf("     why %d: page \"%s\", screen \"%s\"\n", n, p + 1, why_text(n)); off++; }
        p = end + 1 + (end[1] == ',');
    }
    check("why_text = the phone page's WHY", n > 10 && !off && p && *p == ']');
    for (int i = n; i < 256; i++) off += why_text(i)[0] != 0;
    check("  nothing past them", !off);
}
static void battery_checks(void)
{
    check("battery: nothing heard yet", battery_percent() == -1);
    reads(0, true, 4000); reads(3000, true, 4000); check("0 and 3000 mV ignored", battery_percent() == -1);
    reads(7600, true, 500); check("the first reading shows at once", battery_percent() == 53);
    reads(7600, true, 2500); reads(7800, true, 500); check("then the average of 2", battery_percent() == 61);
    static const int P[][2] = {{3001, 0}, {6500, 0}, {7010, 0}, {7200, 8}, {7400, 29}, {7600, 53}, {7800, 69}, {8000, 85}, {8210, 100}, {8400, 100}, {7300, 18}, {7856, 73}};
    for (int i = 0; i < 12; i++) {
        char f[40]; int got = settled(P[i][0]); snprintf(f, 40, "%d mV = %d %% (%d)", P[i][0], P[i][1], got);
        check(f, got == P[i][1]);
    }
    int lo = 100, hi = 0;
    for (int i = 0; i < 40; i++) {                     // the Pico measures every 3 s
        reads(7800 + rand() % 121 - 60, true, 3000);
        if (i >= 20) { lo = LV_MIN(lo, battery_percent()); hi = LV_MAX(hi, battery_percent()); }
    }
    check("+-60 mV around 7800: after a minute it moves by 2 at most", lo >= 67 && hi <= 71 && hi - lo <= 2);
    settled(8400); int was = settled(7800); reads(7500, false, 60000); check("300 mV lower while driving: held", was == 69 && battery_percent() == was);
    reads(7500, true, 9000); check("9 s after she stopped: still held", battery_percent() == was);
    reads(7500, true, 11000); check("then it glides", battery_percent() < was && battery_percent() > 41);
    reads(7500, true, 50000); check("70 s after: the new level", battery_percent() == 41);
    reads(0, true, 9000); reads(3000, true, 9000); check("still ignored later", battery_percent() == 41);
    // the screen's own pull, as measured on her (battery.c): same charge, same %
    battery_light(10); was = settled(7690);
    battery_light(30); check("screen 10 -> 30 %: same %", abs(settled(7665) - was) <= 1);
    battery_light(100); check("screen 100 %: same %", abs(settled(7560) - was) <= 1);
    battery_light(10); reads(7560, true, 3500); check("dimmed, the Pico's reading still from before: not taken", abs(battery_percent() - was) <= 1);
    check("  then back to the plain reading", abs(settled(7690) - was) <= 1);
}
static void battery_on_the_way(void)                   // the display restarted while she drives
{
    reads(7400, false, 500); check("starting while she moves: that one reading", battery_percent() == 29);
    reads(7200, false, 5000); check("  held", battery_percent() == 29);
    reads(8000, true, 9000); check("  9 s after she stopped: still held", battery_percent() == 29);
    reads(8000, true, 1500); check("  then replaced, not averaged in", battery_percent() == 85);
}
static void charger_checks(void)                       // her charger lifts the reading at once, pulled out it falls back
{
    battery_light(10);
    reads(7700, true, 60000); check("on her battery: not charging", !battery_charging());
    reads(8000, true, 6000); check("plugged in, 6 s: not sure yet", !battery_charging());
    reads(8000, true, 9000); check("  15 s: charging", battery_charging());
    for (int i = 0; i < 200; i++) reads(8000 + i + rand() % 121 - 60, true, 3000);
    check("  10 minutes on, climbing: still", battery_charging());
    reads(7900, false, 20000); check("  a gesture on the cable: still", battery_charging()); reads(8200, true, 30000); check("  and after it", battery_charging());
    reads(7800, true, 15000); check("pulled out: 15 s later not any more", !battery_charging());
    check("  and her % is the battery's again, nothing of the charger in it", battery_percent() == 69);
    reads(7800, false, 30000); reads(7500, false, 60000); reads(7700, true, 60000); check("after a drive: not charging", !battery_charging());
    battery_light(100); reads(7570, true, 60000); battery_light(10); reads(7700, true, 60000); check("the screen dims: not charging", !battery_charging());
    for (int i = 0; i < 2000; i++) { reads(7700 + rand() % 121 - 60, true, 3000); if (battery_charging()) break; }
    check("100 minutes of its normal jumping: never", !battery_charging());
}
static void as_after_boot(void (*f)(void))             // battery.c keeps its state: each story in a fresh copy of the program
{
    int st = 1;
    fflush(stdout);
    if (!fork()) { f(); fflush(stdout); _exit(bad != 0); }
    wait(&st); bad += st != 0;
}
int main(int c, char **v)
{
    load_start();
    as_after_boot(battery_checks); as_after_boot(battery_on_the_way); as_after_boot(charger_checks);
    dir = v[1];
    lv_init();
    lv_tick_set_cb(ms);
    lv_display_t *d = lv_display_create(480, 480);
    lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    lv_indev_t *in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(in, rd);
    themes_start(); face_create(lv_screen_active()); screens_create(lv_screen_active());
    settings_load(); check("nothing saved: 100 / 100, sleep on after 3 min", settings_get().volume == 100 && settings_get().light == 100 && settings_get().sleep && settings_get().wait == 3);
    run(1500); shot("idle");
    for (int i = 1; i < FACE_COUNT; i++) { screens_command(face_name(i)); run(i == FACE_ARRIVED ? 1500 : 1400); shot(face_name(i)); }
    body = (body_t){.online = true, .state = ST_UPDATE, .mv = 8000, .mood = 255}; run(1700); shot("asleep-battery");
    body = (body_t){0}; run(1500);
    screens_command("auto"); run(1000);
    tap(100, 240); run(60); check("tap = wink", face_now() == FACE_BOOP_L); run(1500);
    tap(200, 240); tap(200, 240); run(700); check("double tap, Pico dead = bubble + smile", face_now() == FACE_HAPPY); shot("bubble");
    run(4600); check("bubble goes away", face_now() == FACE_IDLE); shot("bubble-gone");
    tap(200, 240); tap(200, 240); run(700); tap(200, 240); run(300); check("a tap closes it", face_now() == FACE_IDLE); run(600);
    tap(200, 240); tap(200, 240); run(700); swipe(240, 400, 0, -250); run(900); check("swipe up from the bubble = status", face_now() == FACE_STATUS);
    swipe(240, 100, 0, 250); run(600);
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000}; run(300);
    tap(200, 240); tap(200, 240); run(900); check("double tap, Pico alive = menu", face_now() == FACE_MENU); shot("menu");
    tap(240, 60); run(500); check("tap her eyes closes it", face_now() == FACE_IDLE); body = (body_t){0}; run(300);
    swipe(240, 400, 0, -250); run(900); check("swipe up = status", face_now() == FACE_STATUS); shot("status-offline");
    check("status: her version in the corner", find(lv_screen_active(), "fi2.5.7"));
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000}; run(900); shot("status-online"); body = (body_t){0};
    swipe(240, 100, 0, 250); run(500); check("swipe down closes it", face_now() == FACE_IDLE);
    swipe(240, 400, 0, -250); run(500); tap(250, 40); run(900); shot("themes-appy");          // third tab
    static const char *N[THEME_N] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    for (int i = 1; i <= THEME_N; i++) {
        int k = i % THEME_N; char f[40];
        tap(120 + 228 * (k % 2), 190 + 112 * (k / 2)); run(900);
        themes_tick();
        check(N[k], !strcmp(theme_name(), N[k]) && !strcmp(saved, N[k]) && face_now() == FACE_STATUS);
        snprintf(f, 40, "themes-%s", N[k]); shot(f);
    }
    tap(60, 40); run(700); shot("tab-status"); swipe(400, 120, -250, 0); swipe(400, 120, -250, 0); run(500); tap(120, 414); run(300); check("two swipes to the theme tab", !strcmp(theme_name(), "system"));
    tap(120, 190); swipe(100, 300, 250, 0); swipe(100, 300, 250, 0); run(300); check("two swipes back to status, still open", face_now() == FACE_STATUS);
    swipe(240, 100, 0, 250); run(500); check("swipe down closes it", face_now() == FACE_IDLE && !strcmp(theme_name(), "appy"));
    // the Settings tab: volume and brightness
    settings_volume(100, false); settings_light(100);
    swipe(240, 400, 0, -250); run(500); swipe(400, 120, -250, 0); run(500);
    check("swipe left from status = settings", face_now() == FACE_STATUS);
    vol_say = false; tap(240, 216); check("tap in the middle = 50 %", settings_get().volume == 50 && vol_say);
    swipe(240, 216, 230, 0); check("drag to the right end = 100 %, still settings", settings_get().volume == 100);
    swipe(240, 216, -230, 0); check("drag to the left end = off", settings_get().volume == 0);
    run(600); shot("settings-off");
    swipe(240, 290, -230, 0); check("brightness stops at 10 %", settings_get().light == 10 && settings_get().volume == 0);
    swipe(240, 216, 60, 250); run(500); check("finger leaves the bar downwards: stays open", face_now() == FACE_STATUS);
    settings_volume(35, false); run(600); shot("settings-from-phone");               // set elsewhere: the bar follows
    check("  the bar is filled that far", fb[216 * 480 + 100] != fb[216 * 480 + 300]);
    vol_n = 0; pt.x = 240; pt.y = 216; fingers = 1; run(500); check("held still: told once, not said", settings_get().volume == 50 && vol_n == 1 && !vol_say);
    pt.x = 400; run(100); check("dragging: not said yet", settings_get().volume == 85 && !vol_say);
    fingers = 0; run(60); check("lifted: she says it", settings_get().volume == 85 && vol_say);
    settings_volume(70, false); settings_light(40); run(600); shot("tab-settings");
    swipe(100, 120, 250, 0); run(300); tap(240, 216); check("swipe right = status, no bars there", face_now() == FACE_STATUS && settings_get().volume == 70);
    tap(150, 40); run(300); tap(240, 216); check("tap the Settings tab", settings_get().volume == 50);
    swipe(400, 120, -250, 0); run(300); tap(120, 414); run(300); check("swipe left goes on to theme", !strcmp(theme_name(), "system"));
    tap(120, 190); tap(150, 40); run(300);
    swipe(240, 60, 0, 250); run(500); check("swipe down from the top closes settings", face_now() == FACE_IDLE);
    screens_command("settings"); run(500); pt.x = 240; pt.y = 216; fingers = 1; run(100);
    body = (body_t){.online = true, .state = ST_ROUTE, .mv = 8000, .mood = 255}; run(300); pt.x = 400; run(100); fingers = 0; run(100);
    check("she drives off mid-drag: the bar lets go", face_now() == FACE_DRIVING && settings_get().volume == 50 && !vol_say);
    body = (body_t){0}; run(500);
    // a held bar: the body hears of the finger again and again, or a later knock reads as a tap on her
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; screens_command("settings"); run(500);
    cmds = 0; pt.x = 240; pt.y = 216; fingers = 1; run(2900);
    int told = sent(CMD_TOUCH); check("bar held 2.9 s, finger still: told 1 + 5-6 times", told >= 6 && told <= 7 && cmds == told);
    fingers = 0; run(100); check("  and once on lift", sent(CMD_TOUCH) == told + 1 && cmds == told + 1);
    cmds = 0; pt.y = 290; fingers = 1; run(1200); check("brightness bar too", sent(CMD_TOUCH) == 3); fingers = 0; run(60);
    pt.y = 216; fingers = 1; run(100); body.state = ST_ROUTE; run(100); cmds = 0; run(1500); fingers = 0; run(100);
    check("she moves off under a held bar: not told any more", !cmds);
    screens_command("settings"); run(500); cmds = 0; fingers = 1; run(1500); fingers = 0; run(100);
    check("bar pressed while she moves: pause only", !sent(CMD_TOUCH) && sent(CMD_PAUSE) == 1);
    body.state = ST_IDLE; screens_command("auto"); run(2500);
    body = (body_t){0}; mapi.nav = NAV_GOING; cmds = 0; tap(240, 240); run(700); check("touched with her link gone in the middle of a way: trip over and a Stop for her", mapi.nav == NAV_STOPPED && sent(CMD_STOP) == 1 && cmds == 1);
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; run(2500); cmds = 0; tap(100, 240); check("short tap elsewhere: told once", sent(CMD_TOUCH) == 1);
    run(700); body = (body_t){0}; run(500); settings_volume(100, false); settings_light(100); run(100);
    fingers = 3; run(2300); fingers = 0; run(500); check("three fingers = debug", face_now() == FACE_NONE); shot("debug");
    fingers = 3; run(2300); fingers = 0; run(700); check("again closes it", face_now() == FACE_IDLE);
#define BODY(...) (body = (body_t){.online = true, .mv = 8000, .mood = 255, __VA_ARGS__})
    BODY(.state = ST_IDLE); run(500); cmds = 0;
    swipe(400, 240, -250, 0); run(1200); check("swipe left: nothing (the demo trip is gone)", face_now() == FACE_IDLE && !sent(CMD_GO) && !sent(CMD_TAP));
    // a start on its way (sent, the body not showing it yet): a press counts as one on a moving robot
    BODY(.state = ST_IDLE, .starting = true); run(100); cmds = 0; tap(100, 240); check("touch while starting: no wink", face_now() == FACE_IDLE); run(900);
    check("  one pause, no touch, no emote", sent(CMD_PAUSE) == 1 && cmds == 1);
    body.starting = false; screens_command("settings"); run(500); settings_volume(35, false); settings_light(70); run(200); body.starting = true; cmds = 0;
    tap(240, 216); tap(240, 290); run(500); check("bars pressed while starting: nothing set", settings_get().volume == 35 && settings_get().light == 70 && sent(CMD_PAUSE) == 2 && cmds == 2);
    body.starting = false; screens_command("auto"); settings_volume(100, false); settings_light(100); run(2500);
    cmds = 0; tap(100, 240); check("finger down is told to the body at once", sent(CMD_TOUCH) == 1 && !sent(CMD_TAP)); run(700); check("one tap = one emote", sent(CMD_TAP) == 1);
    cmds = 0; tap(200, 240); tap(200, 240); run(900); check("double tap = menu, no emote", !sent(CMD_TAP) && face_now() == FACE_MENU); shot("menu");
    tap(240, 474); run(300); check("below the rows: nothing", !sent(CMD_GO) && face_now() == FACE_MENU);
    tap(240, 346); run(300); check("Keyboard route = go 1, menu closes", sent(CMD_GO) == 1 && cmd[cmds - 1][1] == 1 && face_now() == FACE_IDLE && !sent(CMD_TAP));
    BODY(.state = ST_ROUTE, .mood = FACE_DRIVING); run(600); check("driving", face_now() == FACE_DRIVING); shot("route");
    cmds = 0; tap(240, 240); check("touch while moving = pause", sent(CMD_PAUSE) == 1 && cmds == 1); body.mood = FACE_IDLE; run(700); check("looks at you", face_now() == FACE_IDLE && cmds == 1);
    tap(240, 240); run(600); check("touch again = carry on", sent(CMD_PAUSE) == 2 && cmds == 2); body.mood = FACE_TURN_R; run(300); check("turning, as the body says", face_now() == FACE_TURN_R);
    BODY(.state = ST_ROUTE, .waiting = true); run(100); cmds = 0; tap(240, 240); check("she's seen waiting: the touch says carry on", cmds == 1 && cmd[0][0] == CMD_PAUSE && cmd[0][1] == 1); run(600);
    BODY(.state = ST_ROUTE); run(100); cmds = 0; tap(240, 240); check("not waiting: it says stop", cmds == 1 && cmd[0][0] == CMD_PAUSE && cmd[0][1] == 0); run(600);
    BODY(.state = ST_ROUTE, .waiting = true, .starting = true); run(100); cmds = 0; tap(240, 240); check("waiting, but a start is on its way: stop", cmds == 1 && cmd[0][1] == 0); run(600);
    BODY(.state = ST_STOPPED); run(300); mapi.nav = NAV_GOING; cmds = 0; tap(240, 240); check("touched while she plans: trip over, no emote", mapi.nav == NAV_STOPPED); run(700); check("  really", !sent(CMD_TAP));
    static const uint8_t MV[] = {ST_DRIVE, ST_GESTURE, ST_IDLE, ST_ROUTE};
    for (int i = 0; i < 4; i++) {                       // she moves and a trip is on: planned (it would set her off later), or she's driving it
        BODY(.state = MV[i], .starting = MV[i] == ST_IDLE); run(300); mapi.nav = NAV_GOING; cmds = 0; tap(240, 240);
        static const char *const T[] = {"touched while a stick moves her and a trip is planned: both over", "  in an emote", "  as something is about to start", "  on the way: only a pause"};
        check(T[i], cmds == 1 && sent(i < 3 ? CMD_STOP : CMD_PAUSE) == 1 && mapi.nav == (i < 3 ? NAV_STOPPED : NAV_GOING)); mapi = (map_info_t){0};
    }
    BODY(.state = ST_DOCKED, .mood = FACE_ARRIVED); run(1500); check("arrived", face_now() == FACE_ARRIVED); run(3500); check("then idle", face_now() == FACE_IDLE);
    BODY(.state = ST_STOPPED, .mood = FACE_STARTLED); run(300); check("stopped = startled", face_now() == FACE_STARTLED); shot("blocked"); run(2500); check("then idle", face_now() == FACE_IDLE);
    BODY(.state = ST_GESTURE, .mood = FACE_STARTLED); run(300); check("backing home (GESTURE for a while): not startled again", face_now() == FACE_IDLE);
    BODY(.state = ST_STOPPED, .mood = FACE_STARTLED); run(300); check("  nor when it's over", face_now() == FACE_IDLE);
    BODY(.state = ST_GESTURE, .mood = FACE_ASLEEP); run(300); check("emote: its own face", face_now() == FACE_ASLEEP);
    BODY(.state = ST_DRIVE); steer = 90; run(700); check("phone steers right: eyes to her right", face_now() == FACE_DRIVING); shot("steer-right"); steer = -90; run(700); shot("steer-left");
    steer = 0; body.speed = 100; body.left = 40; run(300); check("near the edge", face_now() == FACE_EDGE); body.left = 0; body.speed = 0; run(300); check("standing", face_now() == FACE_IDLE);
    BODY(.state = ST_DRIVE, .mood = FACE_STARTLED); run(300); check("edge stop while driven", face_now() == FACE_STARTLED); BODY(.state = ST_IDLE); run(2500); check("over", face_now() == FACE_IDLE);
    screens_command("delivery"); run(500); shot("delivery"); tap(380, 390); run(300); check("delivery closes", face_now() == FACE_IDLE);
    screens_command("menu"); run(500); body = (body_t){.online = true, .state = ST_LOWBATT, .mv = 6700, .mood = 255}; run(500);
    check("low battery closes the menu", face_now() == FACE_LOW); body = (body_t){0}; run(500);
    for (int i = 0; i < 3000; i++) {        // random fingers: must not crash
        if (i % 100 == 0) body = i / 100 % 2 ? (body_t){.online = true, .state = i / 200 % 2 ? ST_IDLE : ST_DRIVE, .mv = 8000, .mood = 255} : (body_t){0};
        if (i % 50 == 25) (i % 100 == 25 ? &SCREEN_DRIVE : &SCREEN_SEND)->open();     // the new screens get their share (no time, no dice: the pictures after stay)
        int k = rand() % 6;
        if (k < 3) tap(rand() % 480, rand() % 480);
        else if (k < 5) swipe(rand() % 480, rand() % 480, rand() % 500 - 250, rand() % 500 - 250);
        else { fingers = 3; run(2100); fingers = 0; run(rand() % 3000); }
    }
    screens_command("auto"); run(2500); check("idle again after 3000 random touches", face_now() == FACE_IDLE);
    body = (body_t){0};
    stored = true; kept = (settings_t){40, 70, 0, 3}; settings_load();
    check("saved ones are loaded, the volume passed on", settings_get().volume == 40 && settings_get().light == 70 && !settings_get().sleep && vol_p == 40 && !vol_say);
    settings_volume(150, false); settings_light(3); check("limits", settings_get().volume == 100 && settings_get().light == 10);
    saves = 0; for (int i = 0; i < 30; i++) { settings_volume(i, false); us += 50000; settings_tick(); }
    check("dragging: told at once, not saved yet", vol_p == 29 && !vol_say && saves == 0);
    us += 1100000; settings_tick(); settings_tick(); check("saved once, 1 s later", saves == 1 && kept.volume == 29);
    vol_n = 0; settings_volume(29, true); us += 1100000; settings_tick();
    check("let go: she says it, nothing new to save", vol_n == 1 && vol_say && saves == 1);
    settings_light(60); run(200); check("backlight follows", light == 60);
    run(61000); check("dimmed after 60 s", light == 30); settings_light(50); run(200); check("a change wakes her", light == 50);
    settings_light(20); run(61000); check("dimmed: never brighter than set", light == 20);
    settings_light(50); run(61000); int dim = light; tap(200, 240); run(200); check("a tap wakes a dimmed screen", dim == 30 && light == 50);
    BODY(.state = ST_IDLE); run(1000); tap(200, 240); tap(200, 240); run(900); check("menu open", face_now() == FACE_MENU);
    run(20500); check("an untouched menu goes away after 20 s", face_now() == FACE_IDLE); body = (body_t){0}; run(500);
    // left alone: she sleeps (Settings, on or off)
    settings_light(60); settings_sleep(false); BODY(.state = ST_IDLE); tap(200, 240); run(1000);
    run(400000); check("sleep off: never, only dimmed", face_now() == FACE_IDLE && light == 30);
    settings_sleep(true); tap(200, 240); run(170000); check("sleep on: not yet after 170 s", face_now() == FACE_IDLE && light == 30);
    run(12000); check("  after 3 minutes: asleep, 10 %", face_now() == FACE_ASLEEP && light == 10); shot("asleep-alone");
    run(60000); check("  she stays asleep", face_now() == FACE_ASLEEP && light == 10);
    cmds = 0; tap(200, 240); run(900); check("a touch only wakes her: no tap passed on", face_now() == FACE_IDLE && light == 60 && sent(CMD_TAP) == 0 && sent(CMD_TOUCH) == 1);
    tap(200, 240); run(900); check("  the next one is a tap again", sent(CMD_TAP) == 1);
    run(182000); check("asleep again", face_now() == FACE_ASLEEP);
    BODY(.state = ST_STOPPED); run(200); check("picked up: awake", face_now() == FACE_IDLE && light == 60);
    run(100000); BODY(.state = ST_IDLE); run(85000); check("  calm again: asleep 3 minutes after that", face_now() == FACE_ASLEEP);
    BODY(.state = ST_DRIVE, .speed = 100); run(200); check("driven off: awake at once", face_now() == FACE_DRIVING && light == 60);
    run(300000); check("  never while she moves", face_now() == FACE_DRIVING && light == 60);
    BODY(.state = ST_IDLE); run(182000); settings_sleep(false); run(200); check("switched off on a phone while asleep: awake", face_now() == FACE_IDLE);
    settings_sleep(true); run(200); BODY(.state = ST_LOWBATT); run(200000); check("low battery: that face stays", face_now() == FACE_LOW);
    // the face of her last stop stays asked for, long after it was shown: that doesn't keep her awake
    BODY(.state = ST_STOPPED, .mood = FACE_STARTLED); run(170000); check("stopped (an edge): awake at 170 s", face_now() == FACE_IDLE); run(13000); check("  then asleep", face_now() == FACE_ASLEEP && light == 10);
    BODY(.state = ST_ROUTE, .mood = FACE_DRIVING); run(200); check("  off again: awake", face_now() == FACE_DRIVING);
    BODY(.state = ST_IDLE, .mood = FACE_IDLE); run(183000); check("stopped by a finger or a phone: asleep too", face_now() == FACE_ASLEEP);
    BODY(.state = ST_ROUTE, .mood = FACE_DRIVING); run(200); BODY(.state = ST_DOCKED, .mood = FACE_ARRIVED); run(1500); check("in the dock: arrived first", face_now() == FACE_ARRIVED); run(183000); check("  then asleep", face_now() == FACE_ASLEEP);
    BODY(.state = ST_STOPPED, .mood = FACE_STARTLED); run(300); check("startled awake: it shows", face_now() == FACE_STARTLED && light == 60); run(183000); check("  and asleep again", face_now() == FACE_ASLEEP);
    BODY(.state = ST_IDLE, .mood = FACE_LIFT); run(300); check("lifted while asleep: it shows", face_now() == FACE_LIFT); run(200000); check("  and stays", face_now() == FACE_LIFT);
    BODY(.state = ST_IDLE); run(200); tap(200, 240); run(900); screens_command("settings"); run(500);
    tap(240, 366); check("her screen: a tap on the row switches it off", !settings_get().sleep); run(600); shot("settings-sleep-off");
    tap(240, 366); check("  and on", settings_get().sleep); swipe(240, 366, 150, 0); check("  a swipe over it doesn't", settings_get().sleep); screens_command("settings"); run(500);
    tap(240, 430); check("the time's bar: middle = 10 min", settings_get().wait == 10); run(600); shot("settings-sleep-10");
    swipe(240, 430, -230, 0); check("  left end = 1 min", settings_get().wait == 1); swipe(240, 430, 230, 0); check("  right end = 20 min, still open", settings_get().wait == 20 && face_now() == FACE_STATUS);
    settings_sleep(false); run(600); tap(100, 430); check("  sleep off: the bar does nothing", settings_get().wait == 20 && !settings_get().sleep); settings_sleep(true);
    screens_command("auto"); run(500); settings_wait(1); run(200); run(55000); check("1 min: awake at 55 s", face_now() == FACE_IDLE); run(7000); check("  asleep at 62 s", face_now() == FACE_ASLEEP && light == 10);
    settings_wait(5); run(200); check("set longer on a phone: awake", face_now() == FACE_IDLE); run(290000); check("  5 min: awake just before", face_now() == FACE_IDLE); run(12000); check("  then asleep", face_now() == FACE_ASLEEP);
    mapi.nav = NAV_GOING; run(200); check("sent somewhere from a phone: awake while she still thinks", face_now() == FACE_IDLE); run(310000); check("  and as long as that takes", face_now() == FACE_IDLE); mapi.nav = NAV_NONE; run(200);
    settings_wait(0); check("limits: 1", settings_get().wait == 1); settings_wait(99); check("  and 20", settings_get().wait == 20); settings_wait(3); tap(240, 240); run(900); screens_command("settings"); run(500);
    run(200000); check("  left open: closed, asleep", face_now() == FACE_ASLEEP); screens_command("auto"); body = (body_t){0}; run(500);
    saves = 0; us += 1100000; settings_tick(); us += 1100000; settings_tick(); settings_sleep(false); us += 1100000; settings_tick(); check("it's saved", saves >= 1 && !kept.sleep); settings_sleep(true);
    settings_light(100); settings_volume(100, false);
    for (int i = 0; i < THEME_N; i++) {
        char f[40]; snprintf(f, 40, "theme %s", N[i]); screens_command(f); run(500);
        snprintf(f, 40, "settings-%s", N[i]); screens_command("settings"); run(900); shot(f);
        snprintf(f, 40, "bubble-%s", N[i]); screens_command("bubble"); run(900); shot(f);
        snprintf(f, 40, "arrived-%s", N[i]); screens_command("arrived"); run(1500); shot(f);
        snprintf(f, 40, "delivery-%s", N[i]); screens_command("delivery"); run(4500); shot(f);
    }
    screens_command("theme appy"); run(500);
    menu_checks();
    frame_checks();
    again_checks();
    free_checks();
    why_checks();
    theme_checks();
    charging_checks();
    screens_command("auto"); body = (body_t){0}; run(2500);
    sim_drive();
    sim_send();
    sim_load();
    sim_hotspot();
    gaps();
    late();
    hand_after_a_tap();
    update_checks();
    pages();
    wears();
    sim_drive_themes();
    sim_send_themes();
    sim_hotspot_themes();
    sim_load_themes();
    return bad;
}
