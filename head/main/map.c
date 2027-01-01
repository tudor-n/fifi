#include "map.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define N MAP_N
#define NN (N * N)
#define CORNER_X 70         // mm from her centre: where the corner sensors look at the desk
#define CORNER_Y 62
#define NOSE 65             // the front sensor
#define SEE_MAX 450         // mm: further away its cone is too wide to say where a thing is
#define EDGE 25             // mm above the desk reading
#define LOW 12              // mm nearer than the desk: a thing at that corner (200 + n in the heartbeat)
#define HARD 6              // cells round an edge or a thing where her middle can't go (her corners reach 88 mm)
#define HARD_T 4            // the same for a thing: brushing one isn't a fall, and the corner sensors catch it
#define SOFT 9              // ... where she'd rather not
#define TRIES 10            // stops at something new, per trip
#define TURNS 60            // other ways taken without stopping
#define SCORE 15            // cell: bits 0-3 how sure there's a thing, bit 5 felt (corner sensor / stuck), bit 6 desk seen, bit 7 the desk ends
#define FELT 32             // the front sensor may look over it: only a corner that sees bare desk there takes it away
#define SHORT_MM 30         // mm: an edge she sees further inside the drawn desk than this ...
#define SHORT_N 2           // ... so often in one trip: the drawing doesn't fit, or she isn't where she thinks
#define CONE 8              // deg to each side: nothing in there nearer than what the front sensor says
#define SAFE 64
#define CLIFF 128
#define THING 5             // score from which it counts: probably something. What it says from further than NEAR_BY goes up to SURE - 1 only
#define SURE 10             // ... seen from close by, or felt
#define NEAR_BY 250         // mm
#define STOP_AT 80          // mm: nearer than this in front stops her on a drawn way (remote.py FRONT_KEEP + 10)
#define MAYBE 50            // cost of going where there's probably something: worth a look before a long way round

#ifndef LOOK_IF
#define LOOK_IF (I.tries > 0)       // only once something stopped her. Before every trip (= 1) costs 5 s and gains nothing: 1200 simulated desks, 29 Dec
#endif
#ifndef LOOK_NEW
#define LOOK_NEW 50         // % of the ground around her that's new to her: from this much she looks around before she goes
#endif
#define LOOK_FAR 300        // mm: B closer than this: just go
#ifndef FREE
#define FREE 3
#define HIT 2
#endif
#define DOCK_OUT 280        // mm in front of the docked place: there she has room to turn (firmware/dock.py OUT, NEAR)
#define DOCK_SIDE 60        // ... and so far to her right she starts looking for the desk's end
#define DOCK_OFF 150        // mm: so far from that spot she may still begin
#define ERASE_MM 30         // round every point of the eraser
#define CLEAR 6             // evidence against a thing is kept too: a sloppy glimpse can't close a gap she has looked through

// Three layers. cell / odds: what her sensors say, the planner uses it. keep / keep_odds: learned for good, that's what goes into flash.
// drawn: the owner's shapes (mapdef_draw). She never writes into drawn, and nothing drawn gets into the other two
static uint8_t *cell, *keep, *drawn, *snap, *shape, *cost, *came;       // snap, shape = cell, drawn as the planner took them
static int8_t *odds, *keep_odds;
static uint32_t *dist_;
typedef struct { uint32_t f; uint32_t id; } node_t;
static node_t *heap;
#define HEAP_MAX (NN * 2)
static SemaphoreHandle_t mu;
static struct { float x, y, h; } T;             // her own x, y -> map: turn by h, then move
static map_info_t I;
static bool blind, dirty, known, stuck_seen, front_seen;
static bool learn = true, shapes, shaped;       // auto learn; this map has shapes; ... when the planner took them
static bool found;                              // cell / odds have something keep doesn't have (yet)
static bool just_on = true;                     // the first contact after the switch-on isn't over
static bool whole, from_0;                      // what she learned on this map is known; its only start point is A at 0, 0, 0, and it has no dock (she may have been switched on in it, or not)
static int short_n;                             // edges in this trip where the drawing says desk
static uint8_t epoch, last_state, last_why;
static int hx, hy, hh;                          // last good pose in her own numbers
static int lx, ly, lh;                          // ... when she got lost
static int bad_pose, rise_n[2], low_n[2];
static int16_t way[ROUTE_MAX][2];               // map frame
static int way_n, way_worst;
static uint8_t want_mode;
static bool seen_going;
static int turns, plan_worst;
static spot_t dock;                             // this map's, if I.has_dock
static bool parks, way_out;                     // she's at the dock now, dock.py does the rest; her way starts straight out of it
static int64_t sent_at, check_at;
static int check_h;
static unsigned checked, danger;               // danger goes up with every new edge / thing
static unsigned trip_n;                         // which trip: a way planned for the last one is never sent

static int64_t ms(void) { return esp_timer_get_time() / 1000; }
#define LOCK() xSemaphoreTake(mu, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(mu)
static int idx(float x, float y)                // -1 = off the map
{
    int i = (int)floorf(x / MAP_CELL) + N / 2, j = (int)floorf(y / MAP_CELL) + N / 2;
    return i < 1 || j < 1 || i >= N - 1 || j >= N - 1 ? -1 : j * N + i;
}
static float mid(int k) { return (k - N / 2 + 0.5f) * MAP_CELL; }
static float rad(float d) { return d * (float)M_PI / 180; }
static void turn(float a, float x, float y, float *ox, float *oy) { *ox = x * cosf(a) - y * sinf(a); *oy = x * sinf(a) + y * cosf(a); }

