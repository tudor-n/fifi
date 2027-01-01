// head/main/step.c on the PC: tools/test_step.py plays the link, the touch chip and the clock
#include <stdio.h>
#include <stdlib.h>
#include "../../main/step.h"
#include "../../main/map.h"
#include "../../main/touch.h"
int64_t now_us;
int64_t esp_timer_get_time(void) { return now_us; }
static body_t body;
int touch_ok = 1, nav, updating;
int drv_t, drv_s, drv_mode, drv_fresh, drv_n, ends; int64_t drv_at = -10000000;     // as link.c: only the last one waits to be passed on
static int held, in_feed;
static void free_(const char *who) { if (held) { fprintf(stderr, "step.c: %s inside the lock\n", who); abort(); } }
body_t link_body(void) { return body; }
int link_steer(void) { return now_us - drv_at < 300000 ? drv_s : 0; }
map_info_t map_info(void) { free_("map_info() waits for a mutex,"); return (map_info_t){.nav = nav}; }
bool touch_alive(void) { free_("touch_alive()"); return touch_ok; }
bool net_updating(void) { return updating; }
void link_drive(int8_t t, int8_t s, uint8_t mode)
{
    if (!held) { fputs("step.c: link_drive() outside the lock: a stop could come before it and lose\n", stderr); abort(); }
    drv_t = t; drv_s = s; drv_mode = mode; drv_at = now_us; drv_fresh = 1; drv_n++; ends += mode == 255;
}
// the n-th time step_feed() is about to lock / has unlocked, a finger gets in between
int stop_at, seen;
static void between(void) { if (in_feed && stop_at && ++seen == stop_at) { in_feed = 0; step_stop(); in_feed = 1; } }
void locked(void) { between(); if (held++) { fputs("step.c: a lock inside a lock\n", stderr); abort(); } }
void unlocked(void) { if (--held) { fputs("step.c: unlocked without a lock\n", stderr); abort(); } between(); }
void t_body(int online, int answers, int st, int why, int starting, int x, int y, int h, int speed)
{
    body = (body_t){.online = online, .answers = answers, .state = st, .why = why, .starting = starting, .x = x, .y = y, .h = h, .speed = speed};
}
void t_feed(int news) { body_t b = body; in_feed = 1; step_feed(news ? &b : NULL); in_feed = 0; }
void t_info(int *o) { step_t i = step_info(); o[0] = i.what; o[1] = i.why; o[2] = i.done; }
