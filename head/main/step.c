#include "step.h"
#include "map.h"
#include "net.h"
#include "touch.h"
#include <math.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

// her numbers, firmware/remote.py
#define CRAWL 100               // mm/s, full stick
#define CRAWL_TURN 60           // deg/s
#define STICK_MIN 7             // the smallest one that moves her: 36 mm/s, 12.5 deg/s
enum { W_NONE, W_LEFT, W_RIGHT, W_FRONT, W_STUCK, W_LIFTED, W_BATTERY, W_SENSOR, W_TOUCH, W_HELP = 12, W_LTHING, W_RTHING, W_LODD, W_RODD };

#define MS 1000LL
#define LET_GO (100 * MS)       // zeros first: after a touch or an edge the Pico wants the sticks let go
#define EASE_MM 30              // from here the stick goes down in a straight line
#define EASE_DEG 20
#define LEAD_MM 3.5f            // she's this much further than her heartbeat says, and than it takes to stop, at the smallest stick
#define LEAD_DEG 1.2f
#define SILENT (300 * MS)       // no heartbeat = over. From half of that on the sticks are let go: she stands by then
#define WAIT (1000 * MS)        // to get going
#define ASTRAY 300              // 0.1 deg off the heading a straight step began with: a wheel is blocked. Her stuck check's wiggle: up to 16 deg
#define ASTRAY_BACK 150         // no wiggle going back, and nothing looks for an edge there
#define NOWHERE (1500 * MS)     // in DRIVE and her place stays the same: nothing at her back would stop her
#define ROLL (300 * MS)         // after a step until her heartbeat says she stands
#define OURS (3000 * MS)        // after a step the Pico stays in DRIVE for 1.5 s, and for as long as it talks

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static step_t info;
static volatile bool hold;
static volatile bool soon;
static int64_t ended = -OURS;
static int64_t halted = -1;         // the last step_stop()
static unsigned halts;          // step_stop() so far
// the step that's on. Everything under mux, link_drive() too: whatever step_feed() was about to send, a stop comes after it
static struct {
    int dir, amount, last;      // last: heading, 0.1 deg. Going straight: the one at the start
    int64_t t0, beat, heard, wait, limit;       // heard: the last good read. wait: since when she should be getting going
    int64_t went; int wx, wy, wh;       // her place changed last, and where that was
    float x, y, co, si, done;
    uint8_t why0, thing;        // why she stood there before. A thing ahead, seen once
    bool old, stale;            // the DRIVE she's in is still the last step's; so is its why
    bool drove;                 // seen in DRIVE for this step
    bool letting;               // zeros still, no stick sent yet
} s;

static bool turning(void) { return s.dir >= STEP_LEFT; }
static void from_here(const body_t *b)
{
    float a = b->h * (float)M_PI / 1800;
    s.x = b->x; s.y = b->y; s.co = cosf(a); s.si = sinf(a); s.last = b->h; s.done = 0;
}
static void over(uint8_t what, uint8_t why)
{
    info.what = why == W_TOUCH && what == STEP_BLOCKED ? STEP_TOUCHED : what;
    info.why = info.what == STEP_TOUCHED ? W_NONE : why;
    ended = esp_timer_get_time();
    link_drive(0, 0, 255);
}
static int turn(int from, int to) { int d = to - from; return d > 1800 ? d - 3600 : d < -1800 ? d + 3600 : d; }
static void here(const body_t *b, int64_t now) { s.went = now; s.wx = b->x; s.wy = b->y; s.wh = b->h; }
static void measure(const body_t *b)
{
    if (turning()) {
        int d = turn(s.last, b->h);
        s.last = b->h;
        s.done += (s.dir == STEP_LEFT ? d : -d) / 10.0f;
    } else s.done = ((b->x - s.x) * s.co + (b->y - s.y) * s.si) * (s.dir == STEP_FWD ? 1 : -1);
    info.done = s.done > 0 ? lroundf(s.done) : 0;
}
static void feed(const body_t *b, bool news, bool touch, int64_t now)
{
    bool drive = b->state == ST_DRIVE;
    // a gap that's over now: by her own 300 ms rule she stands already, and the next stick would set her off again. Before DRIVE her
    // heartbeat may be silent for longer, she's only getting ready: there WAIT is the limit, not SILENT. Good reads may never be missing
    bool gap = now - s.heard > SILENT || (news && !s.letting && (s.drove || s.old) && now - s.beat > SILENT);
    if (b->answers) s.heard = now;
    if (news) s.beat = now;
    // in the last step's DRIVE she may still be saying something and read nothing: her next heartbeat says she has seen the zeros
    if (s.letting && now - s.t0 >= LET_GO && (news || !s.old)) { s.letting = false; s.wait = now; }
    if (s.letting) from_here(b); else measure(b);
    bool moved = s.done >= (turning() ? 2 : 3);
    if (!touch) { over(STEP_LOST, W_TOUCH); return; }           // no finger could stop her any more
    if (gap || !b->online || (drive && !s.letting && now - s.beat > SILENT)) { over(STEP_LOST, W_NONE); return; }
    if (b->state == ST_LOWBATT) { over(STEP_BLOCKED, W_BATTERY); return; }

    if (s.old && moved) { s.old = false; s.drove = true; here(b, now); }
    if (s.old && !drive) { s.old = s.stale = false; s.wait = now; }     // the last step's DRIVE ran out, she'll listen again in ~0.6 s
    if (drive && !s.old && !s.drove) { s.drove = true; s.wait = now; here(b, now); }
    if (drive && b->why != s.why0) s.stale = false;
    if (!drive && s.drove) { over(b->why && b->state == ST_STOPPED ? STEP_BLOCKED : STEP_LOST, b->state == ST_STOPPED ? b->why : W_NONE); return; }
    uint8_t why = drive && !s.stale ? b->why : W_NONE;
    bool thing = why == W_FRONT || why == W_LTHING || why == W_RTHING;
    // the Pico also says so for a moment as she sets off: two heartbeats in a row count
    if (thing && (!news || s.thing != why)) { if (news) s.thing = why; }
    else if ((why >= W_LEFT && why <= W_TOUCH) || (why >= W_HELP && why <= W_RODD)) { over(STEP_BLOCKED, why); return; }
    else if (!thing) s.thing = W_NONE;

    // at an edge the Pico only lets her go back, and says nothing: the reason is still the one from before
    bool edge = s.why0 == W_LEFT || s.why0 == W_RIGHT;
    if (!moved && (!s.drove || edge) && now - s.wait > WAIT) {
        uint8_t w = drive ? s.why0 : b->state == ST_IDLE && (b->why == W_LIFTED || b->why == W_SENSOR) ? b->why : W_NONE;
        over(w ? STEP_BLOCKED : STEP_LOST, w);
        return;
    }
    if (abs(b->x - s.wx) + abs(b->y - s.wy) >= 3 || abs(turn(s.wh, b->h)) >= 20) here(b, now);      // any change: in her own stuck check she wiggles
    bool astray = !turning() && abs(turn(s.last, b->h)) > (s.dir == STEP_BACK ? ASTRAY_BACK : ASTRAY);
    if (astray || now - s.t0 > s.limit || (s.drove && now - s.went > NOWHERE)) { over(STEP_BLOCKED, W_STUCK); return; }
    float left = s.amount - s.done;
    if (!s.letting && left <= (turning() ? LEAD_DEG : LEAD_MM)) { over(STEP_DONE, W_NONE); return; }

    int k = lroundf(STICK_MIN + (100 - STICK_MIN) * fminf(1, left / (turning() ? EASE_DEG : EASE_MM)));
    if (s.letting || (drive && now - s.beat > SILENT / 2)) k = 0;
    link_drive(s.dir == STEP_FWD ? k : s.dir == STEP_BACK ? -k : 0, s.dir == STEP_LEFT ? -k : s.dir == STEP_RIGHT ? k : 0, 1);
}