bool map_init(void)
{
    mu = xSemaphoreCreateMutex();
    cell = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    odds = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    keep = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    keep_odds = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    drawn = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    shape = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    snap = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    cost = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    came = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    dist_ = heap_caps_calloc(NN, sizeof *dist_, MALLOC_CAP_SPIRAM);
    heap = heap_caps_calloc(HEAP_MAX, sizeof *heap, MALLOC_CAP_SPIRAM);
    return mu && cell && odds && keep && keep_odds && drawn && shape && snap && cost && came && dist_ && heap;
}

// ---- where she is, what she sees ----
static void put(int i, uint8_t v)
{
    if (i < 0 || cell[i] == v) return;
    if (v & CLIFF && !(cell[i] & CLIFF)) danger++;
    cell[i] = v;
    I.ver++;
    found = true;
}
static void score(int i, int d, bool near)      // evidence for (+) or against (-) a thing in this cell
{
    if (i < 0) return;
    int s = odds[i] + d, top = near ? SCORE : odds[i] >= SURE ? odds[i] : SURE - 1;
    odds[i] = s < -CLEAR ? -CLEAR : s > top ? top : s;
    found = true;
    int was = cell[i] & SCORE, is = odds[i] >= SURE ? SURE : odds[i] >= (was ? THING - 2 : THING) ? THING : 0;
    if (was == is || (was == SURE && is)) return;
    cell[i] = (cell[i] & ~SCORE) | is;
    I.ver++;
    danger += is > was;
}
static void place_now(float mx, float my, float mh)             // she's at this spot of the map: works out T
{
    float x, y;
    T.h = mh - hh / 10.0f;
    turn(rad(T.h), hx, hy, &x, &y);
    T.x = mx - x;
    T.y = my - y;
}
static void whereami(void)
{
    float x, y, h = T.h + hh / 10.0f;
    turn(rad(T.h), hx, hy, &x, &y);
    I.x = lroundf(x + T.x);
    I.y = lroundf(y + T.y);
    while (h > 180) h -= 360;
    while (h < -180) h += 360;
    I.h = lroundf(h * 10);
}
static bool drives(uint8_t state) { return state == ST_DRIVE || state == ST_ROUTE; }
static bool on_trip(void) { return I.nav == NAV_GOING || drives(last_state); }       // new tries on the way to B are the same trip
static void forget(void) { memcpy(cell, keep, NN); memcpy(odds, keep_odds, NN); found = false; }
static void settle(void)                        // what she found: once the trip is over it's learned, or forgotten
{
    if (!found || on_trip()) return;
    bool other = memcmp(cell, keep, NN);
    if (learn) { memcpy(keep, cell, NN); memcpy(keep_odds, odds, NN); found = false; dirty |= other; }
    else forget();
    I.ver += other;
}
static bool drawn_desk(float x, float y)        // everything within SHORT_MM of here is drawn as desk
{
    int cx = (int)floorf(x / MAP_CELL), cy = (int)floorf(y / MAP_CELL), r = SHORT_MM / MAP_CELL + 1;
    for (int j = cy - r; j <= cy + r; j++) for (int i = cx - r; i <= cx + r; i++) {
        float dx = fmaxf(0, fmaxf(i * MAP_CELL - x, x - (i + 1) * MAP_CELL)), dy = fmaxf(0, fmaxf(j * MAP_CELL - y, y - (j + 1) * MAP_CELL));
        if (dx * dx + dy * dy > SHORT_MM * SHORT_MM) continue;
        int k = idx((i + 0.5f) * MAP_CELL, (j + 0.5f) * MAP_CELL);
        if (k < 0 || drawn[k] != D_GROUND) return false;
    }
    return true;
}
static void see(const body_t *b)
{
    // half-read numbers (the Pico was just writing them): a jump must be there twice
    int jump = abs(b->x - hx) + abs(b->y - hy), dh = abs(b->h - hh);
    if (dh > 1800) dh = 3600 - dh;
    bool moved_far = known && b->state != ST_BOOT && (jump > 120 || dh > 400);
    if (moved_far && ++bad_pose < 3) return;
    bad_pose = 0;
    uint8_t ep = b->flags >> 1;
    bool fresh = !known || ep != epoch || (b->state == ST_BOOT && last_state != ST_BOOT);
    if (on_trip()) just_on = false;
    bool off = drives(b->state) && !drives(last_state), new_why = b->why != last_why;
    last_state = b->state;
    last_why = b->why;
    epoch = ep;
    hx = b->x; hy = b->y; hh = b->h;
    if (fresh) {
        bool empty = just_on && whole && from_0 && !shapes;      // nothing to be wrong about: the map begins where she stands
        for (int i = 0; i < NN && empty; i++) empty = !cell[i];
        known = true;
        if (empty) { place_now(0, 0, 0); I.lost = false; I.same_ok = true; }
        else if (!I.lost) { I.lost = true; if (I.nav == NAV_GOING) { I.nav = NAV_STOPPED; way_n = 0; } I.ver++; }
        lx = hx; ly = hy; lh = hh;
    }
    if (b->state != ST_BOOT && b->flags) just_on = false;       // no flags: her number (epoch) isn't there yet, it still counts as a new one then
    if (I.lost) {                               // she drives without knowing where she is: the old place is gone
        int a = abs(hh - lh);
        if (off || hypotf(hx - lx, hy - ly) > 30 || (drives(b->state) && (a > 1800 ? 3600 - a : a) > 100)) I.same_ok = false;
    }
    if (short_n >= SHORT_N && b->state != ST_ROUTE) {       // the desk ends sooner than drawn. She has backed off and stands: nothing of this trip counts
        forget();
        short_n = 0;
        way_n = 0;
        I.lost = true;
        I.same_ok = false;
        I.nav = NAV_SHORT;
        I.ver++;
        link_send(CMD_STOP, 0);                 // in case another way is still waiting for her
    }
    if (I.lost) return;
    whereami();
    if (new_why && I.nav == NAV_GOING && (b->why == 1 || b->why == 2)) {
        float x, y;
        turn(rad(I.h / 10.0f), CORNER_X, b->why == 1 ? CORNER_Y : -CORNER_Y, &x, &y);
        short_n += drawn_desk(I.x + x, I.y + y);
    }
    // a drawn way stopped by something in front: that thing is on the map from now on, or the next way leads into it again (31 Dec, a leg: five stops)
    bool blocked = b->state == ST_STOPPED && b->why == 3;
    if (blocked && !front_seen && (b->flags & 1)) for (int k = -1; k <= 1; k++) {
        float x, y;
        turn(rad(I.h / 10.0f), NOSE + (b->front * 10 < STOP_AT ? b->front * 10 : STOP_AT) + 5, k * 20, &x, &y);
        int i = idx(I.x + x, I.y + y);
        if (i >= 0 && !(cell[i] & CLIFF)) score(i, SCORE + CLEAR, true);
    }
    if (!(b->state == ST_GESTURE && b->why == 3)) front_seen = blocked;     // backing home from a stopped emote: still that stop
    if (b->state == ST_DRIVE) blind = false;
    bool on = (b->state == ST_DRIVE || b->state == ST_ROUTE) && (b->flags & 1) && !blind;
    if (!on) { rise_n[0] = rise_n[1] = low_n[0] = low_n[1] = 0; stuck_seen = false; return; }
    float a = rad(I.h / 10.0f), x, y;
    // the ground she stands on
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (i * i + j * j <= 5) put(idx(I.x + i * MAP_CELL, I.y + j * MAP_CELL), SAFE);
    // the desk under her front corners
    for (int k = 0; k < 2; k++) {
        int rise = k ? b->right : b->left, low = rise > 199 ? rise - 200 : 0;
        if (low) rise = 0;
        turn(a, CORNER_X, k ? -CORNER_Y : CORNER_Y, &x, &y);
        int i = idx(I.x + x, I.y + y);
        rise_n[k] = rise > EDGE ? rise_n[k] + 1 : 0;
        if (rise_n[k] >= 2 || (rise_n[k] && b->why == 1 + k)) { if (i >= 0) put(i, CLIFF); }
        else if (rise < 10 && low < 6 && i >= 0) { put(i, (cell[i] | SAFE) & ~FELT); score(i, -1, true); }      // bare desk: nothing stands there (any more)
        low_n[k] = low > LOW ? low_n[k] + 1 : 0;
        if ((low_n[k] >= 2 || b->why == 13 + k) && i >= 0 && !(cell[i] & CLIFF)) { cell[i] |= FELT; score(i, SCORE + CLEAR, true); }
    }
    // things in front: free up to there, then something
    int d = b->front == 255 ? 9999 : b->front * 10;
    for (int s = NOSE + 10; s < NOSE + (d > SEE_MAX ? SEE_MAX : d - 40); s += MAP_CELL) {
        int last = -1;
        for (int q = -CONE; q <= CONE; q += 2) {
            turn(a, NOSE, 0, &x, &y);
            float u = a + rad(q);
            int i = idx(I.x + x + (s - NOSE) * cosf(u), I.y + y + (s - NOSE) * sinf(u));
            if (i >= 0 && i != last && !(cell[i] & FELT)) score(i, -FREE, true);
            last = i;
        }
    }
    if (d > 10 && d <= SEE_MAX)
        for (int k = -1; k <= 1; k++) {
            turn(a + k * rad(5), NOSE + d + 5, 0, &x, &y);
            int i = idx(I.x + x, I.y + y);
            if (i >= 0 && !(cell[i] & CLIFF)) score(i, k ? 1 : HIT, d < NEAR_BY);
        }
    // stuck on something the sensor looks over
    if (b->why != 4) stuck_seen = false;
    else if (!stuck_seen) {
        stuck_seen = true;
        for (int k = -2; k <= 2; k++) { turn(a, NOSE + 15, k * 20, &x, &y); int i = idx(I.x + x, I.y + y); if (i >= 0) { cell[i] |= FELT; score(i, SCORE + CLEAR, true); } }
    }
}
void map_feed(const body_t *b)
{
    LOCK();
    see(b);
    settle();
    UNLOCK();
}

