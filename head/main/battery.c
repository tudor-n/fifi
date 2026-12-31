// One raw reading is not a charge level: standing still it jumped between 65 and 73 %. So the average of the last
// minute, and nothing from a move (the motors pull the voltage down) until she has rested.
#include "battery.h"

#define N 20                    // one every 3 s (the Pico measures no faster): about a minute
#define REST_MS 10000           // after a move, until the voltage is back up

static uint16_t ring[N];
static int n, at, sum;
static int64_t taken, rested;           // last one into the ring; no more before this
static volatile int shown = -1;         // one aligned word: other tasks read it without a lock

static int curve(int mv)        // 2 Li-ion cells. 6917 = where the Pico stops her (6.6 x 1.048), 8210 = what her charger really
{                               // reached in November, by meter
    static const int V[][2] = {{6917, 0}, {7200, 8}, {7400, 29}, {7600, 53}, {7800, 69}, {8000, 85}, {8210, 100}};
    if (mv <= V[0][0]) return 0;
    for (int i = 1; i < 7; i++)
        if (mv < V[i][0]) return V[i - 1][1] + (V[i][1] - V[i - 1][1]) * (mv - V[i - 1][0]) / (V[i][0] - V[i - 1][0]);
    return 100;
}

void battery_feed(int mv, bool still, int64_t ms)
{
    if (!still) rested = ms + REST_MS;
    if (mv <= 3000) return;                             // no battery sense (USB)
    if (!still || ms < rested) {                        // held. Nothing yet (restarted on the way): this one, not kept
        if (shown < 0) shown = curve(mv);
        return;
    }
    if (n && ms - taken < 3000) return;
    taken = ms;
    if (n < N) n++; else sum -= ring[at];
    sum += ring[at] = mv;
    at = (at + 1) % N;
    shown = curve(sum / n);
}

int battery_percent(void) { return shown; }
