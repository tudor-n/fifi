// The other half of web/mapdef_test.mjs: what the phone's mapdef.js writes, her mapdef.c reads and writes again.
// stdin, over and over: len:u16 "D"[len] n:u16 { x y h:i16 }[n]        little endian, "D" with or without its erase part
// stdout for each:      len:u16 "D"[len] fits[n]                       len 0 = she refused it, then no fits either
#include <stdio.h>
#include <string.h>
#include "mapdef.h"

static bool get(void *p, size_t n) { return fread(p, 1, n, stdin) == n; }
static int u16(void) { uint8_t b[2]; return get(b, 2) ? b[0] | b[1] << 8 : -1; }
static void put(const void *p, size_t n) { fwrite(p, 1, n, stdout); }
static void put16(int v) { uint8_t b[2] = {v & 255, v >> 8 & 255}; put(b, 2); }

int main(void)
{
    static uint8_t in[65536], out[65536];
    static mapdef_t d;
    static int16_t at[3 * 65536];
    for (int len; (len = u16()) >= 0;) {
        if (!get(in, len)) return 1;
        int n = u16();
        if (n < 0 || !get(at, 6 * (size_t)n)) return 1;       // this PC is little endian
        uint8_t id;
        const uint8_t *erase = NULL;
        int n_erase = 0;
        bool part = false, ok = mapdef_unpack(in, len, &d, &id, NULL, NULL);
        if (!ok) ok = part = mapdef_unpack(in, len, &d, &id, &erase, &n_erase);
        if (!ok) { put16(0); continue; }
        int m = mapdef_pack(&d, id, out);
        if (part) {
            out[m++] = n_erase & 255; out[m++] = n_erase >> 8;
            memcpy(out + m, erase, 4 * n_erase); m += 4 * n_erase;
        }
        put16(m);
        put(out, m);
        for (int i = 0; i < n; i++) {
            spot_t s = {at[3 * i], at[3 * i + 1], at[3 * i + 2]};
            uint8_t fits = mapdef_fits(&d, s);
            put(&fits, 1);
        }
    }
    return 0;
}