// ---- the way ----
static bool known_ground(int i)                 // drawn as desk: not where an edge probably goes on, or something probably stands
{
    return snap[i] & SAFE || (shaped && shape[i] == D_GROUND && cost[i] < MAYBE);
}
static bool line_ok(int a, int b, int worst, bool ground)       // straight from cell to cell: nothing hard, nothing worse than worst (only known ground)
{
    int x0 = a % N, y0 = a / N, x1 = b % N, y1 = b / N, n = 2 * (abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0));
    for (int i = 0; i <= n; i++) {
        int x = x0 + (int)lroundf((float)(x1 - x0) * i / (n ? n : 1)), y = y0 + (int)lroundf((float)(y1 - y0) * i / (n ? n : 1));
        if (cost[y * N + x] > worst || (ground && !known_ground(y * N + x))) return false;
    }
    return true;
}
static void soft(int i)                         // probably an edge: only if there's no other way
{
    for (int y = -HARD; y <= HARD; y++) for (int x = -HARD; x <= HARD; x++) {
        int k = i + y * N + x;
        if (x * x + y * y <= HARD * HARD && k >= 0 && k < NN && cost[k] < 55 && !(snap[k] & SAFE)) cost[k] = 55;
    }
}
static void disc(int i, int hard, uint8_t in)
{
    int x0 = i % N, y0 = i / N;
    for (int y = -SOFT; y <= SOFT; y++) for (int x = -SOFT; x <= SOFT; x++) {
        int r2 = x * x + y * y, X = x0 + x, Y = y0 + y;
        if (r2 > SOFT * SOFT || X < 0 || Y < 0 || X >= N || Y >= N) continue;
        uint8_t c = r2 <= hard * hard ? in : 40 - 3 * (int)sqrtf(r2);
        if (cost[Y * N + X] < c) cost[Y * N + X] = c;
    }
}
static void take(void)                          // for the planner, under LOCK
{
    memcpy(snap, cell, NN);
    shaped = shapes;
    if (shaped) memcpy(shape, drawn, NN);
}
static void drawn_costs(void)                   // the shapes on top: into cost, and into snap for who asks there
{
    for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) {
        int i = y * N + x;
        uint8_t v = shape[i];
        if (v != D_CLIFF && v != D_SURE) continue;
        snap[i] = v == D_CLIFF ? snap[i] | CLIFF : (snap[i] & ~SCORE) | SURE;
        cost[i] = 255;
        bool rim = false;                       // keeping away from its rim is enough
        for (int b = -N; b <= N && !rim; b += N) rim = shape[i + b - 1] != v || shape[i + b] != v || shape[i + b + 1] != v;
        if (rim) disc(i, v == D_CLIFF ? HARD : HARD_T, 255);
    }
}
static void costs(void)                         // snap, shape -> cost: 255 = no, else what a step costs extra
{
    static uint32_t edge[600];
    int n = 0;
    for (int i = 0; i < NN; i++) cost[i] = snap[i] & SAFE ? 0 : 3;
    for (int i = 0; i < N; i++) cost[i] = cost[NN - 1 - i] = cost[i * N] = cost[i * N + N - 1] = 255;
    for (int i = 0; i < NN; i++) {
        if (snap[i] & CLIFF) { disc(i, HARD, 255); if (n < 600) edge[n++] = i; }
        else if ((snap[i] & SCORE) >= THING) disc(i, HARD_T, (snap[i] & SCORE) >= SURE ? 255 : MAYBE);
    }
    // a desk's edge is a line: between two edge spots close together it goes on
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) {
        int dx = (int)(edge[b] % N) - (int)(edge[a] % N), dy = (int)(edge[b] / N) - (int)(edge[a] / N), r2 = dx * dx + dy * dy;
        if (r2 < 9 || r2 > 15 * 15) continue;
        int k = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        for (int s = 1; s < k; s++) {
            int i = ((int)(edge[a] / N) + (int)lroundf((float)dy * s / k)) * N + (int)(edge[a] % N) + (int)lroundf((float)dx * s / k);
            if (!(snap[i] & (SAFE | CLIFF))) { snap[i] |= CLIFF; disc(i, HARD, 255); }
        }
        for (int way = -1; way <= 1; way += 2) for (int s = 1; s < 20; s++) {       // ... and probably goes on past them
            float q = way * s / sqrtf(r2);
            int from = way < 0 ? edge[a] : edge[b], x = from % N + (int)lroundf(dx * q), y = from / N + (int)lroundf(dy * q);
            if (x < 1 || y < 1 || x >= N - 1 || y >= N - 1 || snap[y * N + x] & SAFE) break;
            if (cost[y * N + x] < 55) soft(y * N + x);          // else it's done already
        }
    }
    if (shaped) drawn_costs();                  // last: a drawn edge is where it's drawn, it doesn't go on. And drawn ground doesn't end the guess above
}
static int heap_n;
static void push(uint32_t f, uint32_t id)
{
    if (heap_n >= HEAP_MAX) return;
    int i = heap_n++;
    while (i && heap[(i - 1) / 2].f > f) { heap[i] = heap[(i - 1) / 2]; i = (i - 1) / 2; }
    heap[i] = (node_t){f, id};
}
static uint32_t pop(uint32_t *f)
{
    node_t top = heap[0], x = heap[--heap_n];
    int i = 0;
    while (1) {
        int c = 2 * i + 1;
        if (c >= heap_n) break;
        if (c + 1 < heap_n && heap[c + 1].f < heap[c].f) c++;
        if (heap[c].f >= x.f) break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = x;
    *f = top.f;
    return top.id;
}
static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static uint32_t guess(int a, int b)
{
    int x = abs(a % N - b % N), y = abs(a / N - b / N);
    return 10 * (x > y ? x : y) + 4 * (x > y ? y : x);
}
// From where she is to B. Fills p (map frame), returns the number of points, 0 = no way. near = B itself is taken.
static int plan(int sx, int sy, int gx, int gy, int16_t p[][2], bool *near, bool *all_known)
{
    int s = idx(sx, sy), g = idx(gx, gy);
    *near = false;
    if (s < 0 || g < 0) return 0;
    costs();
    // too close to something already: she may get out of there
    for (int y = -HARD - 2; y <= HARD + 2; y++) for (int x = -HARD - 2; x <= HARD + 2; x++) {
        int i = s + y * N + x, X = s % N + x, Y = s / N + y;
        if (X > 0 && Y > 0 && X < N - 1 && Y < N - 1 && x * x + y * y <= (HARD + 2) * (HARD + 2) && cost[i] == 255 && !(snap[i] & CLIFF) && (snap[i] & SCORE) < SURE) cost[i] = 60;
    }
    cost[s] = 0;
    if (cost[g] >= 60) {
        int best = -1, b2 = 9 * 9;
        for (int y = -8; y <= 8; y++) for (int x = -8; x <= 8; x++) {
            int X = g % N + x, Y = g / N + y;
            if (X > 0 && Y > 0 && X < N && Y < N && cost[Y * N + X] < 60 && x * x + y * y < b2) { b2 = x * x + y * y; best = Y * N + X; }
        }
        if (best < 0) return 0;
        g = best;
        *near = true;
    }
    memset(dist_, 255, NN * 4);
    heap_n = 0;
    dist_[s] = 0;
    push(guess(s, g), s);
    while (heap_n) {
        uint32_t f, i = pop(&f);
        if ((int)i == g) break;
        if (f > dist_[i] + guess(i, g)) continue;
        for (int k = 0; k < 8; k++) {
            int j = i + DY[k] * N + DX[k];
            if (cost[j] == 255) continue;
            uint32_t d = dist_[i] + (k & 1 ? 14 : 10) * (10 + cost[j]) / 10;
            if (d < dist_[j]) { dist_[j] = d; came[j] = k; push(d + guess(j, g), j); }
        }
    }
    if (dist_[g] == UINT32_MAX) return 0;
    plan_worst = MAYBE - 1;
    for (int i = g; i != s; i -= DY[came[i]] * N + DX[came[i]]) if (cost[i] > plan_worst) plan_worst = cost[i];
    // back from B, then as few straight pieces as possible
    int len = 0;
    uint32_t *r = (uint32_t *)heap;
    for (int i = g; i != s && len < NN; i -= DY[came[i]] * N + DX[came[i]]) r[len++] = i;
    r[len++] = s;
    int n = 0;
    *all_known = true;
    for (int k = 0; k < len; k++) if (!known_ground(r[k])) *all_known = false;
    p[n][0] = sx; p[n++][1] = sy;
    for (int k = len - 1; k > 0;) {
        int far = k - 1, worst = cost[r[k]];
        for (int q = k - 1; q >= 0 && k - q < 150; q--) {
            if (cost[r[q]] > worst) worst = cost[r[q]];
            if (line_ok(r[k], r[q], worst < 254 ? worst : 254, false)) far = q;
        }
        if (shaped && !line_ok(r[k], r[far], 255, true)) *all_known = false;    // the straight piece may lie elsewhere than the cells it stands for
        k = far;
        if (n >= ROUTE_MAX) return 0;
        bool end = k == 0 && !*near;
        p[n][0] = end ? gx : mid(r[k] % N);
        p[n++][1] = end ? gy : mid(r[k] / N);
    }
    return n;
}
// a spot seen from the dock (x = out of it, y = her left in there) <-> the map
static void from_dock(float x, float y, float *mx, float *my) { turn(rad(dock.h / 10.0f), x, y, mx, my); *mx += dock.x; *my += dock.y; }
static bool in_dock(int x, int y, int h, float *out)            // in it, or on her way straight out: she can't turn there. *out = how far out
{
    if (!I.has_dock) return false;
    float side;
    int dh = abs(h - dock.h) % 3600;
    turn(-rad(dock.h / 10.0f), x - dock.x, y - dock.y, out, &side);
    return *out > -60 && *out < DOCK_OUT - 25 && fabsf(side) < 45 && (dh > 1800 ? 3600 - dh : dh) < 250;
}
static bool way_free(void)                      // is the rest of the way still free on the map of now?
{
    float best = 1e9f;
    int at = 0;
    for (int i = 0; i + 1 < way_n; i++) {       // the piece she's on = the closest
        float ax = way[i][0], ay = way[i][1], dx = way[i + 1][0] - ax, dy = way[i + 1][1] - ay, l = dx * dx + dy * dy;
        float u = l > 0 ? ((I.x - ax) * dx + (I.y - ay) * dy) / l : 0;
        u = u < 0 ? 0 : u > 1 ? 1 : u;
        float d = hypotf(ax + u * dx - I.x, ay + u * dy - I.y);
        if (d < best) { best = d; at = i; }
    }
    costs();
    int from = idx(I.x, I.y);
    float out;
    if (way_out && way_n > 1 && in_dock(I.x, I.y, I.h, &out)) { at = 1; from = idx(way[1][0], way[1][1]); }        // out of the dock there's one way only
    for (int i = at + 1; i < way_n; i++) {
        int to = idx(way[i][0], way[i][1]);
        if (from < 0 || to < 0) return false;
        if (i == at + 1) {                      // skip what's right around her
            int x = to % N - from % N, y = to / N - from / N, l = (int)hypotf(x, y);
            if (l > HARD + 2) from += (int)lroundf((float)y * (HARD + 2) / l) * N + (int)lroundf((float)x * (HARD + 2) / l);
            else { from = to; continue; }
        }
        if (!line_ok(from, to, way_worst, false)) return false;
        from = to;
    }
    return true;
}
static int new_ground(int x, int y)             // % of the cells 10-30 cm around that nothing is known about
{
    int n = 0, all = 0, r = 300 / MAP_CELL;
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        int k = idx(x + i * MAP_CELL, y + j * MAP_CELL), q = i * i + j * j;
        if (q > r * r || q < 25) continue;
        all++;
        n += k >= 0 && !cell[k] && !odds[k];
    }
    return 100 * n / all;
}
static bool over(unsigned trip) { return I.nav != NAV_GOING || trip != trip_n; }      // stopped, or another one has begun
static void end(unsigned trip, uint8_t how) { LOCK(); if (!over(trip)) { I.nav = how; way_n = 0; I.ver++; } UNLOCK(); }
static void send(bool goes_on)                  // plan from here and off she goes
{
    static int16_t p[ROUTE_MAX + 3][2];
    bool near = false, sure = false;
    LOCK();
    take();
    unsigned trip = trip_n, seen = danger;
    map_info_t i = I;
    float th = T.h, tx = T.x, ty = T.y;
    spot_t d = dock;
    float far = 0, fx = i.x, fy = i.y;
    bool leaves = in_dock(i.x, i.y, i.h, &far);
    if (leaves) from_dock(DOCK_OUT, 0, &fx, &fy);
    bool look = !leaves && LOOK_IF && !link_moving(link_body()) && hypotf(i.x - i.bx, i.y - i.by) > LOOK_FAR && new_ground(i.x, i.y) >= LOOK_NEW;
    UNLOCK();
    if (i.to_dock && leaves && far < 25) { end(trip, NAV_THERE); return; }          // she's in it
    int n = !leaves && hypotf(i.x - i.bx, i.y - i.by) < 15 ? -1 : plan(lroundf(fx), lroundf(fy), i.bx, i.by, p + leaves, &near, &sure);
    if (leaves && n > 0) {
        p[0][0] = i.x; p[0][1] = i.y;
        n = n < ROUTE_MAX ? n + 1 : 0;
    }
    if (over(trip) || short_n >= SHORT_N) return;           // while she planned
    if (i.to_dock) {
        if (n > 0 && near && hypotf(p[n - 1][0] - i.bx, p[n - 1][1] - i.by) > DOCK_OFF) n = 0;
        if (n < 0 || (n > 0 && !leaves && hypotf(i.x - p[n - 1][0], i.y - p[n - 1][1]) < 40)) {         // there already: only the dock is left
            for (int k = 0; k < 2; k++) { p[k][0] = i.x; p[k][1] = i.y; }
            n = 2;
        }
        near = false;
        if (n + 2 > ROUTE_MAX) n = 0;
    }
    if (n < 0 || (near && n > 0 && hypotf(i.x - p[n - 1][0], i.y - p[n - 1][1]) < 40)) { if (link_moving(link_body())) link_send(CMD_STOP, 0); end(trip, near ? NAV_NEAR : NAV_THERE); return; }
    if (n < 2) {
        if (link_moving(link_body())) link_send(CMD_STOP, 0);
        end(trip, NAV_NOWAY);
        return;
    }
    int all = n;
    if (i.to_dock) {                            // where the dock is, for dock.py: not a part of her way
        float x, y;
        turn(rad(d.h / 10.0f), DOCK_OUT, 0, &x, &y);
        p[all][0] = lroundf(d.x + x); p[all++][1] = lroundf(d.y + y);
        p[all][0] = d.x; p[all++][1] = d.y;
    }
    int16_t own[ROUTE_MAX][2];                  // in her own x, y
    for (int k = 0; k < all; k++) {
        float x, y;
        turn(-rad(th), p[k][0] - tx, p[k][1] - ty, &x, &y);
        own[k][0] = lroundf(x);
        own[k][1] = lroundf(y);
    }
    if (!link_path(own, all, (want_mode == 2 && sure ? 2 : 1) | 128 | (goes_on ? 64 : 0) | (look ? 32 : 0) | (i.to_dock ? 16 : 0))) return;          // the link is busy: next tick
    LOCK();
    bool stopped = over(trip);                  // while link_path() waited: the Stop is already queued, ahead of the way
    if (!stopped) {
        memcpy(way, p, sizeof way);
        way_n = n;
        way_worst = plan_worst;
        way_out = leaves;
        parks = false;
        I.ver++;
        checked = seen;                         // what came while she planned isn't in this way yet
    }
    UNLOCK();
    if (stopped) { link_send(CMD_STOP, 0); return; }        // so it's said again, last
    sent_at = ms();
    seen_going = false;
}
void map_tick(void)
{
    unsigned trip = trip_n;
    int n = way_n;
    if (I.nav != NAV_GOING) return;
    body_t b = link_body();
    int64_t now = ms();
    if (!b.online) { if (now - sent_at > 5000) end(trip, NAV_STOPPED); return; }
    if (short_n >= SHORT_N) return;             // map_feed ends this trip as soon as she stands
    if (!n) {                                   // B is new
        if (sent_at && now - sent_at > 4000) { end(trip, NAV_STOPPED); return; }
        if (!sent_at) sent_at = now;
        if (b.state != ST_ROUTE) send(I.tries > 0);
        return;
    }
    if (b.state == ST_ROUTE) {
        seen_going = true;
        if (I.to_dock && hypotf(way[n - 1][0] - I.x, way[n - 1][1] - I.y) < 40) parks = true;
        if (parks) return;                      // what she meets now dock.py has to deal with: another way wouldn't help
        if (danger != checked && now - check_at > 300) {
            int dh = abs(I.h - check_h);
            check_at = now;
            check_h = I.h;
            if (dh > 40 && dh < 3560) return;                   // turning on the spot: what she sees now is smeared, look again in a moment
            checked = danger;
            LOCK();
            take();
            UNLOCK();
            if (!way_free()) {
                if (++turns > TURNS) { link_send(CMD_STOP, 0); end(trip, NAV_GAVE_UP); return; }
                send(true);
                seen_going = true;
            }
        }
        return;
    }
    if (!seen_going) { if (now - sent_at > 4000) end(trip, NAV_STOPPED); return; }        // she hasn't started yet
    if (b.state == ST_DOCKED && b.why == 10) {
        end(trip, !I.to_dock && hypotf(way[n - 1][0] - I.bx, way[n - 1][1] - I.by) > 25 ? NAV_NEAR : NAV_THERE);
        return;
    }
    if (b.state == ST_STOPPED && ((b.why >= 1 && b.why <= 4) || b.why == 13 || b.why == 14)) {                         // edge, thing, stuck: it's on the map now
        // a thing on B, or right behind it: she stops ~14 cm (middle to thing) before it, closer she won't get
        const int16_t *e = way[n - 1];
        bool taken = hypotf(e[0] - I.bx, e[1] - I.by) > 25;
        if (b.why >= 3 && !I.to_dock && (taken ? hypotf(e[0] - I.x, e[1] - I.y) < 130 : I.tries >= 2 && hypotf(I.bx - I.x, I.by - I.y) < 90)) { end(trip, NAV_NEAR); return; }
        if (++I.tries > TRIES) { end(trip, NAV_GAVE_UP); return; }
        LOCK();
        way_n = 0;
        UNLOCK();
        sent_at = 0;
        return;
    }
    end(trip, NAV_STOPPED);
}
static bool go(int x, int y, uint8_t mode, bool to_dock)
{
    LOCK();
    if (to_dock) {
        float mx, my;
        from_dock(DOCK_OUT, -DOCK_SIDE, &mx, &my);
        x = lroundf(mx); y = lroundf(my);
    }
    bool ok = known && !I.lost && short_n < SHORT_N && idx(x, y) >= 0 && (!to_dock || I.has_dock);
    if (ok) {
        settle();                               // the last trip's, if no heartbeat came since
        blind = false;
        I.bx = x; I.by = y; I.tries = 0; turns = 0;
        I.to_dock = to_dock;
        parks = way_out = false;
        want_mode = mode;
        way_n = 0;
        short_n = 0;
        sent_at = 0;
        trip_n++;
        I.nav = NAV_GOING;
        I.ver++;
    }
    UNLOCK();
    return ok;
}
bool map_go(int x, int y, uint8_t mode) { return go(x, y, mode, false); }
bool map_dock(uint8_t mode) { return go(0, 0, mode, true); }
void map_stop(void) { if (I.nav == NAV_GOING) end(trip_n, NAV_STOPPED); }
void map_blind(bool on) { blind = on; }

