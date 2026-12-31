// head/main/map.c on the PC: tools/test_map.py plays the link and the clock
#include <stdlib.h>
#include <string.h>
#include "../../main/map.h"
int64_t now_us;
int64_t esp_timer_get_time(void) { return now_us; }
static body_t body;
int out_n, out_mode, out_cmd = -1; int16_t out_xy[ROUTE_MAX][2];
body_t link_body(void) { return body; }
void link_send(uint8_t c, uint8_t a) { out_cmd = c; }
int stop_in_path;     // as if she was touched / the phone said Stop while link_path() waited for the link
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode) { if (out_cmd >= 0) return false; if (stop_in_path) { map_stop(); link_send(CMD_STOP, 0); } memcpy(out_xy, xy, 4 * n); out_n = n; out_mode = mode; out_cmd = CMD_PATH; return true; }
void t_feed(int st, int why, int flags, int x, int y, int h, int fr, int l, int r)
{
    body = (body_t){.online = true, .state = st, .why = why, .flags = flags, .x = x, .y = y, .h = h, .front = fr, .left = l, .right = r};
    map_feed(&body);
}
void t_info(int *o) { map_info_t i = map_info(); int v[9] = {i.x, i.y, i.h, i.lost, i.nav, i.tries, i.bx, i.by, i.ver}; memcpy(o, v, sizeof v); }
