// Tests of the hotspot: its row and switch in her menu (screens.c) and the page with the codes (screen_hotspot.c). wifi_* get faked here.
// The codes are read back from the picture, module by module, and held against LVGL's encoder run on its own on what they should say.
#include <stdio.h>
#include <string.h>
#include "sim.h"
#include "../main/face.h"
#include "../main/screens.h"
#include "../main/settings.h"
#include "../main/sheets.h"
#include "../main/themes.h"
#include "../main/wifi.h"
#include "lvgl_private.h"
#include "src/libs/qrcode/qrcodegen.h"

#define PASS "Test7pass9"                       // made up
int sim_no_mem;
static wifi_state_t net = {W_HOME, 0, "192.168.1.5"};
static bool trial, fails;                       // on trial = the switch is refused; fails = "on" gives up at once
static int ons, offs;
static void wifi_is(wifi_what what, int phones) { net = (wifi_state_t){what, phones, "-"}; if (what == W_HOME) strcpy(net.ip, "192.168.1.5"); if (what == W_SPOT) strcpy(net.ip, "192.168.4.1"); }
wifi_state_t wifi_state(void) { return net; }
bool wifi_hotspot_ok(void) { return !trial; }
const char *wifi_password(void) { return PASS; }
void wifi_hotspot(bool on)
{
    if (on && trial) return;
    on ? ons++ : offs++;
    wifi_is(!on ? W_HOME_SEARCH : fails ? W_SPOT_FAILED : W_SPOT_START, 0);
}

// ---- the picture ----
static uint16_t pix(int x, int y) { return ((uint16_t *)lv_display_get_buf_active(NULL)->data)[480 * y + x]; }
static bool is_col(int x, int y, uint32_t c) { return pix(x, y) == lv_color_to_u16(lv_color_hex(c)); }
static lv_obj_t *code(lv_obj_t *o)
{
    if (lv_obj_check_type(o, &lv_qrcode_class)) return o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) { lv_obj_t *f = code(lv_obj_get_child(o, i)); if (f) return f; }
    return NULL;
}
// "" = the picture shows exactly text's code: black on white, 4 modules of white all round, in a 240 x 240 canvas in PSRAM
static const char *reads(const char *text)
{
    lv_obj_t *q = code(lv_screen_active());
    if (!q) return "no code";
    lv_obj_update_layout(q);
    lv_area_t a, d = {480, 480, -1, -1};
    lv_obj_get_coords(q, &a);
    if (lv_area_get_width(&a) != 240 || lv_area_get_height(&a) != 240) return "the canvas isn't 240 x 240";
    if (lv_canvas_get_draw_buf(q)->handlers == lv_draw_buf_get_handlers()) return "its buffer is from LVGL's own heap";
    for (int y = a.y1; y <= a.y2; y++)
        for (int x = a.x1; x <= a.x2; x++) {
            if (pix(x, y) != 0 && pix(x, y) != 0xFFFF) return "not black on white";
            if (!pix(x, y)) { d.x1 = LV_MIN(d.x1, x); d.y1 = LV_MIN(d.y1, y); d.x2 = LV_MAX(d.x2, x); d.y2 = LV_MAX(d.y2, y); }
        }
    if (d.x2 < 0) return "nothing dark";
    int run = 0;
    while (d.x1 + run <= d.x2 && !pix(d.x1 + run, d.y1)) run++;       // the corner square: 7 modules
    int s = run / 7, n = s ? (d.x2 - d.x1 + 1) / s : 0;
    if (!s || run % 7 || d.x2 - d.x1 + 1 != n * s || d.y2 - d.y1 + 1 != n * s) return "not a square of modules";
    if (n * s < 200) return "small";
    for (int y = d.y1 - 4 * s; y <= d.y2 + 4 * s; y++)
        for (int x = d.x1 - 4 * s; x <= d.x2 + 4 * s; x++)
            if ((x < d.x1 || x > d.x2 || y < d.y1 || y > d.y2) && (x < 0 || y < 0 || x > 479 || y > 479 || pix(x, y) != 0xFFFF)) return "no white border of 4 modules";
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    if (!qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, 1, 40, qrcodegen_Mask_AUTO, true)) return "the text doesn't encode";
    if (qrcodegen_getSize(qr) != n) return "says something else (size)";
    for (int y = 0; y < n * s; y++)
        for (int x = 0; x < n * s; x++)
            if (!pix(d.x1 + x, d.y1 + y) != qrcodegen_getModule(qr, x / s, y / s)) return "says something else";
    return "";
}
static void check_code(const char *what, const char *text)
{
    const char *why = reads(text);
    check(what, !*why);
    if (*why) printf("     %s\n", why);
}
#define JOIN "WIFI:T:WPA;S:fifi;P:" PASS ";;"
#define PAGE "http://192.168.4.1"
#define INTERNET "If your phone says there's no internet, stay connected."
#define FAILED "Didn't work. She's looking for the home WiFi again"