// ---- which map, and where on it ----
static bool put_her(float x, float y, float h)  // under LOCK
{
    if (!known || on_trip()) return false;
    place_now(x, y, h);
    whereami();
    just_on = false;
    I.lost = false;
    I.same_ok = true;
    I.nav = NAV_NONE;
    I.ver++;
    return true;
}
bool map_put(spot_t s)
{
    LOCK();
    bool ok = put_her(s.x, s.y, s.h / 10.0f);
    UNLOCK();
    return ok;
}
bool map_same(void)
{
    LOCK();
    bool ok = I.same_ok && put_her(I.x, I.y, I.h / 10.0f);
    UNLOCK();
    return ok;
}
static void take_over(const mapdef_t *d, uint8_t **grid)        // under LOCK. *grid = the shapes in cells; the old ones come back in it
{
    uint8_t *old = drawn;
    drawn = *grid;
    *grid = old;
    shapes = d->n_rect || d->n_line;
    const spot_t *a = &d->start[0];
    from_0 = d->starts == 1 && !d->has_dock && !a->x && !a->y && !a->h;
    learn = d->learn;
    I.has_dock = d->has_dock;
    dock = d->dock;
    danger++;                                   // is her way still free?
    I.ver++;
}
void map_shapes(const mapdef_t *d)
{
    uint8_t *g = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    if (g) mapdef_draw(d, g);                   // takes a while: not under LOCK
    LOCK();
    settle();                                   // by the switch as it was
    if (g) take_over(d, &g);
    else { mapdef_draw(d, drawn); take_over(d, &drawn); }       // no memory: she waits, but never drives by the old shapes
    UNLOCK();
    free(g);
}
void map_erase(const uint8_t *xy, int n)
{
    LOCK();
    for (; n > 0; n--, xy += 4) {
        int x = (int16_t)(xy[0] | xy[1] << 8), y = (int16_t)(xy[2] | xy[3] << 8), r = ERASE_MM / MAP_CELL + 1;
        for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
            int k = idx(x + i * MAP_CELL, y + j * MAP_CELL);
            if (k < 0 || hypotf(mid(k % N) - x, mid(k / N) - y) > ERASE_MM) continue;
            dirty |= keep[k] != 0;
            cell[k] = keep[k] = 0;
            odds[k] = keep_odds[k] = 0;
        }
    }
    I.ver++;
    UNLOCK();
}
map_info_t map_info(void) { return I; }

