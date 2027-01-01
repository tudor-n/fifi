// Tests of the Drive screen (screen_drive.c). step_* get faked here.
#include <stdio.h>
#include <string.h>
#include "../main/screens.h"
#include "../main/sheets.h"
#include "../main/step.h"
#include "sim.h"

static step_t st;
static bool held, refuse;
static struct { int n, dir, amount, fingers; int64_t at; } go;      // step_go(): how often, the last one, fingers on her just then
static int stops; static int64_t stop_at;
bool step_go(int dir, int amount)
{
    go.n++; go.dir = dir; go.amount = amount; go.at = us / 1000; go.fingers += fingers;
    if (!refuse) st = (step_t){STEP_ON, 0, 0};
    return !refuse;
}
void step_stop(void) { stops++; if (st.what == STEP_ON) { st.what = STEP_TOUCHED; stop_at = us / 1000; } }
step_t step_info(void) { return st; }
void step_hold(bool on) { held = on; }
bool step_held(void) { return held; }

#define UP 240, 180
#define DOWN 240, 380
#define LEFT 76, 280                        // as you see them
#define RIGHT 404, 280
#define CROSS 52, 52
#define IDLE_TEXT "Tap, then hands off"
static bool line(const char *s) { return find(lv_screen_active(), s); }
static bool sum(const char *n, const char *unit) { return line(n) && line(unit); }
static bool empty(void) { return !line("cm") && !line("\xC2\xB0"); }
static bool is_open(void) { return face_now() == FACE_MENU && held; }
static bool went(int dir, int amount) { return go.n == 1 && go.dir == dir && go.amount == amount; }
static void fresh(void)                     // open, nothing tapped yet, she stands
{
    screens_command("auto"); run(200);
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255};
    st = (step_t){0}; refuse = false; run(3100);
    SCREEN_DRIVE.open(); run(500);
    go.n = stops = cmds = 0;
}
static void moving(void) { fresh(); tap(UP); run(1200); body.state = ST_DRIVE; body.speed = 100; run(300); cmds = stops = 0; }
static void over(int what, int why) { st = (step_t){what, why, 0}; body.speed = 0; run(100); }       // the Pico stays in DRIVE for 1.5 s more
static void left_alone(void) { run(1600); body.state = ST_IDLE; run(100); }

