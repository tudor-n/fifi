// Her map (what's desk, what's in the way, where the desk ends) and the way from A to B on it. Built while she drives.
// Map frame: A = 0, 0; x = the way she looked at A, y = to her left. mm, 0.1 deg.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "link.h"

enum { NAV_NONE, NAV_GOING, NAV_THERE, NAV_NEAR, NAV_NOWAY, NAV_GAVE_UP, NAV_STOPPED };     // NEAR = B is taken, she's next to it
enum { PLACE_NEW, PLACE_AT_A, PLACE_SAME };     // new map from here / she's on A again / she wasn't moved
typedef struct {
    int x, y, h;            // where she is on the map
    bool lost;              // moved by hand or restarted: map_place() first
    uint8_t nav, tries;     // NAV_*, how often she had to look for another way
    int bx, by;
    unsigned ver;           // goes up when the map or the way changes
} map_info_t;

bool map_init(void);
void map_feed(const body_t *b);                 // every new heartbeat of the body (link task)
void map_tick(void);                            // ~10 x a second, own task: plans, may take 0.5 s
bool map_go(int x, int y, uint8_t mode);        // B, mode 1 crawl, 2 normal (only over ground she already knows)
void map_stop(void);
void map_place(int how);
void map_blind(bool on);                        // keyboard route: she climbs on things, nothing of that goes on the map
map_info_t map_info(void);
// For the phone: "M", 1, x0, y0 (cell), w, h (int16), then 2 bits per cell (0 unknown 1 desk 2 thing 3 edge), then n + n x (x, y) of the way
#define MAP_CELL 20         // mm
#define MAP_N 320           // cells each way = 6.4 m, A in the middle
#define MAP_PACK_MAX (16 + MAP_N * MAP_N / 4 + 4 * ROUTE_MAX)
int map_pack(uint8_t *out);
bool map_unpack(const uint8_t *in, int len);    // from flash; she's "lost" then
bool map_worth_saving(void);                    // changed since the last map_pack for flash
void map_saved(void);