// ---- to the phone / flash ----
static int kind(uint8_t c) { return c & CLIFF ? 3 : (c & SCORE) >= THING ? 2 : c & SAFE ? 1 : 0; }
static int pack(const uint8_t *from, uint8_t version, uint8_t *o)       // under LOCK
{
    int x0 = N, y0 = N, x1 = -1, y1 = -1;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        if (!kind(from[y * N + x])) continue;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        y1 = y;
    }
    int w = x1 < 0 ? 0 : x1 - x0 + 1, h = x1 < 0 ? 0 : y1 - y0 + 1;
    int16_t head[4] = {w ? x0 - N / 2 : 0, w ? y0 - N / 2 : 0, w, h};
    o[0] = 'M'; o[1] = version;
    memcpy(o + 2, head, 8);
    int n = 10, k = 0, bits = version == 1 ? 0 : (w * h + 7) / 8;
    uint8_t *trip = o + n + (w * h + 3) / 4;
    memset(o + n, 0, (w * h + 3) / 4 + bits);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++, k++) {
        int i = (y0 + y) * N + x0 + x, c = kind(from[i]);
        o[n + k / 4] |= c << (k % 4 * 2);
        if (bits && c && !learn && c != kind(keep[i])) trip[k / 8] |= 1 << (k % 8);
    }
    return n + (w * h + 3) / 4 + bits;
}
int map_pack(uint8_t *o)
{
    LOCK();
    int n = pack(cell, 2, o);
    o[n++] = way_n;
    memcpy(o + n, way, 4 * way_n);
    n += 4 * way_n;
    UNLOCK();
    return n;
}
int map_pack_cells(uint8_t *o)
{
    LOCK();
    int n = pack(keep, 1, o);
    UNLOCK();
    o[n++] = 0;
    return n;
}
static void unpack(const uint8_t *in, int len, uint8_t *c, int8_t *o)   // c, o are all zeros, and stay so when it's damaged
{
    int16_t q[4];
    if (len < 11 || in[0] != 'M' || in[1] != 1) return;
    memcpy(q, in + 2, 8);
    int x0 = q[0] + N / 2, y0 = q[1] + N / 2;
    if (q[2] < 1 || q[3] < 1 || x0 < 0 || y0 < 0 || x0 + q[2] > N || y0 + q[3] > N || 10 + (q[2] * q[3] + 3) / 4 > len) return;
    for (int y = 0, k = 0; y < q[3]; y++) for (int x = 0; x < q[2]; x++, k++) {
        int v = in[10 + k / 4] >> (k % 4 * 2) & 3, i = (y0 + y) * N + x0 + x;
        c[i] = v == 3 ? CLIFF : v == 2 ? THING : v == 1 ? SAFE : 0;
        o[i] = v == 2 ? THING + 2 : 0;
    }
}
bool map_load(const mapdef_t *d, const uint8_t *cells, int len)
{
    uint8_t *g = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM), *c = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    int8_t *o = heap_caps_calloc(1, NN, MALLOC_CAP_SPIRAM);
    bool ok = g && c && o;
    if (ok) {
        mapdef_draw(d, g);
        unpack(cells, len, c, o);
        LOCK();
        ok = !on_trip();
        if (ok) {                               // all of it at once: she never knows half of two maps
            uint8_t *c0 = keep;
            int8_t *o0 = keep_odds;
            keep = c; keep_odds = o;
            c = c0; o = o0;
            take_over(d, &g);
            forget();
            if (known) just_on = false;
            whole = len >= 0;
            dirty = false;
            way_n = 0;
            short_n = 0;
            I.lost = true;
            I.same_ok = false;
            I.nav = NAV_NONE;
        }
        UNLOCK();
    }
    free(g);
    free(c);
    free(o);
    return ok;
}
bool map_worth_saving(void) { return dirty; }
void map_saved(void) { dirty = false; }
