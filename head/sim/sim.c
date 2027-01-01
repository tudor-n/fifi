// The display's face and screens on the PC: ./run.sh OUTDIR -> one picture per state (same face.c / screens.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "lvgl.h"
#include "../main/battery.h"
#include "../main/face.h"
#include "../main/link.h"
#include "../main/map.h"
static map_info_t mapi;
map_info_t map_info(void) { return mapi; }
void map_stop(void) { mapi.nav = NAV_STOPPED; }
void map_blind(bool on) {}
#include "../main/screens.h"
#include "../main/settings.h"
static int64_t us;
static int fingers; static lv_point_t pt;
static body_t body;
int64_t esp_timer_get_time(void) { return us; }
uint32_t esp_random(void) { return rand(); }
body_t link_body(void) { return body; }
static uint8_t cmd[64][2]; static int cmds;
void link_send(uint8_t c, uint8_t a) { if (cmds < 64) { cmd[cmds][0] = c; cmd[cmds++][1] = a; } }
static int steer;
void link_pause(void) { link_send(CMD_PAUSE, link_pause_arg(body)); }   // (link.c: the same line)
void link_touch(void) { link_send(CMD_TOUCH, 0); }        // (link.c: only into an empty queue)
int link_steer(void) { return steer; }
static int sent(uint8_t c) { int n = 0; for (int i = 0; i < cmds; i++) n += cmd[i][0] == c; return n; }
int touch_fingers(void) { return fingers; }
unsigned touch_errors(void) { return 0; }
static int light, vol_p, vol_n, saves; static bool vol_say;
void touch_backlight(int p) { light = p; }
void link_volume(uint8_t p, bool say) { vol_p = p; vol_say = say; vol_n++; }
static settings_t kept; static bool stored;
bool store_settings_load(settings_t *s) { if (stored) *s = kept; return stored; }
void store_settings_save(settings_t s) { kept = s; saves++; }
static char saved[16];
void store_theme_save(const char *n) { snprintf(saved, sizeof saved, "%s", n); }
static uint32_t ms(void) { return us / 1000; }
static uint16_t fb[480 * 480];
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { lv_display_flush_ready(d); }
static void rd(lv_indev_t *i, lv_indev_data_t *d) { d->point.x = LV_CLAMP(0, pt.x, 479); d->point.y = LV_CLAMP(0, pt.y, 479); d->state = fingers ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static void run(int t)
{
    for (; t > 0; t -= 5) {
        us += 5000;
        if (body.online) battery_feed(body.mv, !link_moving(body), us / 1000);     // as link.c: before the screens see it
        lv_timer_handler();
    }
}
static const char *dir;
static void shot(const char *n)
{
    char f[300]; snprintf(f, 300, "%s/%s.ppm", dir, n);
    FILE *o = fopen(f, "wb"); fprintf(o, "P6 480 480 255\n");
    for (int i = 0; i < 480 * 480; i++) { int c = fb[i]; uint8_t p[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(p, 1, 3, o); }
    fclose(o);
}
static void tap(int x, int y) { pt.x = x; pt.y = y; fingers = 1; run(60); fingers = 0; run(60); }
static void swipe(int x, int y, int dx, int dy) { fingers = 1; for (int i = 0; i <= 10; i++) { pt.x = x + dx * i / 10; pt.y = y + dy * i / 10; run(20); } fingers = 0; run(60); }
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
// the battery %: fed directly, a read every 500 ms as link.c would
static void reads(int mv, bool still, int t) { for (; t > 0; t -= 500) { us += 500000; battery_feed(mv, still, us / 1000); } }
static int settled(int mv) { reads(mv, true, 60000); return battery_percent(); }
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
    int was = settled(7800); reads(7500, false, 60000); check("300 mV lower while driving: held", was == 69 && battery_percent() == was);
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
static void as_after_boot(void (*f)(void))             // battery.c keeps its state: each story in a fresh copy of the program
{
    int st = 1;
    fflush(stdout);
    if (!fork()) { f(); fflush(stdout); _exit(bad != 0); }
    wait(&st); bad += st != 0;
}
int main(int c, char **v)
{
    as_after_boot(battery_checks); as_after_boot(battery_on_the_way);
    dir = v[1];
    lv_init();
    lv_tick_set_cb(ms);
    lv_display_t *d = lv_display_create(480, 480);
    lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    lv_indev_t *in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(in, rd);
    face_create(lv_screen_active()); screens_create(lv_screen_active());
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
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000}; run(900); shot("status-online"); body = (body_t){0};
    swipe(240, 100, 0, 250); run(500); check("swipe down closes it", face_now() == FACE_IDLE);
    swipe(240, 400, 0, -250); run(500); tap(250, 40); run(900); shot("themes-appy");          // third tab
    static const char *N[THEME_N] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    for (int i = 1; i <= THEME_N; i++) {
        int k = i % THEME_N; char f[40];
        tap(120 + 228 * (k % 2), 190 + 112 * (k / 2)); run(900);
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
    cmds = 0; pt.x = 240; pt.y = 216; fingers = 1; run(3000);
    int told = sent(CMD_TOUCH); check("bar held 3 s, finger still: told 1 + 5-6 times", told >= 6 && told <= 7 && cmds == told);
    fingers = 0; run(60); check("  and once on lift", sent(CMD_TOUCH) == told + 1 && cmds == told + 1);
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
    tap(240, 300); run(300); check("below the button: nothing", !sent(CMD_GO) && face_now() == FACE_MENU);
    tap(240, 190); run(300); check("Keyboard route = go 1, menu closes", sent(CMD_GO) == 1 && cmd[cmds - 1][1] == 1 && face_now() == FACE_IDLE && !sent(CMD_TAP));
    BODY(.state = ST_ROUTE, .mood = FACE_DRIVING); run(600); check("driving", face_now() == FACE_DRIVING); shot("route");
    cmds = 0; tap(240, 240); check("touch while moving = pause", sent(CMD_PAUSE) == 1 && cmds == 1); body.mood = FACE_IDLE; run(700); check("looks at you", face_now() == FACE_IDLE && cmds == 1);
    tap(240, 240); run(600); check("touch again = carry on", sent(CMD_PAUSE) == 2 && cmds == 2); body.mood = FACE_TURN_R; run(300); check("turning, as the body says", face_now() == FACE_TURN_R);
    BODY(.state = ST_ROUTE, .waiting = true); run(100); cmds = 0; tap(240, 240); check("she's seen waiting: the touch says carry on", cmds == 1 && cmd[0][0] == CMD_PAUSE && cmd[0][1] == 1); run(600);
    BODY(.state = ST_ROUTE); run(100); cmds = 0; tap(240, 240); check("not waiting: it says stop", cmds == 1 && cmd[0][0] == CMD_PAUSE && cmd[0][1] == 0); run(600);
    BODY(.state = ST_ROUTE, .waiting = true, .starting = true); run(100); cmds = 0; tap(240, 240); check("waiting, but a start is on its way: stop", cmds == 1 && cmd[0][1] == 0); run(600);
    BODY(.state = ST_STOPPED); run(300); mapi.nav = NAV_GOING; cmds = 0; tap(240, 240); check("touched while she plans: trip over, no emote", mapi.nav == NAV_STOPPED); run(700); check("  really", !sent(CMD_TAP));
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
    return bad;
}
