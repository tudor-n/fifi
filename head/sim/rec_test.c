// Storage that survives a switch-off on the PC: the real rec.c against a fake flash. rec.sh builds and runs it.
#include <stdio.h>
#include <stdlib.h>
#define FAKE_FLASH_IMPL
#include "fake_flash.h"
#include "rec.h"

#define BIG 32768
int  before_read(int id, uint8_t *out, int max);         // rec_before.c: the firmware without own themes
bool before_write(int id, const uint8_t *data, int len);
static uint8_t in[BIG + 16], out[BIG + 16];
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

static const uint8_t *fill(int tag, int len)
{
    for (int i = 0; i < len; i++) in[i] = tag * 31 + i * 7 + (i >> 8);
    return in;
}
static bool put(int id, int tag, int len) { return rec_write(id, fill(tag, len), len); }
static bool is(int id, int tag, int len)        // len 0 = nothing there
{
    memset(out, 0, sizeof out);
    int n = rec_read(id, out, sizeof out);
    return n == len && !memcmp(out, fill(tag, len), len);
}
// where the places of a record are: the layout in flash, which the older and newer firmware rely on
static uint32_t size(int id) { return id < REC_CELLS ? 0x2000 : id < REC_LINE ? 0x8000 : 0x1000; }
static uint32_t at(int id, int k)
{
    uint32_t o = 0x10000;
    for (int i = 0; i < id; i++) o += 2 * size(i);
    return o + k * size(id);
}

// One write of record id, with the power going at every step of it (or every stride-th one, and all of the first and
// last 40), in each way a step can be left. Before: an older version, then the old one. A length of 0 = nothing there.
static void cuts(const char *what, int id, int older_len, int old_len, int new_len, int stride)
{
    static uint8_t before[2 * BIG], after[2 * BIG];
    uint32_t a = at(id, 0), n2 = 2 * size(id);
    fake_reset();
    bool ok = true;
    if (older_len) ok = put(id, 1, older_len) && ok;
    if (old_len || older_len) ok = put(id, 2, old_len) && ok;       // 0 over something = a delete
    memcpy(before, fake_flash + a, n2);
    int wrong = 0, points = 0;
    long steps = (16 + new_len + 4095) / 4096 + new_len + 16;
    for (int torn = 0; torn < 4; torn++)
        for (long n = 0; n <= steps; n++) {
            if (n > 40 && n < steps - 40 && n % stride) continue;
            memcpy(fake_flash + a, before, n2);
            fake_power(n, torn);
            bool said = put(id, 3, new_len), died = fake_dead;
            fake_power(-1, 0);
            points++;
            bool isnew = is(id, 3, new_len), isold = is(id, 2, old_len);
            if (!(said ? isnew : isold) || died != (n < steps)) {
                if (!wrong++) printf("     first: torn %d, step %ld, said %d\n", torn, n, said);
                continue;
            }
            int now = said ? 3 : 2, len = said ? new_len : old_len;
            memcpy(after, fake_flash + a, n2);
            const long again[] = {0, 1, 2, 5, 17, 1000};        // and the power goes once more, in the next write
            for (int i = 0; i < 6; i++) {
                memcpy(fake_flash + a, after, n2);
                fake_power(again[i], torn);
                bool s = put(id, 4, 2500);
                fake_power(-1, 0);
                if (!(s ? is(id, 4, 2500) : is(id, now, len))) wrong++;
            }
            memcpy(fake_flash + a, after, n2);
            if (!(put(id, 5, 100) && is(id, 5, 100))) wrong++;  // the next write works
        }
    ok = ok && !wrong && !fake_old_touched;
    printf("%s power cut: %s (%d cuts, %d wrong)\n", ok ? "ok  " : "FAIL", what, points, wrong);
    bad += !ok;
}

// a record as it lies in flash, with a sequence number of the test's choosing
static void forge(int id, int k, uint32_t seq, int tag, int len)
{
    uint8_t *p = fake_flash + at(id, k);
    uint32_t h[2] = {seq, len}, crc = esp_rom_crc32_le(esp_rom_crc32_le(0, (uint8_t *)h, 8), fill(tag, len), len);
    memset(p, 0xFF, size(id));
    memcpy(p, "FREC", 4);
    memcpy(p + 4, h, 8);
    memcpy(p + 12, &crc, 4);
    memcpy(p + 16, in, len);
}
static uint32_t seq_at(int id, int k) { uint32_t s; memcpy(&s, fake_flash + at(id, k) + 4, 4); return s; }

