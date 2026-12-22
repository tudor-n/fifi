// What happens when you touch her: the design's sheets (Where to? / Delivery / Status / Debug) and gestures (Rules).
// No driving yet: choosing a place plays the trip on her face only, marked "demo". Nothing here moves a motor.
#pragma once
#include <stdbool.h>
#include "lvgl.h"
void screens_create(lv_obj_t *screen);      // after face_create, display locked
bool screens_command(const char *cmd);      // from the PC: a face, "auto", "tour", "menu", "status", "themes", "delivery", "debug",
                                            // "close", "trip", "theme NAME". Display locked. false = unknown
