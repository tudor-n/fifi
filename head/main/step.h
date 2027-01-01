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
bool step_go(int dir, int amount);      // mm or degrees. false = she can't now: offline, moving, a trip on, the battery low, touch chip silent, amount out of range
void step_stop(void);                   // touched, or the screen closed. Nothing on: does nothing
step_t step_info(void);                 // the last one's end stays until the next step_go()
void step_feed(const body_t *b);        // link task: every new heartbeat, and NULL every 50 ms without one. NULL is how a step notices that
                                        // she's gone silent: never pass the old body again instead
void step_hold(bool on);                // the arrows are open: her screen has the sticks
bool step_held(void);
