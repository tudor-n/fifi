// Tests of the Drive screen (screen_drive.c). step_* get faked here; at the end the real step.c gets its turn, with a small fake body.
#include <stdio.h>
#include <string.h>
#include "../main/screens.h"
#include "../main/settings.h"
#include "../main/sheets.h"
#include "../main/step.h"
#include "../main/touch.h"
#include "sim.h"
// the real one under other names: step_*() below picks
#define step_go real_go
#define step_stop real_stop
#define step_stops real_stops
#define step_stopped real_stopped
#define step_info real_info
#define step_hold real_hold
#define step_held real_held
#define step_soon real_soon
#define step_busy real_busy
#include "../main/step.c"
#undef step_go
#undef step_stop
#undef step_stops
#undef step_stopped
#undef step_info
#undef step_hold
#undef step_held
#undef step_soon
#undef step_busy
static bool real;
static struct { int t, s, m; bool fresh; } wire;        // link_drive() -> her
void link_drive(int8_t t, int8_t s, uint8_t m) { wire.t = t; wire.s = s; wire.m = m; wire.fresh = true; }

static step_t st;
static bool held, refuse, deaf;
static struct { int n, dir, amount, fingers; int64_t at; } go;      // step_go(): how often, the last one, fingers on her just then
static int stops; static int64_t stop_at, last_stop;
int64_t step_stopped(void) { return real ? real_stopped() : last_stop; }
static unsigned count; static bool stop_in_go;      // stop_in_go: a phone's Stop lands after the screen looked, before the start
unsigned step_stops(void) { return real ? real_stops() : count; }
bool step_go(int dir, int amount, unsigned seen)
{
    if (stop_in_go) { stop_in_go = false; step_stop(); }
    if (real) { go.n++; return real_go(dir, amount, seen); }
    if (seen != count) return false;
    go.n++; go.dir = dir; go.amount = amount; go.at = us / 1000; go.fingers += fingers;
    if (!refuse) { st = (step_t){STEP_ON, 0, 0}; starts++; }
    return !refuse;
}
void step_stop(void) { if (real) { real_stop(); return; } stops++; count++; last_stop = us / 1000; if (st.what == STEP_ON) { st.what = STEP_TOUCHED; stop_at = us / 1000; } }
step_t step_info(void) { return real ? real_info() : st; }
void step_hold(bool on) { held = on; real_hold(on); }
bool step_held(void) { return held; }
static bool waits;
void step_soon(bool on) { waits = on; real_soon(on); }
bool step_busy(void) { return real ? real_busy() : waits || st.what == STEP_ON; }
bool touch_alive(void) { return !deaf; }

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
    st = (step_t){0}; refuse = deaf = false; run(3100);
    SCREEN_DRIVE.open(); run(500);
    go.n = stops = cmds = 0;
}
static void moving(void) { fresh(); tap(UP); run(1200); body.state = ST_DRIVE; body.speed = 100; run(300); cmds = stops = 0; }
static void ends(int what, int why) { st = (step_t){what, why, 0}; body.speed = 0; run(100); }       // the Pico stays in DRIVE for 1.5 s more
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
    run(260); check("  then once, 300 mm", went(STEP_FWD, 300) && go.at - t >= 900 && go.at - t <= 1120);    // she looks every 60 ms: where that falls differs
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
    run(880); check("  and starts it again", !go.n); run(240); check("  20 cm", went(STEP_FWD, 200) && go.at - t >= 900);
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
static void no_update(void)                  // one is coming in: no step starts
{
    fresh(); updating = true; tap(UP); check("an update comes in: an arrow adds nothing, says why", empty() && line("Not during an update") && !step_busy());
    run(3000); check("  she never goes", !go.n && line("Not during an update")); updating = false; run(200); check("  over: as ever", line(IDLE_TEXT));
    tap(UP); check("    a step is waiting: an update isn't let in", step_busy()); run(1200); check("    it's on: neither", went(STEP_FWD, 100) && step_busy());
    ends(STEP_DONE, 0); run(100); check("    over: one may come", !step_busy()); left_alone();
    fresh(); tap(UP); run(500); updating = true; run(3000); check("one begins in the second before a step: the step is gone", !go.n && empty() && line("Not during an update") && !step_busy()); updating = false;
    fresh(); tap(UP); tap(CROSS); check("the cross: nothing waits any more", !step_busy()); tap(UP); sheet_close(); check("  closed: neither", !step_busy());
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
    moving(); ends(STEP_DONE, 0); tap(UP); check("a touch as she just got there: meant to stop her, no arrow", empty() && go.n == 1);
    run(400); tap(UP); check("  after that it counts, in DRIVE too", sum("10", "cm")); run(1200); check("  she goes again", go.n == 2 && go.amount == 100);
    moving(); ends(STEP_DONE, 0); run(400); tap(CROSS); run(100); check("the cross just after a step: closes", face_now() == FACE_IDLE && !held);
    moving(); ends(STEP_DONE, 0); left_alone(); tap(LEFT); check("later: a tap as ever", sum("45", "\xC2\xB0") && sent(CMD_TOUCH) == 1);
    fresh(); body.state = ST_ROUTE; run(300); cmds = 0; tap(UP); check("moved by something else: a touch stops her, no arrow", sent(CMD_PAUSE) == 1 && empty() && !go.n); body.state = ST_IDLE;
    fresh(); mapi.nav = NAV_GOING; run(100); check("she plans a trip: touch her to stop", line("Touch her to stop"));
    tap(UP); check("  stops it", mapi.nav == NAV_STOPPED && sent(CMD_STOP) == 1 && empty()); mapi = (map_info_t){0};
}
// a phone drives her, or sends her off, just as her own screen takes the sticks
static void taking_over(void)
{
    fresh(); screens_command("auto"); run(2500); body.state = ST_DRIVE; body.speed = 100; run(300); cmds = 0;
    tap(240, 240); tap(240, 240); run(500); check("driven by a phone: a double tap stops her, no menu", sent(CMD_PAUSE) == 2 && face_now() != FACE_MENU && !line("Drive"));
    body.state = ST_IDLE; body.speed = 0; run(2500); tap(240, 240); tap(240, 240); run(500); bool was = line("Drive");
    body.state = ST_DRIVE; body.speed = 100; run(100); check("  the menu is open as a phone sets her off: it closes", was && !line("Drive") && face_now() != FACE_MENU);
    int in[3] = {0}, out = 0; bool ok[3] = {true, true, true};
    for (int k = 0; k < 3; k++) for (int t = 0; t < 130; t += 5) {      // 0 she drives already, 1 a line is on its way, 2 a trip is planned: from every moment of the tap on "Drive"
        fresh(); screens_command("auto"); run(2500 + t % 60); screens_command("menu"); run(500);
        pt.x = 240; pt.y = 188; fingers = 1;
        for (int i = 0; i < 130; i += 5) {
            if (i == 60) fingers = 0;
            if (i == t) { cmds = 0; wire.m = 0; if (k == 0) { body.state = ST_DRIVE; body.speed = 100; } else if (k == 1) body.starting = true; else mapi.nav = NAV_GOING; }
            bool was_open = held;
            run(5);
            if (held && !was_open && i >= t) { in[k]++; ok[k] &= wire.m == 255 && (k == 0 || sent(CMD_STOP) == 1) && (k != 2 || mapi.nav == NAV_STOPPED); } else if (i == 125 && !held) out++;
        }
        body.starting = false; body.speed = 0; mapi = (map_info_t){0};
    }
    printf("     (opened in that moment: %d, %d, %d times, not at all: %d)\n", in[0], in[1], in[2], out);
    check("  a tap on Drive in just that moment: her stick is let go", in[0] && ok[0]);
    check("  a phone's line: stopped", in[1] && ok[1]); check("  a phone's trip: over", in[2] && ok[2]);
    fresh(); cmds = 0; screens_command("auto"); SCREEN_DRIVE.open(); run(100); check("  nothing moves her: nothing else is sent", !cmds);
}
static void no_taps(void)                   // fingers on an arrow that aren't one: people take hold of her
{
    static const char *const K[] = {"held 2 s", "held 500 ms", "swiped away", "slid 24 px off the arrow", "three fingers at once", "a second finger later", "three fingers for 700 ms"};
    for (int w = 0; w < 2; w++) for (int k = 0; k < 7; k++) {
        moving(); ends(STEP_DONE, 0);
        if (w) left_alone(); else run(500);             // the Pico still in DRIVE, standing
        go.n = cmds = 0; pt.x = 404; pt.y = 280; fingers = 1;
        if (k == 0) run(2000);
        else if (k == 1) run(500);
        else if (k == 2) for (int i = 0; i <= 10; i++) { pt.x = 404 - 25 * i; run(20); }
        else if (k == 3) { pt.x = 350; run(40); pt.x = 326; run(60); }
        else if (k == 4) { fingers = 3; run(150); }
        else if (k == 5) { run(70); fingers = 2; run(70); fingers = 1; run(60); }
        else { fingers = 3; run(700); }
        fingers = 0; run(100); bool none = empty(); run(3000);
        char t[80]; snprintf(t, sizeof t, "%s%s: no arrow, she doesn't go", K[k], w ? ", later" : ", just after a step"); check(t, none && !go.n && is_open());
    }
    moving(); ends(STEP_DONE, 0); run(500); cmds = go.n = 0; tap(RIGHT);
    check("a tap just after a step: counts, and nothing goes to her (it'd hide why she stopped)", sum("45", "\xC2\xB0") && !cmds);
    pt.x = 404; pt.y = 280; fingers = 1; run(40); check("  only once it's lifted", sum("45", "\xC2\xB0")); fingers = 0; run(60); check("  90", sum("90", "\xC2\xB0") && !cmds);
    body.state = ST_IDLE; run(1200); check("  goes", went(STEP_LEFT, 90));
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
    moving(); ends(STEP_DONE, 0); check("there: empty again, next one", empty() && line(IDLE_TEXT)); left_alone(); check("  stays so", line(IDLE_TEXT));
    bool all = true;
    for (int w = 1; w <= 16; w++) {
        if (w > 7 && w < 12) continue;      // step.c never gives these
        moving(); ends(STEP_BLOCKED, w); all &= empty() && fits(why_text(w));
        if (w == 2 || w == 16) shot(w == 2 ? "drive-blocked" : "drive-blocked-long");
        left_alone(); all &= line(why_text(w));
    }
    check("stopped by something: why, in the phone's words, all fit", all);
    tap(UP); check("  gone with the next tap", line("Hands off"));
    moving(); ends(STEP_LOST, 0); check("the step is over with nothing wrong", line("She didn't go on. Try again")); left_alone(); run(3000); check("  stays so", line("She didn't go on. Try again"));
    body.online = false; run(100); check("  it was her body: says so once it's sure", line("Her body doesn't answer")); body.online = true; run(100); check("    and stays", line("Her body doesn't answer"));
    moving(); body.online = false; ends(STEP_LOST, 0); check("her body is gone", line("Her body doesn't answer"));
    moving(); ends(STEP_LOST, 8); check("touch chip silent", line("My screen doesn't feel touches"));
    fresh(); body.online = false; refuse = true; tap(UP); run(1200); check("can't go, offline: says so, sum gone", went(STEP_FWD, 100) && empty() && line("Her body doesn't answer"));
    run(3000); check("  tried once", go.n == 1);
    fresh(); refuse = true; tap(UP); deaf = true; run(1200); check("  the touch chip", line("My screen doesn't feel touches")); deaf = false;
    fresh(); refuse = true; tap(UP); run(1200); check("  no reason known: busy", line("She's busy. Try again"));
    fresh(); body.state = ST_UPDATE; refuse = true; run(100); tap(UP); run(1200); check("  busy", line("She's busy. Try again"));
    fresh(); screens_command("auto"); body.state = ST_LOWBATT; run(3000); tap(240, 240); tap(240, 240); run(500); tap(240, 188); run(500); go.n = 0; check("opened from the menu with the battery low: says so at once", is_open() && line(why_text(6)));
    tap(UP); check("  a tap starts nothing", empty() && line(why_text(6))); run(3000); check("  she isn't asked", !go.n);
    body.state = ST_IDLE; run(300); tap(UP); check("  charged: as ever", sum("10", "cm") && line("Hands off"));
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

// a phone's Stop (net.c calls step_stop()) in the second between the last tap and the step: what's waiting is over too
static void phone_stop(void)
{
    bool none = true, said = true, again = true;
    for (int t = 0; t <= 930; t += t < 800 ? 100 : 10) {
        fresh(); tap(UP); tap(UP); tap(UP); run(t); step_stop(); run(60); said &= empty() && line("Stopped");
        run(2500); none &= !go.n; said &= line("Stopped");
        tap(LEFT); again &= sum("45", "\xC2\xB0") && line("Hands off"); run(1200); again &= went(STEP_RIGHT, 45);
    }
    check("a phone's Stop 0 to 0.93 s after the last tap: she isn't sent off", none); check("  the number is gone, the line says Stopped", said); check("  a new tap afterwards works", again);
    fresh(); tap(UP); tap(UP); step_stop(); tap(UP); check("  right before the next tap: only that one counts", sum("10", "cm")); run(1200); check("    and she does it", went(STEP_FWD, 100));
    fresh(); tap(UP); stop_in_go = true; run(1200); check("  between the last look and the start: not sent off either", !stop_in_go && !go.n && empty() && line("Stopped")); run(3000); check("    nor later", !go.n);
    fresh(); step_stop(); run(100); check("  with nothing tapped: as ever", line(IDLE_TEXT)); tap(UP); run(1200); check("    the next tap too", went(STEP_FWD, 100));
    moving(); tap(240, 240); run(500); left_alone(); go.n = 0; tap(UP); run(1200); check("her own stop (a finger in a step) doesn't clear what's tapped after it", went(STEP_FWD, 100));
}

// left alone she sleeps (screens.c): not while she's about to go or drives, and then the sticks are free again
static void sleeping(void)
{
    const settings_t was = settings_get();
    settings_sleep(true); settings_wait(1);
    fresh(); run(58500); tap(UP); bool up = true; for (int i = 0; i < 1500; i += 5) { run(5); up &= is_open(); }
    check("just before she'd fall asleep a tap: she waits, goes, stays awake", up && went(STEP_FWD, 100) && !stops);
    body.state = ST_DRIVE; body.speed = 100; cmds = stops = 0; for (int i = 0; i < 70000; i += 50) { run(50); up &= is_open(); } check("  not during a step, however long", up && !stops && !cmds);
    moving(); ends(STEP_DONE, 0); left_alone(); run(55000); check("  after it: not yet", is_open());
    stops = cmds = 0; run(8000); check("  alone for a minute: asleep, the screen closed, the sticks let go", face_now() == FACE_ASLEEP && light == 10 && !held && !real_held() && stops && !line(IDLE_TEXT));
    go.n = cmds = stops = 0; tap(UP); run(2500); check("a touch where an arrow was only wakes her", face_now() == FACE_IDLE && !go.n && !held && sent(CMD_TOUCH) == 1 && cmds == 1);
    tap(240, 240); tap(240, 240); run(500); tap(240, 188); run(500); check("  then the menu and Drive as ever", is_open() && line(IDLE_TEXT) && !go.n);
    tap(UP); tap(UP); run(300); fingers = 1; pt.x = 470; pt.y = 200; run(70000); check("a finger that stays on her: awake, she doesn't go", is_open() && !go.n); fingers = 0; run(100);
    settings_wait(3); fresh(); run(121000); check("3 minutes set: the arrows close after 2 as before", face_now() == FACE_IDLE && !held); run(60500); check("  asleep a minute later", face_now() == FACE_ASLEEP);
    screens_command("auto"); settings_sleep(was.sleep); settings_wait(was.wait); tap(240, 240); run(1000);
}

// ---- the real step.c and a body after remote.py's rc(): what really moves her, and what she says then ----
static struct { int t, s, m, cmds; bool neutral, edge; int64_t heard, quiet, beat, mute, deaf; float v, w, x, h, way; int edge_at; } P;     // edge_at: mm, 0 = none
static void beat(int64_t t) { body.x = P.x; body.h = P.h * 10; body.speed = P.v; body.answers = true; P.beat = t; step_feed(&body); }
static void pico(void)
{
    int64_t t = us / 1000;
    if (t < P.mute) { if (t % 50 == 0) step_feed(NULL); return; }        // she says something: no heartbeat, nothing read
    bool f = wire.fresh && t >= P.deaf;
    wire.fresh = false;
    if (f) { P.t = wire.t; P.s = wire.s; P.m = wire.m; P.heard = t; }
    if (body.state != ST_DRIVE) {
        P.cmds = cmds;
        if (f && P.m != 255 && (P.t || P.s)) { body.state = ST_DRIVE; body.why = 0; P.neutral = P.edge = false; P.quiet = t; beat(t); }
    } else {
        if (f) P.neutral = P.m == 255 || (P.neutral && (P.t || P.s));
        for (; P.cmds < cmds; P.cmds++) {           // PAUSE, TOUCH, STOP
            P.neutral = true; body.why = 8;
            if (P.v || P.w) { P.v = P.w = 0; P.mute = P.quiet = t + 700; return; }
        }
        int a = t - P.heard > 300 ? 0 : P.t, b = t - P.heard > 300 ? 0 : P.s;
        if (a || b) P.quiet = t;
        if (P.neutral) a = b = 0;
        if (P.edge) { if (a > 0) a = 0; b = 0; }    // at an edge only backwards
        if (a > 0 && P.edge_at && P.x >= P.edge_at) { P.v = 0; body.why = 2; P.edge = P.neutral = true; beat(t); P.mute = P.quiet = t + 560; return; }
        float v = a ? (35 + 65 * (abs(a) - 6) / 94.f) * (a > 0 ? 1 : -1) : 0, w = b ? (12 + 48 * (abs(b) - 6) / 94.f) * (b > 0 ? -1 : 1) : 0;
        P.v += LV_CLAMP(-2, v - P.v, 2); P.w += LV_CLAMP(-2, w - P.w, 2);
        if (P.v) body.why = 0;
        P.x += P.v * .005f; P.h += P.w * .005f; P.way += (LV_ABS(P.v) + LV_ABS(P.w)) * .005f;
        if (!P.v && !P.w && t - P.quiet > 1500) { body.state = ST_IDLE; P.deaf = t + 450; beat(t); }
    }
    if (t - P.beat >= 50) beat(t); else if (t % 50 == 0) step_feed(NULL);
}
static void both(int ms) { for (; ms > 0; ms -= 5) { run(5); pico(); } }
static void rtap(int x, int y) { pt.x = x; pt.y = y; fingers = 1; both(60); fingers = 0; both(60); }
static void rfresh(void)
{
    real = false; fresh(); real = true;
    memset(&P, 0, sizeof P); memset(&wire, 0, sizeof wire); both(100); cmds = P.cmds = go.n = 0;
}
static void until_over(void) { for (int i = 0; i < 1500 && step_info().what != STEP_ON; i += 5) both(5); for (int i = 0; i < 20000 && step_info().what == STEP_ON; i += 5) both(5); }
static void with_the_real_step(void)
{
    rfresh(); rtap(UP); rtap(UP); both(8000); check("real step.c: 2 taps forward = 20 cm", LV_ABS(P.x - 200) < 10 && step_info().what == STEP_DONE && line(IDLE_TEXT));
    rfresh(); rtap(RIGHT); both(8000); check("  right arrow = 45 degrees to her left", LV_ABS(P.h - 45) < 5);
    bool ok = true;
    for (int t = 450; t < 3500; t += 150) { rfresh(); rtap(UP); until_over(); both(t); float w = P.way; rtap(UP); both(6000); ok &= LV_ABS(P.way - w - 100) < 15; }
    check("  the next step at any moment after one: goes, 10 cm", ok);
    ok = true;
    bool words = true;
    for (int t = 450; t < 3000; t += 150) {
        rfresh(); P.edge_at = 50; rtap(UP); rtap(UP); until_over(); both(100); words &= line(why_text(2));
        both(t - 100); float w = P.way; rtap(UP); ok &= sum("10", "cm"); both(1000); until_over(); both(100);
        words &= line(why_text(2)); ok &= P.way - w < 5;
    }
    check("edge, then forward again: counted, she doesn't move", ok); check("  and the line says the edge again", words);
    for (int t = 0; t < 2; t++) {                   // a phone's Stop while it waits, with the real step.c: 0.5 s before, and after the screen's last look
        rfresh(); rtap(UP); if (t) stop_in_go = true; else { both(500); step_stop(); } both(3000);
        check(t ? "  just before the start: she stays too" : "a phone's Stop before the step: she stays, the line says it", !stop_in_go && P.way < .5f && empty() && line("Stopped"));
    }
    words = true;
    for (int t = 100; t < 400; t += 20) {           // a finger that still meant to stop her, just after the edge did
        rfresh(); P.edge_at = 50; rtap(UP); rtap(UP); until_over(); both(t); rtap(UP); both(500); words &= empty() && line(why_text(2));
        float w = P.way; rtap(UP); words &= sum("10", "cm"); both(1000); until_over(); both(100); words &= line(why_text(2)) && P.way - w < 5;
    }
    check("  also with a late touch, 0.1 to 0.4 s after the edge", words);
    rfresh(); P.edge_at = 50; rtap(UP); rtap(UP); until_over(); both(700); rtap(DOWN); both(5000); check("  back works", LV_ABS(P.x + 50) < 10 && step_info().what == STEP_DONE);
    float most = 0; int before = 0, n = 0; bool after = true;
    for (int a = 850; a < 3600; a += 15) {          // from before she sets off to after she's there
        rfresh(); rtap(UP); rtap(UP); both(a); float w = P.way; bool on = step_info().what == STEP_ON, off = !go.n;
        pt.x = 240; pt.y = 180; fingers = 1; both(700); n++; before += off;
        most = LV_MAX(most, P.way - w); if (off) after &= P.way == w; if (on) after &= step_info().what == STEP_TOUCHED || (step_info().what == STEP_DONE && P.way - w < 1);      // or she was there already, a hair before the finger
        fingers = 0; w = P.way; both(6000); after &= off || P.way - w < 1;
    }
    printf("     (%d moments, %d before she set off: %.1f mm at most under the finger)\n", n, before, most);
    check("a finger at any moment: stops her, she doesn't go on afterwards", after && most < 20 && before > 5 && n - before > 100);
    ok = true;
    for (int t = 0; t < 3000; t += 100) for (int k = 0; k < 2; k++) {
        rfresh(); rtap(UP); until_over(); both(400 + t); float w = P.way; go.n = 0; pt.x = 404; pt.y = 280; fingers = k ? 3 : 1; both(k ? 700 : 2000); fingers = 0; both(4000); ok &= P.way - w < 1 && !go.n;
    }
    check("held after a step, one finger or three: starts nothing", ok);
    real = false; real_stop();
}
void sim_drive(void)
{
    adding_up(); the_second(); no_update(); stopping(); taking_over(); no_taps(); phone_stop(); sleeping(); words(); closing(); with_the_real_step();
    for (int i = 0; i < THEME_N; i++) {
        theme_t t; char f[40];
        snprintf(f, sizeof f, "theme %s", theme_at(i, &t)); screens_command(f);
        fresh(); tap(UP); tap(UP); snprintf(f, sizeof f, "drive-%s", theme_at(i, &t)); shot(f);
    }
    screens_command("theme appy"); screens_command("auto"); body = (body_t){0}; st = (step_t){0}; run(2500);
}

// a phone picks colours while the screen is open, 16 a second: what's counted, on and said stays, and she goes once
static void picks(int ms) { for (; ms > 0; ms -= 60) { pick_colours(); run(60); } }
void sim_drive_themes(void)
{
    fresh(); for (int i = 0; i < 3; i++) { tap(UP); pick_colours(); }
    int64_t t = us / 1000;
    picks(840); check("colours change while she counts: 30 cm stays, not before its second", sum("30", "cm") && line("Hands off") && !go.n && TH.own);
    picks(300); check("  then she goes, once, 300 mm", went(STEP_FWD, 300) && go.at - t >= 900 && go.at - t <= 1100);
    body.state = ST_DRIVE; body.speed = 100; cmds = 0; picks(3000); check("  on her way: not stopped, not again", go.n == 1 && !stops && !cmds && sum("30", "cm") && line("Touch her to stop"));
    tap(UP); check("  a touch still stops her", st.what == STEP_TOUCHED && sent(CMD_PAUSE) == 1 && empty() && line("Stopped")); body.speed = 0; picks(1600); body.state = ST_IDLE; picks(3000); check("  and she stays so", go.n == 1 && line("Stopped"));
    fresh(); pt.x = 240; pt.y = 180; fingers = 1; picks(240); fingers = 0; run(60); check("under a finger: one tap", sum("10", "cm") && !go.n);
    fingers = 1; picks(2000); fingers = 0; picks(900); check("  held: she waits", !go.n && sum("10", "cm")); picks(300); check("  lifted for a second: goes", went(STEP_FWD, 100));
    fresh(); for (int i = 0; i < 6; i++) tap(UP);
    pick_colours(); run(60); check("the words that go with it stay", sum("50", "cm") && line("50 cm is the most"));
    moving(); ends(STEP_BLOCKED, 2); left_alone(); picks(600); check("  why she stopped too", line(why_text(2)) && empty());
    fresh(); body.state = ST_DRIVE; body.speed = 100; run(300); cmds = 0; picks(600); check("a phone drives her: the colours don't stop her", !cmds && is_open() && line("Touch her to stop"));
    fresh(); int64_t from = us; while (held && us - from < 200000000) { if ((us - from) / 1000 < 100000) pick_colours(); run(60); } check("untouched for 2 minutes: closed, colours or not", !held && us - from < 125000000);
    for (int i = WEAR_FROM; i < WEARS; i++) {
        const char *n = wear(i);
        fresh(); tap(UP); tap(UP); seen("drive", i);
        char f[60]; snprintf(f, sizeof f, "  %s: arrows, cross", n);
        bool arrows = gap(240, 170, 190, 140) >= READS && gap(52, 52, 24, 40) >= READS;
        if (i >= THEME_N) check(f, arrows);
        moving(); seen("drive-moving", i); ends(STEP_BLOCKED, 16); seen("drive-blocked", i); left_alone();
    }
    wear(-1); screens_command("auto"); body = (body_t){0}; st = (step_t){0}; run(2500);
}

// a finger to stop a step, and another one before she stands, every redraw slow
void sim_drive_late(void)
{
    static const finger_at TWO[] = {{0, 1, UP}, {60, 0, UP}, {200, 1, UP}, {260, 0, UP}};
    for (int i = 0; i < 8; i++) {
        int n = 0, ok = 0, stop = 0;
        for (int ph = 0; ph < TS[i]; ph += 10) {
            moving(); play(TS[i], ph, TWO, 4, 1500, NULL); body.speed = 0; left_alone(); run(3000); n++; ok += !starts; stop += stops >= 1 && sent(CMD_PAUSE) >= 1;
        }
        char f[90]; snprintf(f, sizeof f, "  T %3d: two taps to stop a step: it stops, nothing starts", TS[i]); check(f, ok == n && stop == n);
    }
    for (int k = 0; k < 2; k++) {
        fresh(); starts = 0; if (k) step_stop();
        fingers = 1; pt.x = 240; pt.y = 180; redraws(40); fingers = 0; redraws(40); if (!k) step_stop();
        run(3000); check(k ? "  after the Stop: she goes" : "a tap, a phone's Stop, and only then it's read: nothing starts", starts == k && empty() == !k);
    }
    screens_command("auto"); body = (body_t){0}; run(2500);
}
