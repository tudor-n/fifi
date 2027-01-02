// One raw reading is not a charge level: standing still it jumped between 65 and 73 %. So the average of the last
// minute, and nothing from a move (the motors pull the voltage down) until she has rested.
#include "battery.h"

#define N 20                    // one every 3 s (the Pico measures no faster): about a minute
#define REST_MS 10000           // after a move, until the voltage is back up

static uint16_t ring[N];
static int n, at, sum;
static int64_t taken, rested;           // last one into the ring; no more before this
static volatile bool charging;
static volatile int shown = -1, light;  // aligned words: other tasks read and set them without a lock

static int curve(int mv)        // 2 Li-ion cells. 7010 = where the Pico stops her (6.6 x 1.062), 8210 = what her charger really
{                               // reached in November, by meter
    static const int V[][2] = {{7010, 0}, {7200, 8}, {7400, 29}, {7600, 53}, {7800, 69}, {8000, 85}, {8210, 100}};
    if (mv <= V[0][0]) return 0;
    for (int i = 1; i < 7; i++)
        if (mv < V[i][0]) return V[i - 1][1] + (V[i][1] - V[i - 1][1]) * (mv - V[i - 1][0]) / (V[i][0] - V[i - 1][0]);
    return 100;
}

// mV the screen's backlight takes off the reading (wires and ground, not charge). Against 10 %, measured on her standing still 1 Jan
static int screen_pull(int p) { return p <= 10 ? 0 : p < 30 ? (p - 10) * 25 / 20 : 25 + (p - 30) * 105 / 70; }

// Her charger lifts the reading at once and keeps it up; pulled out, it falls back. The newest 3 all past what was before by this
#define STEP_MV 80
static void plug(void)
{
    if (n < 2 * 3) return;
    int now[3], lo, hi, new = 0;
    for (int i = 0; i < 3; i++) new += now[i] = ring[(at + N - 1 - i) % N];
    lo = now[0] < now[1] ? now[0] : now[1]; if (now[2] < lo) lo = now[2];
    hi = now[0] > now[1] ? now[0] : now[1]; if (now[2] > hi) hi = now[2];
    int before = (sum - new) / (n - 3);
    if (charging ? hi > before - STEP_MV : lo < before + STEP_MV) return;
    charging = !charging;
    for (int i = 0; i < 3; i++) ring[2 - i] = now[i];     // the average starts over: the other kind of reading isn't in it
    n = at = 3; sum = new;
}

void battery_light(int percent) { light = percent; }

void battery_feed(int mv, bool still, int64_t ms)
{
    static int was = -1;
    int l = light;
    if (!still) rested = ms + REST_MS;
    if (was >= 0 && l != was && rested < ms + 4000) rested = ms + 4000;      // the Pico's reading may still be from before
    was = l;
    if (mv <= 3000) return;                             // no battery sense (USB)
    mv += screen_pull(l);
    if (!still || ms < rested) {                        // held. Nothing yet (restarted on the way): this one, not kept
        if (shown < 0) shown = curve(mv);
        return;
    }
    if (n && ms - taken < 3000) return;
    taken = ms;
    if (n < N) n++; else sum -= ring[at];
    sum += ring[at] = mv;
    at = (at + 1) % N;
    plug();
    shown = curve(sum / n);
}

int battery_percent(void) { return shown; }
bool battery_charging(void) { return charging; }
