// The colour themes: the five built in, and the rule that makes a whole one out of six colours (an own theme).
// The phone has the same rule: web/theme.js.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// colours 0xRRGGBB. on_surface = words on menus
typedef struct { uint32_t bg, eye, muted, accent, caution, surface, primary, on_primary, ok, on_surface; } theme_t;
extern theme_t TH;                          // colours in use
bool theme_set(const char *name);           // "appy" (the design's default), "appy-mono", "fifi", "fifi-black", "system"
const char *theme_name(void);
#define THEME_N 5
const char *theme_at(int i, theme_t *t);    // number i: its id and colours, as her panel shows them

// the six picked ones, R G B each: background, eyes, menus, buttons, accent, warnings
typedef struct { uint8_t c[6][3]; } six_t;
theme_t theme_make(const six_t *s);         // exact colours, not rounded to the panel's
bool theme_dim_eyes(const six_t *s);        // eyes hard to see on the background
six_t theme_six(int builtin);               // where a new theme starts from
