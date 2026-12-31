// head/main/map.c on the PC: tools/test_map.py plays the link and the clock
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../main/map.h"
int64_t now_us;
int64_t esp_timer_get_time(void) { return now_us; }
static body_t body;
int out_n, out_mode, out_cmd = -1; int16_t out_xy[ROUTE_MAX][2];
body_t link_body(void) { return body; }
void link_send(uint8_t c, uint8_t a) { out_cmd = c; }
static int held;      // the pretend mutex: what would hang on her ends the test
void locked(void) { if (held++) { fputs("map.c: LOCK() inside LOCK()\n", stderr); abort(); } }
int stop_in_path;     // as if she was touched / the phone said Stop while link_path() waited for the link
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode) { if (held) { fputs("map.c: link_path() waits, not under LOCK()\n", stderr); abort(); } if (out_cmd >= 0) return false; if (stop_in_path) { map_stop(); link_send(CMD_STOP, 0); } memcpy(out_xy, xy, 4 * n); out_n = n; out_mode = mode; out_cmd = CMD_PATH; return true; }
void t_feed(int st, int why, int flags, int x, int y, int h, int fr, int l, int r)
{
    body = (body_t){.online = true, .state = st, .why = why, .flags = flags, .x = x, .y = y, .h = h, .front = fr, .left = l, .right = r};
    map_feed(&body);
}
// the test's "D" bytes. What it was read into is wiped afterwards: map.c must not hold on to it
static mapdef_t def;
static void read_def(const uint8_t *d, int n) { uint8_t id; if (!mapdef_unpack(d, n, &def, &id, NULL, NULL)) abort(); }
int t_load(const uint8_t *d, int n, const uint8_t *cells, int len) { read_def(d, n); int ok = map_load(&def, cells, len); memset(&def, 0x55, sizeof def); return ok; }
void t_shapes(const uint8_t *d, int n) { read_def(d, n); map_shapes(&def); memset(&def, 0x55, sizeof def); }
int t_put(int x, int y, int h) { return map_put((spot_t){x, y, h}); }
int t_same_ok(void) { return map_info().same_ok; }
// at the n-th UNLOCK() from now another task gets in between: Stop, another map, put on it, off to a new B. Or (only_shapes) the shapes change
int at_unlock, only_shapes, other_b[2], other_n, other_ok; uint8_t other[256];
void unlocked(void)
{
    if (--held) { fputs("map.c: UNLOCK() without LOCK()\n", stderr); abort(); }
    if (!at_unlock || --at_unlock) return;
    if (only_shapes) { t_shapes(other, other_n); return; }
    map_stop();
    other_ok = t_load(other, other_n, NULL, 0) && t_put(0, 0, 0) && map_go(other_b[0], other_b[1], 1);
    out_cmd = -1;               // the Stop, and what was there before it, are through
}
void t_info(int *o) { map_info_t i = map_info(); int v[9] = {i.x, i.y, i.h, i.lost, i.nav, i.tries, i.bx, i.by, i.ver}; memcpy(o, v, sizeof v); }
