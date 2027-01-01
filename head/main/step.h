// One step from her own screen: 10-50 cm or 45-180 degrees, sent to her body with the same stick messages a phone uses (crawl, all
// her stops on). The Pico knows nothing of it: here is what ends it. Any task may call these.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "link.h"

enum { STEP_FWD, STEP_BACK, STEP_LEFT, STEP_RIGHT };           // her own left and right
enum { STEP_NONE, STEP_ON, STEP_DONE, STEP_TOUCHED, STEP_BLOCKED, STEP_LOST };
typedef struct { uint8_t what, why; int done; } step_t;         // why: the Pico's W_* when BLOCKED. LOST: 0 = her body doesn't answer,
                                                                // 8 (W_TOUCH) = the touch chip doesn't. done: mm or degrees so far
// LOST by silence: 300 ms without a good read, or without a heartbeat once she's in DRIVE. Before that her heartbeat may pause longer
// (after a step she isn't listening for ~0.6 s), she stands anyway: there it's over after 1 s. 1.5 s in DRIVE in the same place = BLOCKED, 4.
// So is a straight step off the heading it began with, forward by more than 30 degrees, back by more than 15 (nothing looks for an edge
// there): one wheel is blocked, she'd turn on the spot
// LOST, 0 with nothing wrong with her: a step within ~1 s after BLOCKED 4-7 (she waits for the sticks to be let go). The next one goes
bool step_go(int dir, int amount, unsigned stops);      // mm or degrees. false = she can't now: offline, moving, a trip on, an update coming in, the battery low, touch chip silent, amount out of range,
                                        // or a step_stop() since step_stops() said `stops` (ask at the last tap): a phone's Stop also ends what only waits to start
void step_stop(void);                   // touched, the screen closed, or a phone's Stop. Counts also with nothing on
unsigned step_stops(void);              // how often that was called
int64_t step_stopped(void);             // and when last, ms: a finger from before that starts nothing
step_t step_info(void);                 // the last one's end stays until the next step_go()
void step_feed(const body_t *b);        // link task: every new heartbeat, and NULL every 50 ms without one. NULL is how a step notices that
                                        // she's gone silent: never pass the old body again instead
void step_hold(bool on);                // the arrows are open: her screen has the sticks, a phone's are let go and refused (net.c)
bool step_held(void);
void step_soon(bool on);                 // an arrow is tapped, she goes in a moment. step_stop() ends that too
bool step_busy(void);                   // that, or a step is on: no update and no restart now (net.c)
