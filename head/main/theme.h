// The colour themes: the five built in, and the rule that makes a whole one out of six colours (an own theme).
// The phone has the same rule: web/theme.js.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// colours 0xRRGGBB. Words: on_bg on the background, on_surface on menus, muted and muted_s their grey ones.
// own = 1 for an own theme, 0 for a built-in one (kept last: it's not a colour)
typedef struct { uint32_t bg, eye, muted, accent, caution, surface, primary, on_primary, ok, on_surface, on_bg, muted_s, own; } theme_t;
extern theme_t TH;                          // colours in use. Only themes.c changes it
#define THEME_N 5
const char *theme_at(int i, theme_t *t);    // number i: its id ("appy" = the design's default, "appy-mono", "fifi", "fifi-black", "system") and colours, as her panel shows them

// the six picked ones, R G B each: background, eyes, menus, buttons, accent, warnings
typedef struct { uint8_t c[6][3]; } six_t;
theme_t theme_make(const six_t *s);         // exact colours: theme_panel() before they go into TH
void theme_panel(theme_t *t);               // rounds them to what her panel shows. A word's 70 may then be 65: accepted
// a coloured word (ok, caution, accent) on the colour `on`, with the theme in use: c, or in an own theme
// black or white when c couldn't be read there
uint32_t theme_word(uint32_t c, uint32_t on);
int theme_light(uint32_t c);                // how light, 0..255
bool theme_dim_eyes(const six_t *s);        // eyes hard to see on the background
six_t theme_six(int builtin);               // where a new theme starts from
