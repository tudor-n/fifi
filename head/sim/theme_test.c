// theme.c on the PC: ./theme.sh. "theme_test make" works out the sets on stdin (36 hex a line) and "theme_test six" the
// built-in ones' six: web/theme_test.mjs holds theme.js against these.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "theme.h"

static int bad;
static void check(const char *w, int ok) { bad += !ok; printf("%s %s\n", ok ? "ok  " : "FAIL", w); }

static const char *ID[5] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
// the built-in five as they were before they moved here: on her screen (rounded to the panel's 16 bits), and their six
static const uint32_t TODAY[5][9] = {
    {0x181818, 0xE7E7E7, 0x8C8E94, 0x31C3B5, 0xFFB64A, 0x212429, 0xE7E7E7, 0x181818, 0x31C3B5},
    {0x181818, 0xE7E7E7, 0x8C8E94, 0xE7E7E7, 0xEF828C, 0x212429, 0xE7E7E7, 0x181818, 0xE7E7E7},
    {0x101018, 0xE7F7F7, 0x8C969C, 0x31C3B5, 0xFFB64A, 0x212429, 0x31C3B5, 0x101018, 0x31C3B5},
    {0x000000, 0xE7F7F7, 0x8C969C, 0x31C3B5, 0xFFB64A, 0x212429, 0x31C3B5, 0x000000, 0x31C3B5},
    {0x000000, 0xF7F7F7, 0x8C8E94, 0x63AAFF, 0xFFD708, 0x181C21, 0xF7F7F7, 0x000000, 0x63AAFF},
};
static const char *SIX[5] = {                    // background, eyes, menus, buttons, accent, warnings
    "181816E8E6E6242626E8E6E62EC4B6FFB547",
    "181816E8E6E6242626E8E6E6E8E6E6F0808A",
    "0E1116EAF6F41E252D2EC4B62EC4B6FFB547",
    "000000EAF6F41E252D2EC4B62EC4B6FFB547",
    "000000F5F5F71C1C1EF5F5F764A8FFFFD60A",
};

static int parse(const char *h, six_t *s)
{
    for (int i = 0; i < 18; i++) {
        unsigned v;
        if (sscanf(h + 2 * i, "%2x", &v) != 1) return 0;
        s->c[i / 3][i % 3] = v;
    }
    return 1;
}
static void print_six(const six_t *s) { for (int i = 0; i < 18; i++) printf("%02X", s->c[i / 3][i % 3]); putchar('\n'); }
static void print_made(const six_t *s)
{
    theme_t t = theme_make(s);
    const uint32_t v[] = {t.bg, t.eye, t.muted, t.accent, t.caution, t.surface, t.primary, t.on_primary, t.ok, t.on_surface, t.on_bg, t.muted_s};
    for (int i = 0; i < 12; i++) printf("%06X ", (unsigned)v[i]);
    printf("%d\n", theme_dim_eyes(s));
}

static int Y(uint32_t c) { return (54 * (c >> 16) + 183 * (c >> 8 & 255) + 19 * (c & 255)) / 256; }
static uint32_t rgb(const uint8_t *c) { return (uint32_t)c[0] << 16 | c[1] << 8 | c[2]; }
static int readable(const six_t *s)              // the six are kept, and what's worked out can be read
{
    theme_t t = theme_make(s);
    return t.bg == rgb(s->c[0]) && t.eye == rgb(s->c[1]) && t.surface == rgb(s->c[2]) && t.primary == rgb(s->c[3])
        && t.accent == rgb(s->c[4]) && t.caution == rgb(s->c[5]) && t.ok == t.accent
        && abs(Y(t.muted) - Y(t.bg)) >= 70 && abs(Y(t.on_surface) - Y(t.surface)) >= 70 && abs(Y(t.on_primary) - Y(t.primary)) >= 70
        && abs(Y(t.on_bg) - Y(t.bg)) >= 70 && abs(Y(t.muted_s) - Y(t.surface)) >= 70 && t.own
        && (abs(Y(t.eye) - Y(t.surface)) < 70 || t.on_surface == t.eye) && (abs(Y(t.eye) - Y(t.bg)) < 70 || t.on_bg == t.eye);
}
static six_t grey(int bg, int eye) { six_t s; memset(&s, bg, sizeof s); memset(s.c[1], eye, 3); return s; }

