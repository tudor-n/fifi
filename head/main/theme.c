#include "theme.h"
#include <stdlib.h>
#include <string.h>

static const struct { const char *name; theme_t t; } THEMES[THEME_N] = {
    {"appy",       {0x181816, 0xE8E6E6, 0x8E8E93, 0x2EC4B6, 0xFFB547, 0x242626, 0xE8E6E6, 0x181816, 0x2EC4B6, 0xE8E6E6}},
    {"appy-mono",  {0x181816, 0xE8E6E6, 0x8E8E93, 0xE8E6E6, 0xF0808A, 0x242626, 0xE8E6E6, 0x181816, 0xE8E6E6, 0xE8E6E6}},
    {"fifi",       {0x0E1116, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x0E1116, 0x2EC4B6, 0xEAF6F4}},
    {"fifi-black", {0x000000, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x000000, 0x2EC4B6, 0xEAF6F4}},
    {"system",     {0x000000, 0xF5F5F7, 0x8E8E93, 0x64A8FF, 0xFFD60A, 0x1C1C1E, 0xF5F5F7, 0x000000, 0x64A8FF, 0xF5F5F7}},
};
theme_t TH;
static int theme_i;
const char *theme_name(void) { return THEMES[theme_i].name; }
static uint32_t panel(uint32_t c)           // nearest colour the 16-bit panel can show (cutting off bits tints the greys)
{
    int r = ((c >> 16) * 31 + 127) / 255, g = ((c >> 8 & 255) * 63 + 127) / 255, b = ((c & 255) * 31 + 127) / 255;
    return (uint32_t)(r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
const char *theme_at(int i, theme_t *t)
{
    *t = THEMES[i].t;
    uint32_t *c = (uint32_t *)t;
    for (size_t k = 0; k < sizeof *t / sizeof *c; k++) c[k] = panel(c[k]);
    return THEMES[i].name;
}
bool theme_set(const char *n)
{
    for (int i = 0; i < THEME_N; i++) {
        if (strcmp(n, THEMES[i].name)) continue;
        theme_i = i;
        theme_at(i, &TH);
        return true;
    }
    return false;
}

// ---- six colours into a whole theme: whole numbers only, the same in web/theme.js ----
static int Y(uint32_t c) { return (54 * (c >> 16) + 183 * (c >> 8 & 255) + 19 * (c & 255)) / 256; }     // how light, 0..255
static uint32_t mix(uint32_t a, uint32_t b, int p)          // p percent of the way from a to b
{
    uint32_t m = 0;
    for (int s = 0; s <= 16; s += 8) m |= ((a >> s & 255) * (100 - p) + (b >> s & 255) * p + 50) / 100 << s;
    return m;
}
static uint32_t text(uint32_t on) { return Y(on) < 140 ? 0xFFFFFF : 0x000000; }
static uint32_t picked(const six_t *s, int i) { return (uint32_t)s->c[i][0] << 16 | s->c[i][1] << 8 | s->c[i][2]; }
theme_t theme_make(const six_t *s)
{
    theme_t t = {.bg = picked(s, 0), .eye = picked(s, 1), .surface = picked(s, 2), .primary = picked(s, 3),
                 .accent = picked(s, 4), .caution = picked(s, 5)};
    t.ok = t.accent;
    t.on_primary = text(t.primary);
    uint32_t grey = mix(t.bg, t.eye, 60);
    t.muted = grey;
    for (int p = 10; abs(Y(t.muted) - Y(t.bg)) < 70; p += 10) t.muted = mix(grey, text(t.bg), p);    // ends: at 100 it's far enough
    t.on_surface = abs(Y(t.eye) - Y(t.surface)) < 70 ? text(t.surface) : t.eye;
    return t;
}
bool theme_dim_eyes(const six_t *s) { return abs(Y(picked(s, 1)) - Y(picked(s, 0))) < 60; }
six_t theme_six(int i)
{
    const theme_t *t = &THEMES[i >= 0 && i < THEME_N ? i : 0].t;
    const uint32_t v[6] = {t->bg, t->eye, t->surface, t->primary, t->accent, t->caution};
    six_t s;
    for (int k = 0; k < 6; k++) { s.c[k][0] = v[k] >> 16; s.c[k][1] = v[k] >> 8; s.c[k][2] = v[k]; }
    return s;
}
