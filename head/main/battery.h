// The battery % she shows: a minute's average, held while she moves. Plain C: the PC runs it too (head/sim).
#pragma once
#include <stdbool.h>
#include <stdint.h>
void battery_feed(int mv, bool still, int64_t ms);     // link.c's task, after every good read. still = she isn't moving
void battery_light(int percent);                        // how bright the screen is now: it pulls the voltage down
int battery_percent(void);                             // -1 = nothing heard yet. Any task. While she charges it's the charger's voltage, not her level
bool battery_charging(void);                           // her charger is in: seen from the jump up, so not when it was in before she started. Any task
