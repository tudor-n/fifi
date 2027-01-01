// Her map (what's desk, what's in the way, where the desk ends) and the way from A to B on it. Built while she drives.
// Map frame: mm, x = up on the phone's drawing, y = left, headings 0.1 deg, + = left. Drawn shapes, what she learned and what she
// finds on a trip are kept apart: with auto learn off a trip's finds are gone when it ends.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "link.h"
#include "mapdef.h"

enum { NAV_NONE, NAV_GOING, NAV_THERE, NAV_NEAR, NAV_NOWAY, NAV_GAVE_UP, NAV_STOPPED, NAV_SHORT };      // NEAR = B is taken, she's next to it. SHORT = the desk ends sooner than drawn
typedef struct {
    int x, y, h;            // where she is on the map
    bool lost;              // moved by hand, restarted, another map: map_put() or map_same() first
    uint8_t nav, tries;     // NAV_*, how often she had to look for another way
    int bx, by;
    unsigned ver;           // goes up when the map or the way changes
    bool same_ok;           // map_same() is possible
    bool has_dock, to_dock; // this map has a dock; the trip (now or the last one) goes into it
} map_info_t;

bool map_init(void);
void map_feed(const body_t *b);                 // every new heartbeat of the body (link task)
void map_tick(void);                            // ~10 x a second, own task: plans, may take 0.5 s
bool map_go(int x, int y, uint8_t mode);        // B, mode 1 crawl, 2 normal (only over ground she already knows)
bool map_dock(uint8_t mode);                    // into this map's dock: to a spot in front of it, the rest is firmware/dock.py
void map_stop(void);
bool map_load(const mapdef_t *d, const uint8_t *cells, int len);    // another map. cells: from map_pack_cells(), len 0 (or damaged) = nothing
                                                // learned yet, -1 = can't be read. false = a trip is on (or no memory), nothing changed. Else
                                                // she's lost on it. Only at the switch-on, with nothing drawn or learned and no start point
                                                // but A at 0, 0, 0, the first heartbeat puts her there
void map_shapes(const mapdef_t *d);             // the shapes or auto learn of the map she's on changed: her place stays
bool map_put(spot_t s);                         // she stands here. false = a trip is on, or her body was never heard
bool map_same(void);                            // she wasn't moved. false = the old place isn't known (or as above)
void map_erase(const uint8_t *xy, int n);       // learned cells within 30 mm of these points go (int16 pairs, little endian)
void map_blind(bool on);                        // keyboard route: she climbs on things, nothing of that goes on the map
map_info_t map_info(void);
// "M", version, x0, y0 (cell), w, h (int16), then 2 bits per cell (0 unknown 1 desk 2 thing 3 edge). Version 2: then 1 bit per cell
// "only for this trip". Then n + n x (x, y) of the way. Only what her sensors saw, no shapes
#define MAP_CELLS_MAX (16 + MAP_N * MAP_N / 4)
#define MAP_PACK_MAX (MAP_CELLS_MAX + MAP_N * MAP_N / 8 + 4 * ROUTE_MAX)
int map_pack(uint8_t *out);                     // for the phone: version 2, MAP_PACK_MAX
int map_pack_cells(uint8_t *out);               // what she learned, for flash: version 1, no way, MAP_CELLS_MAX
bool map_worth_saving(void);                    // what she learned changed since map_saved()
void map_saved(void);
