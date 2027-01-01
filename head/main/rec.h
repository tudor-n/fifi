// Records in the "storage" partition that survive a switch-off in the middle of writing them. One task only.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Each has two places; writing uses the older one and puts its header down last.
// map i: REC_DEF + i and REC_CELLS + i, line s: REC_LINE + s, own theme i: REC_THEME + i. New ones only at the end: the place in flash follows from the number
enum { REC_DEF = 0, REC_CELLS = 10, REC_LINE = 20, REC_THEME = 32, REC_N = 40 };

int  rec_max(int id);                                   // most bytes that fit
int  rec_read(int id, uint8_t *out, int max);           // -> length, 0 = empty, deleted or damaged, -1 = can't tell (the flash refuses, or max is too small)
bool rec_write(int id, const uint8_t *data, int len);   // slow. len 0 = delete. false = not confirmed: the old one or the new one, never half
