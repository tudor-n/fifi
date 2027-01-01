// What sim.c lends the tests of the new screens (sim_drive.c, sim_send.c): its fingers, its clock and its fake body.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "../main/link.h"
#include "../main/map.h"

void run(int ms);                           // time passes, in steps of 5 ms
void tap(int x, int y);                     // 60 ms down, 60 ms after
void swipe(int x, int y, int dx, int dy);
extern int fingers;                         // by hand: set these, then run()
extern lv_point_t pt;
extern int64_t us;                          // the clock
extern int light;                           // the backlight, percent
void shot(const char *name);                // OUTDIR/name.ppm
void check(const char *what, bool ok);
lv_obj_t *find(lv_obj_t *o, const char *text);  // the label saying exactly that, in o or below
extern body_t body;                         // what link_body() says
extern uint8_t cmd[64][2];                  // link_send() so far: command, argument (set cmds = 0 to start again)
extern int cmds;
int sent(uint8_t c);
extern map_info_t mapi;                     // what map_info() says. map_stop() is faked here too,
extern bool blind;                          // and map_blind(): what it was last told

// called once each by sim.c, last: her face is idle, nothing open, theme appy, volume and light 100, her body offline (set
// your own). Leave nothing open. Your fakes get calls before that too (menu and random touches open both screens): sane from the start.
void sim_drive(void);
void sim_send(void);
void sim_hotspot(void);                     // and wifi_* are faked there
