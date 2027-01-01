// body <-> head link: the Pico is an I2C target at 0x42 on this board's bus. Layout: see firmware/head_link.py + remote.py.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { ST_BOOT, ST_IDLE, ST_GESTURE, ST_ROUTE, ST_DOCKED, ST_STOPPED, ST_LOWBATT, ST_UPDATE, ST_DRIVE };
enum { CMD_NONE, CMD_TAP, CMD_GO, CMD_STOP, CMD_VOLUME, CMD_TOUCH, CMD_PATH, CMD_PAUSE };

typedef struct {
    bool online;            // answered lately and its heartbeat moves
    uint8_t state, mood, flags;     // mood = the face she wants (face_t), 255 = pick one
    uint8_t why;            // why she stopped, remote.py W_* (13 / 14 = a thing at the left / right corner)
    int16_t x, y, h;        // mm, mm (left = +), 0.1 deg (left = +) since switch-on
    int speed;              // mm/s
    uint8_t front, left, right;     // cm (255 = nothing); mm the corners read above the desk
    uint16_t mv;            // battery, real mV
    bool starting;          // a GO / TAP / PATH is on its way: she isn't moving yet, but she's about to
    bool waiting;           // she has asked "fi?" and waits: a touch now means carry on
    int64_t asked;          // ms: seen waiting since
    bool answers;           // the Pico's link hardware answers (also when her program has ended)
    unsigned ok, bad, resent;
} body_t;

void link_start(void);
body_t link_body(void);
void link_send(uint8_t cmd, uint8_t arg);   // repeated until the Pico confirms it (or 2 s)
static inline bool link_moving(body_t b) { return b.online && (b.starting || b.state == ST_GESTURE || b.state == ST_ROUTE || b.state == ST_DRIVE); }
// driving: sticks -100..100 (+ = forward / right), mode 1 crawl, 2 normal (+4 = safety off: her sensors don't stop her; +8 * n = n * 20 mm/s instead), 255 stop. Passed on once: when the phone goes quiet, she stops
void link_drive(int8_t throttle, int8_t steer, uint8_t mode);
int link_steer(void);                       // the steering just passed on, 0 when it's old
// what a PAUSE means, decided by when the finger landed (ms, 0 = no matter what: stop): 1 = carry on (she had been seen waiting then, and nothing is about to start
// her), 0 = stop
static inline uint8_t link_pause_arg(body_t b, int64_t landed) { return b.waiting && !b.starting && landed > b.asked; }
void link_pause(int64_t landed);
void link_touch(void);                      // CMD_TOUCH again, for a finger that stays: only into an empty queue
void link_volume(uint8_t percent, bool say);    // 0-100, say = she says "fifi" at it. Never behind the commands
#define ROUTE_MAX 52
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode);        // a drawn route: mm forward, mm left

// updates: one request to the Pico's updater.py and its answer (first byte 0 = ok, 1 = error text). -1 = no answer
#define LINK_REQ 128
#define LINK_ANS 80
int link_rpc(const uint8_t *req, int len, uint8_t *ans);
bool link_enter_updater(void);