static void adding_up(void)
{
    blind = true; fresh();
    check("drive: opens with the sticks hers, what she finds goes on the map", is_open() && !blind);
    check("  nothing tapped", empty() && line(IDLE_TEXT) && !go.n); shot("drive-empty");
    tap(UP); tap(UP); tap(UP);
    int64_t t = us / 1000;
    check("3 taps forward = 30 cm, hands off", sum("30", "cm") && line("Hands off")); shot("drive-30cm");
    run(880); check("  not before 1 s", !go.n);
    run(200); check("  then once, 300 mm", went(STEP_FWD, 300) && go.at - t >= 900 && go.at - t <= 1060);
    check("  she moves: touch her to stop", line("Touch her to stop") && sum("30", "cm"));
    run(3000); check("  only once", go.n == 1);
    fresh(); for (int i = 0; i < 5; i++) tap(UP);
    check("5 taps = 50 cm", sum("50", "cm") && line("Hands off"));
    tap(UP); tap(UP); check("  7 too, and says so", sum("50", "cm") && line("50 cm is the most")); shot("drive-most");
    run(1200); check("  500 mm", went(STEP_FWD, 500));
    fresh(); tap(DOWN); tap(DOWN); check("2 back = 20 cm", sum("20", "cm") && line("Hands off"));
    tap(DOWN); check("  3 too: she can't see behind her", sum("20", "cm") && line("20 cm is the most, she can't see behind her")); shot("drive-most-back");
    run(1200); check("  200 mm back", went(STEP_BACK, 200));
    fresh(); tap(LEFT); check("left arrow = 45 degrees", sum("45", "\xC2\xB0")); run(1200); check("  to her own right", went(STEP_RIGHT, 45));
    fresh(); tap(RIGHT); tap(RIGHT); check("right arrow twice = 90 degrees", sum("90", "\xC2\xB0")); shot("drive-90"); run(1200); check("  to her own left", went(STEP_LEFT, 90));
    fresh(); for (int i = 0; i < 6; i++) tap(RIGHT);
    check("180 degrees is the most", sum("180", "\xC2\xB0") && line("180\xC2\xB0 is the most")); shot("drive-180"); run(1200); check("  180", went(STEP_LEFT, 180));
    fresh(); tap(UP); tap(UP); tap(LEFT); check("forward, forward, left = 45 degrees only", sum("45", "\xC2\xB0") && !line("cm")); run(1200); check("  one turn", went(STEP_RIGHT, 45));
    fresh(); for (int i = 0; i < 6; i++) tap(UP);
    tap(DOWN); check("the most is forgotten with another arrow", sum("10", "cm") && line("Hands off"));
}
static void the_second(void)
{
    fresh(); tap(UP); run(500); tap(CROSS); check("cross in the 1 s: the sum is gone, still open", is_open() && empty() && line(IDLE_TEXT));
    run(5000); check("  she never goes", !go.n);
    tap(CROSS); run(100); check("  again: closed", face_now() == FACE_IDLE && !held);
    fresh(); tap(UP); run(900); tap(UP); int64_t t = us / 1000;
    check("a tap just before the second is over counts", sum("20", "cm") && !go.n);
    run(880); check("  and starts it again", !go.n); run(200); check("  20 cm", went(STEP_FWD, 200) && go.at - t >= 900);
    int bx[2] = {240, 470};                 // on an arrow, beside all
    for (int i = 0; i < 2; i++) {
        fresh(); tap(UP); run(500); pt.x = bx[i]; pt.y = i ? 200 : 180; fingers = 1; run(4000);
        check(i ? "  beside the arrows too" : "a finger held past the second: she waits", !go.n && sum("10", "cm"));
        fingers = 0; t = us / 1000; run(995); check("    still after it's lifted", !go.n); run(200); check("    1 s later she goes", went(STEP_FWD, 100) && go.at - t >= 1000);
    }
    bool all = true;
    for (int d = 0; d < 60; d += 5) {       // too short for a tick to see it, and no tap
        fresh(); tap(UP); run(700 + d); pt.x = 470; pt.y = 200; fingers = 1; run(25); pt.x = 420; run(20); fingers = 0; t = us / 1000;
        run(1500); all &= went(STEP_FWD, 100) && go.at - t >= 1000;
    }
    check("  a quick brush past: 1 s from there as well", all);
    bool never = true, soon = true; int before = 0, after = 0;
    for (int at = 850; at < 1150; at += 5) {        // a finger lands at every moment round the end of the second
        fresh(); tap(UP); cmds = 0; go.fingers = 0; run(at); pt.x = 404; pt.y = 280; fingers = 1;
        int64_t down = us / 1000; stop_at = 0; int n = go.n;
        run(700);
        if (n) { after++; soon &= stop_at && stop_at - down <= 40 && sent(CMD_PAUSE) == 1; } else { before++; never &= !go.n; }
        fingers = 0; run(300); never &= go.n == n && !go.fingers;
    }
    printf("     (finger first: %d, she first: %d)\n", before, after);
    check("finger down as the second runs out: she doesn't set off", before > 5 && never);
    check("finger down just after: stopped within 40 ms", after > 5 && soon);
    fresh(); tap(UP); run(300); body.state = ST_ROUTE; run(300); check("something else sets her off in the second: the sum is gone", empty() && line("Touch her to stop"));
    body.state = ST_IDLE; run(3000); check("  and stays gone", !go.n && line(IDLE_TEXT));
}
static void stopping(void)
{
    moving(); shot("drive-moving"); tap(RIGHT);
    check("a touch on an arrow while she moves: stop, no arrow", st.what == STEP_TOUCHED && sent(CMD_PAUSE) == 1 && cmds == 1 && empty() && line("Stopped"));
    tap(RIGHT); run(200); check("  a second one at once is part of it", empty() && go.n == 1);
    body.speed = 0; run(300); check("  she stands, the Pico still in DRIVE: same words", line("Stopped"));
    tap(RIGHT); check("  the next tap counts", sum("45", "\xC2\xB0") && line("Hands off"));
    body.state = ST_IDLE; go.n = 0; run(1200); check("  and goes", went(STEP_LEFT, 45));
    moving(); tap(CROSS); run(100); check("the cross while she moves: only stops her", is_open() && st.what == STEP_TOUCHED && sent(CMD_PAUSE) == 1);
    moving(); pt.x = 240; pt.y = 180; fingers = 1; run(3000); fingers = 0; run(3000); check("the finger that stopped her stays long: nothing else", go.n == 1 && empty() && sent(CMD_PAUSE) == 1);
    moving(); body.speed = 0; body.state = ST_IDLE; tap(UP); check("touched before her body says she moves", st.what == STEP_TOUCHED && sent(CMD_PAUSE) == 1 && empty());
    moving(); over(STEP_DONE, 0); tap(UP); check("a touch as she just got there: meant to stop her, no arrow", empty() && go.n == 1);
    run(400); tap(UP); check("  after that it counts, in DRIVE too", sum("10", "cm")); run(1200); check("  she goes again", go.n == 2 && go.amount == 100);
    moving(); over(STEP_DONE, 0); run(400); tap(CROSS); run(100); check("the cross just after a step: closes", face_now() == FACE_IDLE && !held);
    moving(); over(STEP_DONE, 0); left_alone(); tap(LEFT); check("later: a tap as ever", sum("45", "\xC2\xB0") && sent(CMD_TOUCH) == 1);
    fresh(); body.state = ST_ROUTE; run(300); cmds = 0; tap(UP); check("moved by something else: a touch stops her, no arrow", sent(CMD_PAUSE) == 1 && empty() && !go.n); body.state = ST_IDLE;
    fresh(); mapi.nav = NAV_GOING; run(100); check("she plans a trip: touch her to stop", line("Touch her to stop"));
    tap(UP); check("  stops it", mapi.nav == NAV_STOPPED && sent(CMD_STOP) == 1 && empty()); mapi = (map_info_t){0};
}
static bool fits(const char *s)             // in the strip under the back arrow
{
    lv_obj_t *l = find(lv_screen_active(), s);
    if (!l) return false;
    lv_area_t a;
    lv_obj_update_layout(l); lv_obj_get_coords(l, &a);
    return a.x1 >= 16 && a.x2 <= 463 && a.y1 >= 428 && a.y2 <= 479;
}
static void words(void)
{
    moving(); over(STEP_DONE, 0); check("there: empty again, next one", empty() && line(IDLE_TEXT)); left_alone(); check("  stays so", line(IDLE_TEXT));
    bool all = true;
    for (int w = 1; w <= 16; w++) {
        if (w > 7 && w < 12) continue;      // step.c never gives these
        moving(); over(STEP_BLOCKED, w); all &= empty() && fits(why_text(w));
        if (w == 2 || w == 16) shot(w == 2 ? "drive-blocked" : "drive-blocked-long");
        left_alone(); all &= line(why_text(w));
    }
    check("stopped by something: why, in the phone's words, all fit", all);
    tap(UP); check("  gone with the next tap", line("Hands off"));
    moving(); over(STEP_LOST, 0); check("no heartbeat", line("Her body doesn't answer"));
    moving(); over(STEP_LOST, 8); check("touch chip silent", line("My screen doesn't feel touches"));
    fresh(); body.online = false; refuse = true; tap(UP); run(1200); check("can't go, offline: says so, sum gone", went(STEP_FWD, 100) && empty() && line("Her body doesn't answer"));
    run(3000); check("  tried once", go.n == 1);
    fresh(); refuse = true; tap(UP); run(1200); check("  the touch chip", line("My screen doesn't feel touches"));
    fresh(); body.state = ST_UPDATE; refuse = true; run(100); tap(UP); run(1200); check("  busy", line("She's busy. Try again"));
    screens_command("auto"); body.state = ST_LOWBATT; run(300); SCREEN_DRIVE.open(); run(500); tap(UP); run(1200); check("  opened with the battery low", line("Her battery is low"));
}
static void closing(void)
{
    fresh(); tap(CROSS); run(100); check("the cross closes", face_now() == FACE_IDLE && !held && stops);
    fresh(); run(119000); check("2 minutes untouched: not before", is_open()); run(1500); check("  closed", face_now() == FACE_IDLE && !held && stops);
    fresh(); run(119000); tap(470, 200); run(100000); check("  a touch beside starts them again", is_open());
    fresh(); tap(UP); run(300); body.state = ST_LOWBATT; run(300); check("low battery closes it", face_now() == FACE_LOW && !held);
    run(3000); check("  with a sum waiting: she doesn't go", !go.n);
    moving(); body.state = ST_LOWBATT; run(300); check("  in the middle of a step: stopped", !held && st.what == STEP_TOUCHED);
    moving(); screens_command("status"); run(300); check("another sheet: the step is over, the sticks are free", !held && st.what == STEP_TOUCHED);
    fresh(); tap(UP); run(300); screens_command("auto"); run(3000); check("closed in the second: she doesn't go", !go.n && !held);
    fresh(); check("opened again: nothing left over", empty() && line(IDLE_TEXT));
}
void sim_drive(void)
{
    adding_up(); the_second(); stopping(); words(); closing();
    for (int i = 0; i < THEME_N; i++) {
        theme_t t; char f[40];
        snprintf(f, sizeof f, "theme %s", theme_at(i, &t)); screens_command(f);
        fresh(); tap(UP); tap(UP); snprintf(f, sizeof f, "drive-%s", theme_at(i, &t)); shot(f);
    }
    screens_command("theme appy"); screens_command("auto"); body = (body_t){0}; st = (step_t){0}; run(2500);
}