// ---- the menu ----
static bool has(const char *s) { return find(lv_screen_active(), s) != NULL; }
static void menu(void) { screens_command("auto"); run(100); screens_command("menu"); run(700); }
static bool row(const char *name, int i)                // 448 x 76 at y = 140 + 84 i
{
    lv_obj_t *l = find(lv_screen_active(), name);
    if (!l) return false;
    lv_area_t a;
    lv_obj_get_coords(lv_obj_get_parent(l), &a);
    return a.x1 == 16 && a.x2 == 463 && a.y1 == 140 + 84 * i && a.y2 == 215 + 84 * i;
}
#define ROW_Y 430                                       // the Hotspot row's middle; the switch: track 370..439, knob left or right
static bool sw_on(void) { return is_col(391, ROW_Y, TH.ok) && is_col(419, ROW_Y, TH.bg); }
static bool sw_off(uint32_t knob) { return is_col(391, ROW_Y, knob) && !is_col(419, ROW_Y, TH.ok) && !is_col(419, ROW_Y, TH.bg) && !is_col(419, ROW_Y, TH.surface); }
static bool sw_seen(void) { return gap(373, ROW_Y, 362, ROW_Y) >= READS && gap(391, ROW_Y, 419, ROW_Y) >= READS; }     // its track on the row, its knob on the track
static bool note(const char *s)                         // the words beside the switch, "" = none
{
    static const char *T[3] = {"On", "No WiFi", "After the update"};
    for (int i = 0; i < 3; i++) if (has(T[i]) != !strcmp(T[i], s)) return false;
    return true;
}
static bool page(void) { return face_now() == FACE_NONE && !has("Send her"); }
static void idle(void) { body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; }

