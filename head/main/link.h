// body <-> head link: the Pico is an I2C target at 0x42 on this board's bus. Layout: see firmware/head_link.py.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { ST_BOOT, ST_IDLE, ST_GESTURE, ST_ROUTE, ST_DOCKED, ST_STOPPED, ST_LOWBATT, ST_UPDATE };
enum { CMD_NONE, CMD_TAP, CMD_GO, CMD_STOP, CMD_VOLUME };

typedef struct {
    bool online;            // answered lately and its heartbeat moves
    uint8_t state, mood, flags;
    uint16_t mv;            // battery, real mV
    bool answers;           // the Pico's link hardware answers (also when her program has ended)
    unsigned ok, bad, resent;
} body_t;

void link_start(void);
body_t link_body(void);
void link_send(uint8_t cmd, uint8_t arg);   // repeated until the Pico confirms it (or 2 s)

// updates: one request to the Pico's updater.py and its answer (first byte 0 = ok, 1 = error text). -1 = no answer
#define LINK_REQ 128
#define LINK_ANS 80
int link_rpc(const uint8_t *req, int len, uint8_t *ans);
bool link_enter_updater(void);
