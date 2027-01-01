// Her maps and saved lines: up to 10 maps (mapdef.h) and what she learned on each, 12 lines. All of it stays in PSRAM;
// flash (rec.h) is written by maps_tick() only. Any task may call the rest, nothing here waits for flash.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "mapdef.h"

#define SAVED 12                    // lines
#define MAPS_IN_MAX 5300            // bytes: "D" with its erase part
#define MAPS_LIST_MAX 1600          // bytes: maps_list()
#define SAVED_MAX (3 + 1 + 48 + 1 + 4 * 255)                // bytes: "R", one line
#define MAPS_LINES_MAX (3 + SAVED * (SAVED_MAX - 2))        // bytes: "L", all of them

typedef enum { M_OK, M_MOVING, M_BUSY, M_FULL, M_OLD, M_BAD } maps_r;     // net.c turns it into "r"
void   maps_start(void);                            // after map_init(), before the link starts: reads all maps, carries the old one over
maps_r maps_save(const uint8_t *in, int len, int *i);       // "D" with its erase part
// one at a time, M_OK = accepted: maps_tick() does it, or drops it when a trip has begun by then
maps_r maps_use(int i);
maps_r maps_delete(int i);
maps_r maps_copy(int i);
maps_r maps_new_here(void);                         // learned by driving, from where she stands
maps_r maps_put(int letter);                        // she stands on this start point
maps_r maps_put_dock(void);                         // she stands in this map's dock
maps_r maps_dock_here(void);                        // the dock is where she stands now: a change of the map like any other
int    maps_list(char *out, int max);               // the JSON of "n"
int    maps_get(int i, uint8_t *out);               // "D", 0 = no such map
maps_r maps_line_save(const uint8_t *in, int len, int *slot);
maps_r maps_line_delete(int slot);
int    maps_lines(uint8_t *out);                    // "L"
// for her own screen. A place without a map: there = false, everything else 0. starts: bit k = start point k, as in mapdef_t
typedef struct { char name[49]; uint8_t starts; bool learn, there, dock; } maps_row_t;
maps_row_t maps_row(int i);                         // 0 .. MAPS-1
int    maps_line(int slot, char name[49], int16_t (*xy)[2]);   // xy: room for 255. -> points, 0 = none
bool   maps_def(int i, mapdef_t *d);                // a copy, false = no such map
typedef struct { int cur; unsigned rev, lv; bool learn, unsaved; } maps_state_t;    // lv goes up with every change of the list or a line
maps_state_t maps_state(void);
void   maps_tick(void);                             // map_task: one slow job or one record a call, never while she moves
