// fifi's face, from the owner's design "fifi - face & companion app" (sheets Main, FaceLive, Rules): 480 x 480,
// two true ovals (or arcs) + lids, one accent layer. Sizes in face.c are the design's own numbers.
#pragma once
#include <stdbool.h>
#include "lvgl.h"

typedef enum {
    FACE_IDLE, FACE_HAPPY, FACE_DRIVING, FACE_TURN_L, FACE_TURN_R, FACE_EDGE, FACE_LIFT, FACE_ARRIVED, FACE_LOVE,
    FACE_STARTLED, FACE_LOW, FACE_BOOP_L, FACE_BOOP_R, FACE_ASLEEP,
    FACE_COUNT,
    FACE_MENU = FACE_COUNT, FACE_STATUS, FACE_DELIVERY, FACE_NONE,      // small eyes on top of the touch screens
    FACE_ALL
} face_t;

typedef struct { uint32_t bg, eye, muted, accent, caution, surface, primary, on_primary, ok; } theme_t;
extern theme_t TH;                          // colours in use
bool theme_set(const char *name);           // "appy" (the design's default), "appy-mono", "fifi", "fifi-black", "system"
const char *theme_name(void);
#define THEME_N 5
const char *theme_at(int i, theme_t *t);    // number i: its id and colours

void face_create(lv_obj_t *screen);         // display locked, as for everything here
void face_set(face_t f);                    // stays until changed
void face_play(face_t f, int ms);           // for a moment, then back to what was set
void face_place(face_t f);                  // FACE_MENU..FACE_NONE while a sheet is open; FACE_IDLE = full face again
face_t face_now(void);
const char *face_name(face_t f);
int face_find(const char *name);            // -1 = unknown
void face_look(float x, float y);           // -1..1: eyes follow a finger
void face_look_auto(void);
void face_battery(int percent);             // bar under the sleeping eyes; -1 = unknown, no bar
void face_redraw(void);