static void basics(void)
{
    fake_reset();
    check("never written: 0", is(REC_DEF, 0, 0) && is(REC_CELLS + 9, 0, 0) && is(REC_LINE + 11, 0, 0));
    check("write, read back", put(REC_DEF, 1, 500) && is(REC_DEF, 1, 500));
    check("write again: the newest", put(REC_DEF, 2, 300) && is(REC_DEF, 2, 300) && put(REC_DEF, 3, 700) && is(REC_DEF, 3, 700));
    check("most bytes that fit", rec_max(REC_DEF) == 8176 && rec_max(REC_CELLS) == 32752 && rec_max(REC_LINE) == 4080 && rec_max(REC_THEME) == 4080);
    check("longer than that: false, old one kept", !put(REC_DEF, 4, rec_max(REC_DEF) + 1) && is(REC_DEF, 3, 700));
    check("negative length: false", !rec_write(REC_DEF, in, -1) && is(REC_DEF, 3, 700));
    check("too little room to read into: -1, nothing copied", (out[0] = 9, rec_read(REC_DEF, out, 699) == -1 && out[0] == 9));
    check("no such record", !rec_max(-1) && !rec_max(REC_N) && !rec_write(REC_N, in, 1) && !rec_write(-1, in, 0) &&
          !rec_read(REC_N, out, BIG) && !rec_read(-1, out, BIG));
    check("delete: 0, however little room", rec_write(REC_DEF, NULL, 0) && is(REC_DEF, 0, 0) && rec_read(REC_DEF, out, 0) == 0);
    check("write after a delete", put(REC_DEF, 5, 40) && is(REC_DEF, 5, 40));
}
static void flips(void)
{
    const int id = REC_DEF + 3;
    const int where[] = {0, 4, 8, 9, 12, 16, 16 + 599};          // magic, sequence, length, crc, data
    bool newer = true, both = true, next = true, cut = true;
    fake_reset();
    put(id - 1, 7, 100);
    put(id + 1, 8, 100);
    for (int i = 0; i < 7; i++) {
        memset(fake_flash + at(id, 0), 0xFF, 2 * size(id));
        put(id, 1, 800);                                         // the first place
        put(id, 2, 600);                                         // the second
        fake_flash[at(id, 1) + where[i]] ^= 4;
        newer = newer && is(id, 1, 800);
        fake_power(100, 0);                                      // writing over the damaged one, cut
        cut = cut && !put(id, 3, 500);
        fake_power(-1, 0);
        cut = cut && is(id, 1, 800);
        next = next && put(id, 3, 500) && is(id, 3, 500);
        fake_flash[at(id, 0) + where[i]] ^= 4;                   // the first place, now the older one
        fake_flash[at(id, 1) + where[i] % 500] ^= 4;
        both = both && is(id, 0, 0) && is(id - 1, 7, 100) && is(id + 1, 8, 100) && put(id, 4, 90) && is(id, 4, 90);
    }
    check("one flipped bit in the newer place: the older version", newer);
    check("the next write goes over the damaged one, not the good one", cut && next);
    check("one in both: 0, the neighbours still read, writing works", both);
}
static void wrap(void)
{
    const int id = REC_LINE + 4;
    fake_reset();
    forge(id, 0, 0xFFFFFFFE, 1, 100);
    forge(id, 1, 0xFFFFFFFF, 2, 100);
    check("sequence before the wrap", is(id, 2, 100));
    check("over 0xFFFFFFFF: still the newest", put(id, 3, 100) && seq_at(id, 0) == 0 && is(id, 3, 100) &&
          put(id, 4, 100) && seq_at(id, 1) == 1 && is(id, 4, 100));
}
static void unreadable(void)                                     // the flash says no: nothing older comes up, and it's not "empty"
{
    const int id = REC_DEF + 1;
    static uint8_t was[0x4000];
    fake_reset();
    put(id, 1, 200);
    put(id, 2, 200);
    memcpy(was, fake_flash + at(id, 0), sizeof was);
    fake_bad_at = at(id, 1) + 20;
    check("newer place can't be read: -1, and nothing is written",
          rec_read(id, out, BIG) == -1 && !put(id, 3, 200) && !memcmp(was, fake_flash + at(id, 0), sizeof was));
    fake_bad_at = at(id, 0) + 3;
    check("older place can't be read: -1 too", rec_read(id, out, BIG) == -1);
    fake_bad_at = at(id + 1, 0);
    check("nor can an empty one: -1, not 0", rec_read(id + 1, out, BIG) == -1);
    fake_bad_at = -1;
    check("readable again", is(id, 2, 200));
}
static void full(void)
{
    fake_reset();
    bool wrote = true, read = true;
    for (int round = 0; round < 3; round++) {                    // both places of each, then over the first again
        for (int id = 0; id < REC_N; id++) wrote = put(id, round * 40 + id, rec_max(id)) && wrote;
        for (int id = 0; id < REC_N; id++) read = is(id, round * 40 + id, rec_max(id)) && read;
    }
    check("all 40 at full size: written", wrote);
    check("no overlap", read);
    bool old = true, above = true;
    for (int i = 0; i < FAKE_OLD; i++) old = old && fake_flash[i] == 0x5A;
    for (uint32_t i = at(REC_N - 1, 2); i < FAKE_SIZE; i++) above = above && fake_flash[i] == 0xFF;
    check("nothing below 0x10000 changed", old && !fake_old_touched);
    check("all within 4 MB, nothing past the last place", at(REC_N - 1, 2) <= FAKE_SIZE && above);
}
static void before(void)                                         // her maps and lines of today, and going back to that firmware
{
    const int OLD_N = 32, OLD_END = 0xF0000;
    static uint8_t was[FAKE_SIZE];
    bool ok = true;
    fake_reset();
    for (int round = 0; round < 2; round++)                      // both places of each: once the first is the newer one, once the second
        for (int id = 0; id < OLD_N; id++) if (!round || id % 2) ok = before_write(id, fill(round * 40 + id, 300 + 7 * id), 300 + 7 * id) && ok;
    ok = before_write(REC_LINE + 5, NULL, 0) && ok;              // one deleted
    memcpy(was, fake_flash, FAKE_SIZE);
    bool whole = true, none = true;
    for (int id = 0; id < OLD_N; id++) whole = whole && is(id, id % 2 * 40 + id, id == REC_LINE + 5 ? 0 : 300 + 7 * id);
    for (int id = REC_THEME; id < REC_N; id++) none = none && is(id, 0, 0);
    check("written by the firmware before the themes: every record read whole", ok && whole);
    check("  no themes yet, and looking changes nothing", none && !memcmp(was, fake_flash, FAKE_SIZE));
    ok = true;
    for (int round = 0; round < 3; round++) for (int id = REC_THEME; id < REC_N; id++) ok = put(id, round + id, rec_max(id)) && ok;
    check("themes written, all full: nothing of that changed", ok && !memcmp(was, fake_flash, OLD_END));
    whole = true;
    for (int id = 0; id < OLD_N; id++) {
        int n = before_read(id, out, sizeof out), len = id == REC_LINE + 5 ? 0 : 300 + 7 * id;
        whole = whole && n == len && !memcmp(out, fill(id % 2 * 40 + id, len), len);
    }
    check("back to that firmware: it reads all of its own", whole);
    for (int id = 0; id < OLD_N; id++) whole = before_write(id, fill(90 + id, 200), 200) && whole;
    for (int id = REC_THEME; id < REC_N; id++) whole = whole && is(id, 2 + id, rec_max(id));
    check("  and writes them without touching the themes", whole);
}

int main(void)
{
    basics();
    cuts("3000 bytes over 2000", REC_DEF + 2, 1000, 2000, 3000, 1);
    cuts("a delete", REC_DEF + 2, 1000, 2000, 0, 1);
    cuts("the very first write", REC_DEF + 2, 0, 0, 3000, 1);
    cuts("the second write", REC_DEF + 2, 0, 2000, 3000, 1);
    cuts("a write after a delete", REC_LINE, 1000, 0, 900, 1);
    cuts("learned cells, 8 sectors", REC_CELLS + 9, 30000, 32000, rec_max(REC_CELLS), 499);
    flips();
    wrap();
    unreadable();
    full();
    before();
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
