// fifi's face: two ovals (proportions + colours from docs/brand/fifi-mark.svg), drawn with LVGL.
#pragma once
#include <stdbool.h>
#include "lvgl.h"

typedef enum {
    MOOD_IDLE,        // blinks, looks around
    MOOD_HAPPY,       // squint from below
    MOOD_CURIOUS,     // one eye bigger
    MOOD_DETERMINED,  // flat angry-ish lids: driving
    MOOD_WIDE,        // surprised / blocked: big + shake
    MOOD_SLEEPY,      // droopy lids, slow blink: low battery
    MOOD_COUNT
} mood_t;

void face_create(lv_obj_t *screen);         // call with the display locked
void face_set_mood(mood_t m);
mood_t face_mood(void);
const char *face_mood_name(mood_t m);
void face_look(float x, float y);           // -1..1 each, x + = right on the screen, y + = down
void face_look_auto(void);                  // back to looking around by herself