bool step_go(int dir, int amount, unsigned seen)
{
    if (dir < STEP_FWD || dir > STEP_RIGHT || amount < 1 || amount > (dir == STEP_FWD ? 500 : dir == STEP_BACK ? 200 : 180)) return false;
    if (!touch_alive() || map_info().nav == NAV_GOING || net_updating()) return false;
    portENTER_CRITICAL(&mux);
    body_t b = link_body();
    int64_t now = esp_timer_get_time();
    // standing in the DRIVE of the step before: she may go again. Not when somebody else's sticks move her in it
    bool ours = b.state == ST_DRIVE && !b.starting && now - ended < OURS && !link_steer() && (!b.speed || now - ended < ROLL);
    bool ok = seen == halts && info.what != STEP_ON && b.online && (ours || !link_moving(b)) && b.state != ST_LOWBATT && b.state != ST_BOOT && b.state != ST_UPDATE;
    if (ok) {
        s.dir = dir; s.amount = amount;
        s.t0 = s.beat = s.heard = s.wait = now;
        s.limit = 3000 * MS + 2 * amount * 1000 * MS / (turning() ? CRAWL_TURN : CRAWL);
        s.why0 = b.why; s.thing = W_NONE;
        s.old = s.stale = ours; s.drove = false; s.letting = true;
        from_here(&b);
        info = (step_t){STEP_ON, W_NONE, 0};
    }
    portEXIT_CRITICAL(&mux);
    return ok;
}
void step_stop(void)
{
    portENTER_CRITICAL(&mux);
    halts++;
    soon = false;
    halted = esp_timer_get_time();
    if (info.what == STEP_ON) over(STEP_TOUCHED, W_NONE);
    portEXIT_CRITICAL(&mux);
}
unsigned step_stops(void)
{
    portENTER_CRITICAL(&mux);
    unsigned n = halts;
    portEXIT_CRITICAL(&mux);
    return n;
}
int64_t step_stopped(void)
{
    portENTER_CRITICAL(&mux);
    int64_t t = halted;
    portEXIT_CRITICAL(&mux);
    return t < 0 ? -1 : t / 1000;
}
step_t step_info(void)
{
    portENTER_CRITICAL(&mux);
    step_t i = info;
    portEXIT_CRITICAL(&mux);
    return i;
}
void step_feed(const body_t *b)
{
    bool touch = touch_alive();
    body_t c = b ? *b : link_body();
    portENTER_CRITICAL(&mux);
    if (info.what == STEP_ON) feed(&c, b, touch, esp_timer_get_time());
    portEXIT_CRITICAL(&mux);
}
void step_hold(bool on)
{
    portENTER_CRITICAL(&mux);
    if (on && !hold) link_drive(0, 0, 255);     // a phone may be driving her just now: that ends here
    hold = on;
    portEXIT_CRITICAL(&mux);
}
bool step_held(void) { return hold; }
void step_soon(bool on) { soon = on; }
bool step_busy(void) { return soon || step_info().what == STEP_ON; }
