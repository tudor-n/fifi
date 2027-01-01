// What the touch task saw, kept until LVGL has read it. A full redraw takes longer than a tap, and LVGL reads between two of them: with only
// the latest state a tap in there is lost, and a tap is how she's stopped. So every landing and every lift waits its turn, one a read.
// Plain functions, no lock: touch.c has that, the sim runs the same ones.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { bool down; int n, x, y; } finger_t;        // n: how many fingers. In a landing or a lift: the most of that touch
typedef struct {
    finger_t now, told, q[8];                               // as the chip has it, as LVGL last read it, what waits in between
    int waits, most;
    int64_t at, three, three_at;                            // ms: the chip's last news, three fingers since (0 = no), last seen
} latch_t;

static inline void latch_seen(latch_t *l, int n, int x, int y, int64_t ms)          // the chip's news
{
    finger_t *last = l->waits ? &l->q[l->waits - 1] : &l->told;
    l->at = ms;
    if (n && (!l->now.down || n > l->most)) l->most = n;
    l->now.down = n; l->now.n = n;
    if (n) { l->now.x = x; l->now.y = y; }                  // a lift is where the finger was last
    if (l->now.down == last->down) { if (n > last->n) last->n = n; }
    else if (l->waits < 8) { l->q[l->waits] = l->now; l->q[l->waits++].n = l->most; }        // (a fifth tap in one gap is one too many)
    // three fingers: timed here, or a slow redraw would miss a lift in between. One of them gone for a moment is the chip's doing
    if (n >= 3) { if (!l->three) l->three = ms; l->three_at = ms; }
    else if (!n || ms - l->three_at > 100) l->three = 0;
}
static inline void latch_quiet(latch_t *l, int64_t ms) { if (l->now.down && ms - l->at > 250) latch_seen(l, 0, 0, 0, ms); }      // nothing new for long: the finger is gone
static inline finger_t latch_read(latch_t *l)               // for LVGL: what's next, or how it is now
{
    if (!l->waits) return l->told = l->now;
    l->told = l->q[0];
    l->waits--;
    for (int i = 0; i < l->waits; i++) l->q[i] = l->q[i + 1];
    return l->told;
}
static inline int latch_fingers(const latch_t *l)           // one that LVGL hasn't heard of yet counts, one it has just heard of too
{
    int n = l->now.n > l->told.n ? l->now.n : l->told.n;
    for (int i = 0; i < l->waits; i++) if (l->q[i].n > n) n = l->q[i].n;
    return n;
}
static inline int latch_three(const latch_t *l) { return l->three ? l->three_at - l->three + 1 : 0; }     // ms that three are down