int main(int argc, char **argv)
{
    if (argc > 1) {
        char line[64];
        six_t s;
        if (!strcmp(argv[1], "six")) for (int i = 0; i < THEME_N; i++) { s = theme_six(i); print_six(&s); }
        else while (fgets(line, sizeof line, stdin)) { if (!parse(line, &s)) return 1; print_made(&s); }
        return 0;
    }
    theme_t t;
    check("five built in", THEME_N == 5);
    for (int i = 0; i < 5; i++) {
        char w[80];
        const char *id = theme_at(i, &t);
        snprintf(w, sizeof w, "%s: as it was, words in the eyes' and the grey colour", ID[i]);
        check(w, !strcmp(id, ID[i]) && !memcmp(&t, TODAY[i], sizeof TODAY[i]) && t.on_surface == t.eye && t.on_bg == t.eye
              && t.muted_s == t.muted && !t.own);
        snprintf(w, sizeof w, "  set by its name, TH and theme_name follow");
        memset(&TH, 0, sizeof TH);
        check(w, theme_set(ID[i]) && !memcmp(&TH, &t, sizeof t) && !strcmp(theme_name(), ID[i]));
        six_t s = theme_six(i), want;
        snprintf(w, sizeof w, "  its six");
        check(w, parse(SIX[i], &want) && !memcmp(&s, &want, sizeof s));
    }
    check("a name that isn't: nothing changes", !theme_set("own9") && !strcmp(theme_name(), "system"));

    srand(1);
    int ok = 1;
    for (int n = 0; n < 5000 && ok; n++) {
        six_t s;
        for (int i = 0; i < 18; i++) s.c[i / 3][i % 3] = rand() & 255;
        if (!(ok = readable(&s))) print_six(&s);
    }
    check("5000 random sets: grey text, menus' and buttons' words can be read", ok);
    six_t s = grey(0, 0);
    check("all black", readable(&s));
    s = grey(255, 255);
    check("all white", readable(&s));
    s = grey(128, 128);
    check("all grey 128", readable(&s));
    ok = 1;
    for (int g = 0; g < 256; g++) { s = grey(g, g); ok &= readable(&s); }
    check("all six the same grey, any grey", ok);

    // coloured words: in a built-in theme as they are, in an own one black or white where they couldn't be read
    theme_set("appy");
    check("built in: a coloured word stays, whatever it's on", theme_word(0x101010, 0x101010) == 0x101010 && theme_word(TH.ok, TH.ok) == TH.ok);
    s = grey(0, 255); TH = theme_make(&s);
    check("own: 70 apart stays", theme_word(0x464646, 0x000000) == 0x464646 && theme_word(0x000000, 0x464646) == 0x000000);
    check("own: 69 apart is white on dark, black on light", theme_word(0x454545, 0x000000) == 0xFFFFFF && theme_word(0xC8C8C8, 0xC8C8C8) == 0x000000);

    // rounding an own one to what her panel shows
    theme_t p = theme_make(&(six_t){{{0x18, 0x18, 0x16}, {0xE8, 0xE6, 0xE6}, {0x24, 0x26, 0x26}, {0xE8, 0xE6, 0xE6}, {0x2E, 0xC4, 0xB6}, {0xFF, 0xB5, 0x47}}});
    theme_panel(&p);
    check("rounded like the built-in ones, still an own one", p.bg == TODAY[0][0] && p.eye == TODAY[0][1] && p.accent == TODAY[0][3]
          && p.caution == TODAY[0][4] && p.surface == TODAY[0][5] && p.on_bg == p.eye && p.own == 1);
    theme_t q = p;
    theme_panel(&q);
    check("  twice is the same as once", !memcmp(&p, &q, sizeof p));

    s = grey(0, 59); ok = theme_dim_eyes(&s);
    s = grey(0, 60); ok &= !theme_dim_eyes(&s);
    s = grey(200, 141); ok &= theme_dim_eyes(&s);
    s = grey(200, 140); ok &= !theme_dim_eyes(&s);
    check("eyes hard to see: under 60 apart, darker or lighter", ok);

    puts(bad ? "FAILED" : "ALL OK");
    return bad ? 1 : 0;
}