static void rows(void)
{
    wifi_is(W_HOME, 0); menu();
    check("menu: four rows of 76, 8 apart, from 140", row("Drive", 0) && row("Send her", 1) && row("Keyboard route", 2) && row("Hotspot", 3));
    check("  off and at home: the switch off, nothing beside it", sw_off(TH.eye) && note(""));
    shot("hotspot-menu-off");
    tap(120, ROW_Y); run(300); tap(300, ROW_Y); run(300);
    check("  off: the row beside the switch does nothing", !ons && !offs && has("Send her") && face_now() == FACE_MENU);
    tap(338, 397); run(700);
    check("the switch's corner flips it on and shows the codes' page", ons == 1 && !offs && page() && has("Opening her network") && !code(lv_screen_active()));
    shot("hotspot-starting");
}
static void codes(void)                                 // from "starting"
{
    wifi_is(W_SPOT, 0); run(300);
    check_code("up, no phone: the code that joins", JOIN);
    check("  name, password, and the line about the internet", has("Network: fifi") && has("Password: " PASS) && has(INTERNET) && !has("Opening her network"));
    shot("hotspot-code1");
    wifi_is(W_SPOT, 1); run(300);
    check_code("a phone joins: the code for her page", PAGE);
    check("  with words and address, no password any more", has("Now open her page") && has(PAGE) && !has("Password: " PASS) && !has("Network: fifi"));
    shot("hotspot-code2");
    wifi_is(W_SPOT, 2); run(300); check_code("  a second one: the same", PAGE);
    wifi_is(W_SPOT, 0); run(300); check_code("the last one leaves: the first code again", JOIN);
    run(61000); check_code("  it stays, however long", JOIN);
    swipe(240, 100, 0, -90); swipe(100, 240, 250, 0); swipe(400, 240, -250, 0); tap(60, 60); tap(240, 150); run(300);
    check("  other swipes and taps don't close it", page() && code(lv_screen_active()));
    tap(440, 40); run(300); check("the cross closes it, the hotspot stays on", face_now() == FACE_IDLE && !code(lv_screen_active()) && !offs);
    menu(); check("menu: the switch on, \"On\"", sw_on() && note("On"));
    shot("hotspot-menu-on");
    tap(120, ROW_Y); run(700); check("  the row beside it shows the codes again", page() && code(lv_screen_active()) && ons == 1);
    swipe(240, 100, 0, 250); run(300); check("a swipe down closes it too, still on", face_now() == FACE_IDLE && !code(lv_screen_active()) && !offs);
    menu(); tap(420, ROW_Y); run(100);
    check("the switch flips it off: the menu stays, no page", offs == 1 && ons == 1 && has("Send her") && sw_off(TH.eye) && note(""));
    ons = offs = 0;
}
static void failing(void)
{
    wifi_is(W_HOME, 0); menu(); tap(420, ROW_Y); run(500);
    wifi_is(W_SPOT_FAILED, 0); run(300);
    check("it doesn't start: said so", page() && has(FAILED) && !code(lv_screen_active()) && !has("Opening her network"));
    shot("hotspot-failed");
    wifi_is(W_HOME, 0); run(2000); check("  home again meanwhile: the words stay", page() && has(FAILED));
    wifi_is(W_SPOT, 0); run(300); check_code("  it comes up after all: the code", JOIN); check("    and the words are gone", !has(FAILED));
    wifi_is(W_SPOT_FAILED, 0); run(300); wifi_is(W_HOME_SEARCH, 0); run(2000); check("  failed again, looking for home: the words", page() && has(FAILED) && !code(lv_screen_active()));
    tap(440, 40); run(300); menu(); check("  until closed; the switch is off", sw_off(TH.eye) && note(""));
    fails = true; ons = offs = 0; tap(420, ROW_Y); run(500); check("fails at once: the same page", ons == 1 && page() && has(FAILED));
    fails = false; tap(440, 40); run(300);
    menu(); tap(420, ROW_Y); run(500); check("  the next try starts over", ons == 2 && has("Opening her network") && !has(FAILED));
    wifi_is(W_SPOT, 0); run(300); check_code("  and comes up", JOIN);
    wifi_is(W_HOME, 0); run(300); check("off from elsewhere: nothing to show, closed", face_now() == FACE_IDLE && !has(FAILED));
    ons = offs = 0;
}
static void on_trial(void)
{
    wifi_is(W_HOME, 0); trial = true; menu();
    check("on trial: grey, \"After the update\"", sw_off(TH.muted) && note("After the update"));
    shot("hotspot-menu-grey");
    tap(420, ROW_Y); run(300); tap(120, ROW_Y); run(300); check("  nothing happens", !ons && !offs && has("Send her") && face_now() == FACE_MENU);
    trial = false; run(700); check("  confirmed: the switch is back", sw_off(TH.eye) && note(""));
    wifi_is(W_SPOT, 0); trial = true; run(700); check("on while it can't be switched on: still on, not grey", sw_on() && note("On"));
    tap(420, ROW_Y); run(100); check("  and off works, then it's grey", offs == 1 && sw_off(TH.muted) && note("After the update"));
    trial = false; ons = offs = 0;
}
static void no_wifi(void)
{
    wifi_is(W_HOME, 0); screens_command("auto"); run(1000);
    wifi_is(W_HOME_SEARCH, 0); run(100); menu(); run(13000);
    check("searching for 14 s: nothing yet", note(""));
    run(2000); check("  after 15 s: \"No WiFi\"", note("No WiFi") && sw_off(TH.eye));
    shot("hotspot-menu-nowifi");
    wifi_is(W_HOME, 0); run(700); check("  gone when it's back", note(""));
    wifi_is(W_HOME_SEARCH, 0); run(700); check("  and it counts anew", note(""));
    screens_command("auto"); run(16000); screens_command("menu"); run(100); check("it counts with the menu closed", note("No WiFi"));
    tap(120, ROW_Y); run(300); check("  the row still does nothing", has("Send her") && !ons);
    wifi_is(W_SPOT, 0); run(700); check("  not while her own network is on", note("On"));
    wifi_is(W_HOME_SEARCH, 0); run(700); check("  off again: counted from then", note(""));
    wifi_is(W_SPOT_FAILED, 0); screens_command("auto"); run(16000); menu(); check("after a failed start, still not home: \"No WiFi\"", note("No WiFi"));
    strcpy(net.ip, "192.168.1.5"); run(700); check("  the switch failed but she never left home: no", note(""));
}
static void drives_off(void)
{
    for (int i = 0; i < 2; i++) {
        idle(); wifi_is(W_SPOT, i); menu(); tap(120, ROW_Y); run(700);
        if (i) body.state = ST_DRIVE; else body.starting = true;
        run(200);
        check(i ? "driven from the phone while the code shows: closed" : "about to move while the code shows: closed", !code(lv_screen_active()) && face_now() != FACE_NONE && !offs);
        cmds = 0; tap(240, 240); check("  a touch stops her", sent(CMD_PAUSE) == 1);
        idle(); run(2500);
    }
    idle(); wifi_is(W_SPOT, 0); menu(); tap(120, ROW_Y); run(700);
    body.state = ST_LOWBATT; run(300); check("low battery closes it", !code(lv_screen_active()) && face_now() == FACE_LOW);
    idle(); run(2500);
}
static void bright(void)
{
    bool slept = settings_get().sleep; int waits = settings_get().wait;
    settings_sleep(false);
    idle(); settings_light(100); wifi_is(W_SPOT, 0); menu(); tap(120, ROW_Y); run(61000);
    check("a code showing: not dimmed after a minute", light == 100 && code(lv_screen_active()));
    wifi_is(W_SPOT, 1); run(61000); check("  nor the second one", light == 100);
    run(170000); check("  still bright just before 5 minutes", light == 100 && code(lv_screen_active()));
    run(80000); check("forgotten: dims after 5 minutes, the code still there", light == 30 && code(lv_screen_active()));
    tap(240, 150); run(200); check("  a touch: bright again, nothing else", light == 100 && code(lv_screen_active()));
    run(200000); check("    for 5 minutes more", light == 100); run(170000); check("    then dim", light == 30);
    settings_sleep(true); settings_wait(1); tap(240, 150); run(290000); bool on = light == 100; run(80000);
    check("  left alone she sleeps as ever", on && light == 10 && face_now() == FACE_ASLEEP && !code(lv_screen_active()));
    cmds = 0; tap(240, 240); run(900); check("    a touch then only wakes her", light == 100 && face_now() == FACE_IDLE && !sent(CMD_TAP));
    settings_sleep(slept); settings_wait(waits); menu(); tap(120, ROW_Y); run(700);
    tap(440, 40); run(61000); check("closed: dims as ever", light == 30);
    wifi_is(W_SPOT_START, 0); menu(); tap(120, ROW_Y); run(61000); check("no code yet (starting): dims", page() && light == 30);
    wifi_is(W_SPOT, 0); run(300); check("  the code arrives: bright", light == 100);
    wifi_is(W_SPOT_FAILED, 0); run(300); wifi_is(W_HOME, 0); run(61000); check("  only words (failed): dims", page() && light == 30);
    tap(440, 40); run(300);
    body.state = ST_LOWBATT; wifi_is(W_SPOT, 0); run(300); menu(); tap(120, ROW_Y); run(61000);
    check("a code opened on an already low battery: dims", code(lv_screen_active()) && light == 30);
    tap(440, 40); run(300); idle(); run(2500);
}
static void no_memory(void)
{
    idle(); wifi_is(W_SPOT, 0); menu(); sim_no_mem = 1; tap(120, ROW_Y); run(700);
    check("no memory for the code: name, password and the line as text", page() && has("Network: fifi") && has("Password: " PASS) && has(INTERNET));
    check("  no code and no white card", !code(lv_screen_active()) && is_col(100, 20, TH.bg) && is_col(240, 150, TH.bg));
    shot("hotspot-nomem");
    wifi_is(W_SPOT, 1); run(300); check("  her page: words and address", has("Now open her page") && has(PAGE) && !code(lv_screen_active()) && is_col(240, 150, TH.bg));
    sim_no_mem = 0; wifi_is(W_SPOT, 0); run(300); check_code("  memory again: the code on the next page", JOIN);
    tap(440, 40); run(300); check("  and it closes", face_now() == FACE_IDLE);
}
static void finger(int x, int y, int t) { pt.x = x; pt.y = y; fingers = 1; run(t); }
static void lift(void) { fingers = 0; run(60); }
static void lights(void)                                // a finger on the switch: its track lights up, like any button
{
    idle(); ons = offs = 0;
    for (int i = 0; i < 2; i++) {
        wifi_is(i ? W_SPOT : W_HOME, 0); menu();
        int x = i ? 391 : 419;                          // on the track, beside the knob
        uint16_t was = pix(x, ROW_Y);
        finger(420, ROW_Y, 100);
        check(i ? "  on: the same" : "a finger on the switch lights its track", pix(x, ROW_Y) != was);
        run(1200); check("    as long as it's held", pix(x, ROW_Y) != was);
        finger(200, ROW_Y, 100); check("    gone when the finger leaves, nothing flips", pix(x, ROW_Y) == was && !ons && !offs);
        lift(); run(300);
    }
    uint16_t was = pix(391, ROW_Y);
    finger(120, ROW_Y, 100); check("  a finger on the row beside it: the track stays", pix(391, ROW_Y) == was);
    finger(420, 40, 100); lift();
}
// a finger lands right after she set off, before the screens' tick has seen it
static void land(int x, int y)
{
    body.state = ST_ROUTE; cmds = 0;
    pt.x = x; pt.y = y; fingers = 1; redraws(5);
    lv_indev_read(lv_indev_get_next(NULL));
}
static void fingers_odd(void)
{
    idle(); wifi_is(W_HOME, 0); menu(); ons = offs = 0;
    land(420, ROW_Y);
    check("menu still open as she moves: a finger on the switch stops her", sent(CMD_PAUSE) == 1 && cmds == 1 && has("Send her"));
    run(100); lift(); run(300); check("  nothing else happens", !ons && !offs && cmds == 1 && face_now() != FACE_NONE);
    idle(); run(2500); wifi_is(W_SPOT, 0); menu(); tap(120, ROW_Y); run(700);
    land(440, 40);
    check("codes still up as she moves: a finger on the cross stops her", sent(CMD_PAUSE) == 1 && cmds == 1 && page());
    run(200); lift(); run(300); check("  nothing else; the page is gone, the hotspot on", !code(lv_screen_active()) && !ons && !offs && cmds == 1);
    idle(); run(2500);
    wifi_is(W_HOME, 0); menu(); tap(420, ROW_Y); tap(420, ROW_Y); run(700);
    check("a quick second tap on the switch: on once, the page stays", ons == 1 && !offs && page());
    ons = offs = 0; wifi_is(W_SPOT, 0); menu(); tap(420, ROW_Y); tap(420, ROW_Y); run(700);
    check("  from on: off, then on again, both count", offs == 1 && ons == 1 && page());
    // the page arrives under a finger that was aimed at something else
    screens_command("auto"); wifi_is(W_SPOT, 0); run(2500);
    finger(440, 40, 100); SCREEN_HOTSPOT.open(); run(100); lift(); run(300); check("a finger still down as the page arrives: no tap from it", page() && code(lv_screen_active()));
    screens_command("auto"); run(2500);
    finger(240, 100, 100); SCREEN_HOTSPOT.open(); run(100); finger(240, 300, 100); lift(); run(300); check("  no swipe either", page());
    tap(440, 40); run(300); check("  the next finger is as ever", face_now() == FACE_IDLE);
    wifi_is(W_SPOT_START, 0); menu(); tap(120, ROW_Y); run(700);
    finger(440, 40, 100); wifi_is(W_SPOT, 0); run(200); lift(); run(300); check("the code arrives under a finger on the cross: it still closes", face_now() == FACE_IDLE);
    ons = offs = 0;
}
static void themes(void)
{
    static const char *N[THEME_N + 1] = {"appy", "appy-mono", "fifi", "fifi-black", "system", "light"};
    for (int i = 0; i <= THEME_N; i++) {
        char f[60];
        screens_command("auto");
        if (i < THEME_N) { snprintf(f, sizeof f, "theme %s", N[i]); screens_command(f); }
        else wear(THEME_N + 2);
        wifi_is(W_SPOT, 0); menu();
        snprintf(f, sizeof f, "%s: the switch on, and off", N[i]); bool on = i == THEME_N ? sw_seen() && gap(419, ROW_Y, 391, ROW_Y) >= READS : sw_on(); tap(420, ROW_Y); run(100); check(f, on && (i == THEME_N ? sw_seen() : sw_off(TH.eye)));
        if (i == THEME_N) shot("hotspot-menu-off-light");
        wifi_is(W_SPOT, 0); run(700); if (i == THEME_N) shot("hotspot-menu-on-light");
        tap(120, ROW_Y); run(700);
        snprintf(f, sizeof f, "%s: the code that joins", N[i]); check_code(f, JOIN);
        if (i == THEME_N) shot("hotspot-code1-light");
        wifi_is(W_SPOT, 1); run(300); snprintf(f, sizeof f, "%s: the code for her page", N[i]); check_code(f, PAGE);
        if (i == THEME_N) shot("hotspot-code2-light");
    }
    wear(-1); screens_command("auto"); run(500);
    ons = offs = 0;
}
void sim_hotspot(void)
{
    idle(); wifi_is(W_HOME, 0); screens_command("auto"); run(2500);
    ons = offs = 0;             // the random touches before this may have hit the switch
    rows(); codes(); failing(); on_trial(); no_wifi(); drives_off(); bright(); no_memory(); lights(); fingers_odd(); themes();
    wifi_is(W_HOME, 0); screens_command("auto"); body = (body_t){0}; run(2500);
}

