#include "theme.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static const struct { const char *name; theme_t t; } THEMES[THEME_N] = {
    {"appy",       {0x181816, 0xE8E6E6, 0x8E8E93, 0x2EC4B6, 0xFFB547, 0x242626, 0xE8E6E6, 0x181816, 0x2EC4B6, 0xE8E6E6, 0xE8E6E6, 0x8E8E93, 0}},
    {"appy-mono",  {0x181816, 0xE8E6E6, 0x8E8E93, 0xE8E6E6, 0xF0808A, 0x242626, 0xE8E6E6, 0x181816, 0xE8E6E6, 0xE8E6E6, 0xE8E6E6, 0x8E8E93, 0}},
    {"fifi",       {0x0E1116, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x0E1116, 0x2EC4B6, 0xEAF6F4, 0xEAF6F4, 0x8E979C, 0}},
    {"fifi-black", {0x000000, 0xEAF6F4, 0x8E979C, 0x2EC4B6, 0xFFB547, 0x1E252D, 0x2EC4B6, 0x000000, 0x2EC4B6, 0xEAF6F4, 0xEAF6F4, 0x8E979C, 0}},
    {"system",     {0x000000, 0xF5F5F7, 0x8E8E93, 0x64A8FF, 0xFFD60A, 0x1C1C1E, 0xF5F5F7, 0x000000, 0x64A8FF, 0xF5F5F7, 0xF5F5F7, 0x8E8E93, 0}},
};
theme_t TH;
static int theme_i;
const char *theme_name(void) { return THEMES[theme_i].name; }
static uint32_t panel(uint32_t c)           // nearest colour the 16-bit panel can show (cutting off bits tints the greys)
{
    int r = ((c >> 16) * 31 + 127) / 255, g = ((c >> 8 & 255) * 63 + 127) / 255, b = ((c & 255) * 31 + 127) / 255;
    return (uint32_t)(r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
void theme_panel(theme_t *t)
{
    uint32_t *c = (uint32_t *)t;
    for (size_t k = 0; k < offsetof(theme_t, own) / sizeof *c; k++) c[k] = panel(c[k]);
}
const char *theme_at(int i, theme_t *t)
{
    *t = THEMES[i].t;
    theme_panel(t);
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
static bool far_apart(uint32_t a, uint32_t b) { return abs(Y(a) - Y(b)) >= 70; }      // one can be read on the other
static uint32_t grey(uint32_t on, uint32_t words)           // the quieter words on `on`: towards the words' colour, still readable
{
    uint32_t from = mix(on, words, 60), c = from;
    for (int p = 10; !far_apart(c, on); p += 10) c = mix(from, text(on), p);        // ends: at 100 it's far enough
    return c;
}
uint32_t theme_word(uint32_t c, uint32_t on) { return !TH.own || far_apart(c, on) ? c : text(on); }
static uint32_t picked(const six_t *s, int i) { return (uint32_t)s->c[i][0] << 16 | s->c[i][1] << 8 | s->c[i][2]; }
theme_t theme_make(const six_t *s)
{
    theme_t t = {.bg = picked(s, 0), .eye = picked(s, 1), .surface = picked(s, 2), .primary = picked(s, 3),
                 .accent = picked(s, 4), .caution = picked(s, 5)};
    t.ok = t.accent;
    t.on_primary = text(t.primary);
    t.on_bg = far_apart(t.eye, t.bg) ? t.eye : text(t.bg);
    t.on_surface = far_apart(t.eye, t.surface) ? t.eye : text(t.surface);
    t.muted = grey(t.bg, t.eye);
    t.muted_s = grey(t.surface, t.on_surface);
    t.own = 1;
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
