// One map's shapes, as the owner drew them: desks, obstacles, lines, start points. The same bytes ("D") go over the air
// and into flash; the phone has this format too. mm, x = up on the drawing, y = left, headings 0.1 deg, + = left.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MAP_CELL 20         // mm
#define MAP_N 320           // cells each way = 6.4 m, 0, 0 in the middle
#define MAPS 10
#define STARTS 6
#define RECTS 40
#define LINES 24
#define LINE_PTS 600
#define MAPDEF_MAX 3200     // bytes, without the erase part
#define ERASE_MAX 500
#define SHELL_FRONT 80      // mm from her middle (the axle)
#define SHELL_BACK 59
#define SHELL_SIDE 59

enum { SHAPE_DESK = 1, SHAPE_THING, SHAPE_EDGE };
typedef struct { int16_t x, y, h; } spot_t;
typedef struct { uint8_t kind; int16_t x0, y0, x1, y1; } rect_t;
typedef struct { uint8_t kind, n; uint16_t first; } line_t;        // points first .. first + n - 1 of pt
typedef struct {
    char name[49];
    uint8_t learn, n_rect, n_line, starts;      // starts: bit k = start point k is there
    uint16_t rev;
    bool has_dock;
    spot_t start[STARTS], dock;
    rect_t rect[RECTS];
    line_t line[LINES];
    int16_t pt[LINE_PTS][2];
} mapdef_t;

int  mapdef_pack(const mapdef_t *d, uint8_t id, uint8_t *out);         // -> bytes, at most MAPDEF_MAX
// erase may be NULL: then the bytes must end after the dock. Else they go on with the erase part, and *erase points
// into `in`, at *n_erase pairs of int16 (little endian, any alignment). false = d is untouched
bool mapdef_unpack(const uint8_t *in, int len, mapdef_t *d, uint8_t *id, const uint8_t **erase, int *n_erase);
bool mapdef_name_ok(const uint8_t *s, int n);       // the rule for every name she keeps: 1-16 characters of UTF-8, none below 0x20, no " or backslash
bool mapdef_fits(const mapdef_t *d, spot_t s);      // points all over her shell, 10 mm apart: each on a drawn desk (if there is one), none in an obstacle rectangle
#define D_GROUND 16         // same bits as map.c's cells
#define D_SURE 10
#define D_CLIFF 128
void mapdef_draw(const mapdef_t *d, uint8_t *cells);        // MAP_N x MAP_N: D_GROUND, D_SURE, D_CLIFF or 0