static bool in(const char *s, uint32_t c) { lv_obj_t *l = find(lv_screen_active(), s); return l && lv_color_eq(lv_obj_get_style_text_color(l, 0), lv_color_hex(c)); }
void sim_hotspot_themes(void)
{
    idle(); wifi_is(W_SPOT, 0); menu(); tap(120, ROW_Y); run(300); ons = offs = 0;
    lv_obj_t *q = code(lv_screen_active()); static int mine; lv_obj_set_user_data(q, &mine);
    for (int i = 0; i < 20; i++) { pick_colours(); run(60); }
    q = code(lv_screen_active()); check("a phone picks colours: the code isn't made again", q && lv_obj_get_user_data(q) == &mine);
    check_code("a phone picks colours: the code stays black on white", JOIN); check("  the words in the new ones", in("Network: fifi", TH.on_bg) && TH.own && !ons && !offs);
    finger(440, 40, 60); pick_colours(); run(100); lift(); run(100); check("  the cross still closes it", face_now() == FACE_IDLE);
    menu(); tap(120, ROW_Y); run(300); q = code(lv_screen_active()); check("  opened again: a new one", q && lv_obj_get_user_data(q) != &mine); pick_colours(); run(60);
    wifi_is(W_SPOT, 1); run(300); pick_colours(); run(60); check_code("  another text, and colours: another code", PAGE); wifi_is(W_SPOT, 0); run(300); check_code("    and back", JOIN); tap(440, 40); run(300);
    wifi_is(W_SPOT_START, 0); menu(); tap(120, ROW_Y); run(300); wifi_is(W_SPOT_FAILED, 0); run(300); wifi_is(W_HOME, 0); run(300);
    uint16_t was = pix(470, 470); pick_colours(); run(60); pick_colours(); run(200);
    check("it didn't work, and she's home again: those words too", page() && in(FAILED, TH.on_bg) && pix(470, 470) != was); themes_end(); run(200); screens_command("auto");
    for (int i = WEAR_FROM; i < WEARS; i++) {
        const char *n = wear(i);
        char f[60];
        wifi_is(W_HOME, 0); menu(); seen("menu-off", i); bool off = sw_seen();
        trial = true; run(600); seen("menu-update", i); bool grey = sw_seen(); trial = false;
        wifi_is(W_SPOT, 0); run(600); seen("menu-on", i); snprintf(f, sizeof f, "  %s: the switch off, not allowed, on", n); if (i >= THEME_N) check(f, off && grey && sw_seen());
        wifi_is(W_HOME_SEARCH, 0); run(16500); menu(); seen("menu-nowifi", i);
        wifi_is(W_SPOT, 0); menu(); tap(120, ROW_Y); run(600); seen("code1", i); snprintf(f, sizeof f, "  %s: the code can be scanned", n); check_code(f, JOIN);
        wifi_is(W_SPOT, 1); run(300); seen("code2", i);
        wifi_is(W_SPOT_FAILED, 0); run(300); seen("failed", i);
    }
    wear(-1); wifi_is(W_HOME, 0); screens_command("auto"); body = (body_t){0}; run(2500);
}
