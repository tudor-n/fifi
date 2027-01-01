// What sim.c lends the tests of the new screens (sim_drive.c, sim_send.c): its fingers, its clock and its fake body.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "../main/link.h"
#include "../main/map.h"
#include "../main/theme.h"

void run(int ms);                           // time passes, in steps of 5 ms
typedef struct { int at, n, x, y; } finger_at;  // at ms: n fingers, there
extern const int TS[8];
void play(int T, int phase, const finger_at *f, int n, int ms, void (*w)(int t));       // for so long, every redraw taking T. w: every 5 ms, what she does
extern bool updating;                       // what net_updating() says: an update is coming in
extern int starts;                          // orders that start her or make her carry on, whoever gave them
void sim_drive_late(void);
void sim_send_late(void);
void redraws(int ms);                       // the same, while she draws: only the touch task runs
void tap(int x, int y);                     // 60 ms down, 60 ms after
void swipe(int x, int y, int dx, int dy);
extern int fingers;                         // by hand: set these, then run()
extern lv_point_t pt;
extern int64_t us;                          // the clock
extern int light;                           // the backlight, %
void shot(const char *name);                // OUTDIR/name.ppm
void check(const char *what, bool ok);
lv_obj_t *find(lv_obj_t *o, const char *text);  // the label saying exactly that, in o or below
extern body_t body;                         // what link_body() says
extern uint8_t cmd[64][2];                  // link_send() so far: command, argument (set cmds = 0 to start again)
extern int cmds;
int sent(uint8_t c);
extern map_info_t mapi;                     // what map_info() says. map_stop() is faked here too,
extern bool blind;                          // and map_blind(): what it was last told

// every screen in every theme worth a look: 0 .. WEARS - 1, the built-in ones first, then hard own ones (sim.c). -1 = appy again
#define WEARS (THEME_N + 5)
#ifdef ALL_PICTURES                        // (run.sh: 350 MB of pictures, to look at or to hold against an older version's)
#define WEAR_FROM 0
#else
#define WEAR_FROM THEME_N                   // the built-in ones have their pictures elsewhere
#endif
const char *wear(int i);                    // she wears it, as if a phone had picked it -> its name
void pick_colours(void);                    // a phone's finger on its colour field: another theme with every call
#define READS 65                            // as far apart as words have to be: 70, less what the panel's rounding takes
int gap(int x, int y, int u, int v);        // how much lighter or darker one pixel of hers is than another
void seen(const char *screen, int i);       // in an own theme every word and sign on it can be read. ALL_PICTURES: wear-THEME-screen

// called once each by sim.c, last: her face is idle, nothing open, theme appy, volume and light 100, her body offline (set
// your own). Leave nothing open. Your fakes get calls before that too (menu and random touches open both screens): sane from the start.
void sim_drive(void);
void sim_send(void);
void sim_load(void);
void sim_hotspot(void);                     // and wifi_* are faked there
void sim_drive_themes(void);                // the same three in every theme, and while a phone picks colours
void sim_send_themes(void);
void sim_hotspot_themes(void);
void sim_load_themes(void);
