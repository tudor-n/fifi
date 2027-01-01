// Her map as a picture for her own screen, and what else that screen needs to show maps and saved lines. Only works on
// what it's given and TH: no locks, no flash, so the drawing task can call it. Map frame as map.h: mm, x = up, y = left.
#pragma once
#include <stdint.h>
#include "face.h"
#include "mapdef.h"

typedef struct { float x0, y0, k; int w, h; } view_t;       // mm at the picture's top left corner, px per mm. Up = x, left = y
// the desks, her and the dock; without a desk everything known and her; at least 1 m, at most 6.4 m across. cells may be NULL
view_t view_fit(const mapdef_t *d, const uint8_t *cells, spot_t her, int w, int h);
// the shapes, what she learned (cells = map_pack() bytes, may be NULL) and the dock, into v.w x v.h RGB565 pixels.
// Not her and not the start points: the screen puts those on top
void view_draw(view_t v, const mapdef_t *d, const uint8_t *cells, uint16_t *px);
uint32_t view_seen(uint32_t c);              // a colour on that picture: in an own theme one that can be seen on the desk and beside it
bool view_alike(uint32_t a, uint32_t b);      // two of them that are hard to tell apart (never in a built-in theme): something else has to tell
void view_px(view_t v, int x, int y, int *px, int *py);     // mm -> the pixel it's in, also outside the picture
void view_mm(view_t v, int px, int py, int *x, int *y);     // the middle of a pixel -> mm
void name_plain(const char *utf8, char *out, int max);      // letters her fonts have: accents taken off, anything else "?"
// in place, the phone's rule: 3 mm, then coarser up to 25 mm until there are at most max. -> points, 0 = doesn't fit
// (then xy is as it was). n at most 1024
int line_thin(int16_t (*xy)[2], int n, int max);
