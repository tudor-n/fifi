// Her colour themes: the five built in (theme.h) and up to 8 own ones, which one is in use, and one that's only tried out.
// All of it stays in memory; flash is written by themes_tick() only. Any task may call the rest, nothing here waits for flash.
#pragma once
#include <stdbool.h>
#include "maps.h"                   // maps_r: the same answers
#include "theme.h"

#define THEMES_OWN 8
#define THEMES_LIST_MAX 1000        // bytes: themes_list()

void themes_start(void);                    // before the screens: reads them all. An id in flash that isn't one = appy
const char *theme_name(void);               // the one in use, whatever is being tried: "appy" .. "system", "own0" .. "own7"
// M_BAD = no such theme, or a name that won't do: as for maps, a built-in's, or taken. Never M_MOVING: flash waits by itself
maps_r themes_use(const char *id);          // also ends a try
maps_r themes_try(const six_t *s);          // her face shows it, for 5 s from the last call. Never in flash
void   themes_end(void);                    // back to the one in use
maps_r themes_save(int i, const six_t *s, const char *name, int *out);      // own i, 255 = a new one. Exactly what's being tried: it's in use then
maps_r themes_delete(int i);                // in use: appy then
int    themes_count(void);                  // built-in + own
const char *themes_at(int k, theme_t *t, char name[49]);    // k = 0 .. count - 1, the built-in ones first -> its id, NULL = none (any more)
int    themes_list(char *out, int max);     // the JSON of "t" -> its length
typedef struct { const char *id; unsigned tv; char c[37]; } themes_state_t;     // tv goes up with every change of the list. c = the six
themes_state_t themes_state(void);          // colours in hex while an own one is in use or one is tried, else ""
void   themes_tick(void);                   // map_task: one write a call, never while she moves
void   themes_draw_tick(void);              // screens.c's timer, display locked: TH changes here and only here, and what's drawn with it
