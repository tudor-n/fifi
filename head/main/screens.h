// What happens when you touch her: the design's sheets (Where to? / Delivery / Status / Debug) and gestures (Rules).
// One tap = an emote, double tap = where to? (one button so far: the keyboard route), a touch while she moves = stop / carry on.
// Everything is only asked of the body: the Pico decides and keeps her safe.
#pragma once
#include <stdbool.h>
#include "lvgl.h"
int screens_percent(int mv);                // battery %, 2 cells at rest
void screens_create(lv_obj_t *screen);      // after face_create, display locked
bool screens_command(const char *cmd);      // from the PC: a face, "auto", "tour", "menu", "status", "themes", "bubble", "delivery", "debug",
                                            // "close", "theme NAME". Display locked. false = unknown
