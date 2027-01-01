#include "load.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mapview.h"
#include "store.h"

#define VERSION 1
#define CHANGES 20
#define ASK_MAX 16                          // things in one message from Appy, each way
typedef struct { uint8_t version; uint16_t next; load_t l; uint32_t crc; } kept_t;      // as it is in flash
typedef struct { char what[LOAD_NAME]; uint8_t by; bool in; int64_t at; } change_t;
static SemaphoreHandle_t mu;
#define LOCK() xSemaphoreTake(mu, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(mu)
static kept_t *now;                         // PSRAM
static change_t *log_;                      // a ring, newest at log_n - 1
static unsigned log_n, rev;
static int64_t changed;                     // 0 = saved

// ---- names ----
// its length if it's well formed UTF-8 without control characters, as long as it likes, else -1. *fits = the bytes of its first 16 letters
static int name_len(const char *s, int *fits)
{
    int i = 0, letters = 0;
    *fits = 0;
    while (s[i]) {
        uint8_t c = s[i++];
        if (c < 0x20 || c == 0x7F) return -1;
        if (c >= 0x80) {
            int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            uint32_t u = c & (0x3F >> more), least = more == 3 ? 0x10000 : more == 2 ? 0x800 : 0x80;
            if (c < 0xC2 || c > 0xF4) return -1;
            for (; more; more--, i++) {
                if (((uint8_t)s[i] & 0xC0) != 0x80) return -1;
                u = u << 6 | (s[i] & 0x3F);
            }
            if (u < least || u > 0x10FFFF || (u >= 0xD800 && u <= 0xDFFF)) return -1;
        }
        if (++letters <= 16 && i < LOAD_NAME) *fits = i;
    }
    return i;
}
// without the spaces round it. cut: a longer one is cut off, else it's false
static bool clean(const char *in, char out[LOAD_NAME], bool cut)
{
    int fits;
    memset(out, 0, LOAD_NAME);
    while (*in == ' ') in++;
    int n = name_len(in, &fits);
    while (n > 0 && in[n - 1] == ' ') n--;
    if (n < 0 || (n > fits && !cut)) return false;
    if (n > fits) n = fits;
    while (n > 0 && in[n - 1] == ' ') n--;
    memcpy(out, in, n);
    return true;
}
static bool same(const char *a, const char *b)      // capitals and accents don't matter
{
    char p[LOAD_NAME], q[LOAD_NAME];
    if (!strcmp(a, b)) return true;
    name_plain(a, p, sizeof p);
    name_plain(b, q, sizeof q);
    if (strchr(p, '?') || strchr(q, '?')) return false;     // a letter her fonts don't have: could be any
    for (int i = 0;; i++) {
        char x = p[i] >= 'A' && p[i] <= 'Z' ? p[i] + 32 : p[i], y = q[i] >= 'A' && q[i] <= 'Z' ? q[i] + 32 : q[i];
        if (x != y) return false;
        if (!x) return true;
    }
}
const char *load_says(const thing_t *t) { return t->name[0] ? t->name : t->kind; }

// ---- the list. Everything down to load_start() is called inside LOCK ----
static void touched(void) { rev++; changed = esp_timer_get_time(); }
static void note(const thing_t *t, bool in, int by)
{
    change_t *c = &log_[log_n++ % CHANGES];
    strcpy(c->what, load_says(t));
    c->by = by;
    c->in = in;
    c->at = esp_timer_get_time();
}
static bool put(const char *name, const char *kind, int by)        // both clean
{
    load_t *l = &now->l;
    if (l->things >= LOAD_MAX || (!name[0] && !kind[0])) return false;
    thing_t *t = &l->thing[l->things++];
    t->id = now->next;
    if (!++now->next) now->next = 1;
    memcpy(t->name, name, LOAD_NAME);
    memcpy(t->kind, kind, LOAD_NAME);
    note(t, true, by);
    touched();
    return true;
}
static void take(int i, int by)
{
    load_t *l = &now->l;
    note(&l->thing[i], false, by);
    memmove(&l->thing[i], &l->thing[i + 1], (--l->things - i) * sizeof(thing_t));
    memset(&l->thing[l->things], 0, sizeof(thing_t));
    touched();
}
static int find(uint16_t id) { for (int i = 0; i < now->l.things; i++) if (now->l.thing[i].id == id) return i; return -1; }
static int preset(const char *name) { for (int i = 0; i < now->l.presets; i++) if (same(now->l.preset[i], name)) return i; return -1; }
static int meant(const char *what)          // which one Appy means, -1 = none
{
    const load_t *l = &now->l;
    for (int i = 0; i < l->things; i++) if (l->thing[i].name[0] && same(l->thing[i].name, what)) return i;
    for (int named = 0; named < 2; named++)
        for (int i = 0; i < l->things; i++) if (!l->thing[i].name[0] == !named && l->thing[i].kind[0] && same(l->thing[i].kind, what)) return i;
    return -1;
}
static bool sound(const kept_t *k)          // what was in flash can be used
{
    int fits;
    const load_t *l = &k->l;
    if (k->version != VERSION || !k->next || k->crc != esp_rom_crc32_le(0, (const uint8_t *)k, offsetof(kept_t, crc)) || l->things > LOAD_MAX || l->presets > PRESET_MAX) return false;
    for (int i = 0; i < l->things; i++) {
        const thing_t *t = &l->thing[i];
        if (t->name[LOAD_NAME - 1] || t->kind[LOAD_NAME - 1] || !t->id || name_len(t->name, &fits) < 0 || name_len(t->kind, &fits) < 0 || !load_says(t)[0]) return false;
    }
    for (int i = 0; i < l->presets; i++) if (l->preset[i][LOAD_NAME - 1] || name_len(l->preset[i], &fits) < 1) return false;
    return true;
}

void load_start(void)
{
    static const char *const FIRST[] = {"Drink", "Tool", "Snack"};
    if (!mu) mu = xSemaphoreCreateMutex();
    if (!now) now = heap_caps_calloc(1, sizeof *now, MALLOC_CAP_SPIRAM);
    if (!log_) log_ = heap_caps_calloc(CHANGES, sizeof *log_, MALLOC_CAP_SPIRAM);
    if (!mu || !now || !log_) abort();      // 3 KB of the 8 MB, at the start
    log_n = 0;
    changed = 0;
    rev = esp_random() & 0xFFFF;            // a page from before the restart reads the list again
    if (store_load_read(now, sizeof *now) && sound(now)) return;
    memset(now, 0, sizeof *now);
    now->version = VERSION;
    now->next = 1;
    for (int i = 0; i < 3; i++) strcpy(now->l.preset[now->l.presets++], FIRST[i]);
}
load_t load_get(void)
{
    LOCK();
    load_t l = now->l;
    UNLOCK();
    return l;
}
unsigned load_rev(void)
{
    LOCK();
    unsigned r = rev;
    UNLOCK();
    return r;
}
bool load_put(const char *name, const char *kind, int by)
{
    char n[LOAD_NAME], k[LOAD_NAME];
    if (!clean(name, n, false) || !clean(kind, k, false)) return false;
    LOCK();
    bool ok = put(n, k, by);
    UNLOCK();
    return ok;
}
bool load_take(uint16_t id, int by)
{
    LOCK();
    int i = find(id);
    if (i >= 0) take(i, by);
    UNLOCK();
    return i >= 0;
}
bool load_rename(uint16_t id, const char *name)
{
    char n[LOAD_NAME];
    if (!clean(name, n, false)) return false;
    LOCK();
    int i = find(id);
    bool ok = i >= 0 && (n[0] || now->l.thing[i].kind[0]);
    if (ok) { memcpy(now->l.thing[i].name, n, LOAD_NAME); touched(); }
    UNLOCK();
    return ok;
}
bool load_preset_add(const char *name)
{
    char n[LOAD_NAME];
    if (!clean(name, n, false) || !n[0]) return false;
    LOCK();
    bool ok = now->l.presets < PRESET_MAX && preset(n) < 0;
    if (ok) { memcpy(now->l.preset[now->l.presets++], n, LOAD_NAME); touched(); }
    UNLOCK();
    return ok;
}
bool load_preset_remove(const char *name)
{
    LOCK();
    load_t *l = &now->l;
    int i = preset(name);
    if (i >= 0) {
        memmove(l->preset[i], l->preset[i + 1], (--l->presets - i) * LOAD_NAME);
        memset(l->preset[l->presets], 0, LOAD_NAME);
        touched();
    }
    UNLOCK();
    return i >= 0;
}
void load_tick(void)
{
    LOCK();
    bool due = changed && esp_timer_get_time() - changed > 1000000;
    kept_t *k = due ? heap_caps_malloc(sizeof *k, MALLOC_CAP_SPIRAM) : NULL;
    if (k) {
        now->crc = esp_rom_crc32_le(0, (const uint8_t *)now, offsetof(kept_t, crc));
        memcpy(k, now, sizeof *k);
        changed = 0;
    }
    UNLOCK();
    if (!k) return;
    bool ok = store_load_save(k, sizeof *k);        // slow: nobody waits for it
    heap_caps_free(k);
    if (ok) return;
    LOCK();
    if (!changed) changed = esp_timer_get_time();   // once more in a second
    UNLOCK();
}

// ---- JSON out ----
typedef struct { char *s; int n, max; } text_t;
static void add(text_t *t, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    int k = vsnprintf(t->s + t->n, t->max - t->n, fmt, a);
    va_end(a);
    t->n = t->n + k < t->max ? t->n + k : t->max - 1;
}
static void bare(text_t *t, const char *s)          // what's between the quotes. Names have no control characters
{
    for (; *s; s++) add(t, *s == '"' || *s == '\\' ? "\\%c" : "%c", *s);
}
static void quoted(text_t *t, const char *s) { add(t, "\""); bare(t, s); add(t, "\""); }
static void carrying(text_t *t, const load_t *l)
{
    add(t, "\"carrying\":[");
    for (int i = 0; i < l->things; i++) {
        add(t, i ? ",{\"name\":" : "{\"name\":");
        quoted(t, l->thing[i].name);
        add(t, ",\"kind\":");
        quoted(t, l->thing[i].kind);
        add(t, "}");
    }
    add(t, "]");
}
int load_json(char *out, int max)
{
    text_t t = {out, 0, max};
    LOCK();
    const load_t *l = &now->l;
    add(&t, "{\"things\":[");
    for (int i = 0; i < l->things; i++) {
        add(&t, "%s{\"id\":%u,\"name\":", i ? "," : "", l->thing[i].id);
        quoted(&t, l->thing[i].name);
        add(&t, ",\"kind\":");
        quoted(&t, l->thing[i].kind);
        add(&t, "}");
    }
    add(&t, "],\"presets\":[");
    for (int i = 0; i < l->presets; i++) { if (i) add(&t, ","); quoted(&t, l->preset[i]); }
    add(&t, "]}");
    UNLOCK();
    return t.n;
}
int load_appy(char *out, int max)
{
    static const char *const BY[] = {"screen", "phone", "appy"};
    text_t t = {out, 0, max};
    int64_t at = esp_timer_get_time();
    LOCK();
    const load_t *l = &now->l;
    add(&t, l->things ? "\"held\":\"" : "\"held\":null,");
    for (int i = 0; i < l->things; i++) { if (i) add(&t, ", "); bare(&t, load_says(&l->thing[i])); }
    if (l->things) add(&t, "\",");
    carrying(&t, l);
    add(&t, ",\"changes\":[");
    for (unsigned i = 0; i < log_n && i < CHANGES; i++) {
        const change_t *c = &log_[(log_n - 1 - i) % CHANGES];
        add(&t, i ? ",{\"what\":" : "{\"what\":");
        quoted(&t, c->what);
        add(&t, ",\"in\":%s,\"by\":\"%s\",\"ago_s\":%lld}", c->in ? "true" : "false", BY[c->by], (long long)((at - c->at) / 1000000));
    }
    add(&t, "]");
    UNLOCK();
    return t.n;
}

// ---- JSON in: {"in":[names],"out":[names]}. Python writes other letters as \u0219, an emoji as two of them ----
typedef struct { const char *p, *end; bool bad; } in_t;
typedef struct { int n; char s[ASK_MAX][LOAD_NAME]; } names_t;
static void space(in_t *i) { while (i->p < i->end && (*i->p == ' ' || *i->p == '\t' || *i->p == '\n' || *i->p == '\r')) i->p++; }
static bool next(in_t *i, char c)           // is it c? then past it
{
    space(i);
    if (i->bad || i->p >= i->end || *i->p != c) return false;
    i->p++;
    return true;
}
static void want(in_t *i, char c) { if (!next(i, c)) i->bad = true; }
static uint32_t hex4(in_t *i)
{
    uint32_t u = 0;
    for (int k = 0; k < 4; k++, i->p++) {
        char c = i->p < i->end ? *i->p : 0;
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) { i->bad = true; return 0; }
        u = u << 4 | v;
    }
    return u;
}
// out: what fits of it, more than a name needs. NULL = only past it
static void string(in_t *i, char *out, int max)
{
    int n = 0;
    bool full = false;
    want(i, '"');
    while (!i->bad) {
        if (i->p >= i->end) { i->bad = true; return; }
        uint8_t c = *i->p++;
        if (c == '"') break;
        if (c < 0x20) { i->bad = true; return; }
        char b[4] = {c};
        int k = 1;
        if (c == '\\') {
            c = i->p < i->end ? *i->p++ : 0;
            if (c == 'u') {
                uint32_t u = hex4(i);
                if (u >= 0xD800 && u < 0xDC00 && i->end - i->p >= 6 && i->p[0] == '\\' && i->p[1] == 'u') {
                    const char *back = i->p;
                    i->p += 2;
                    uint32_t v = hex4(i);
                    if (v >= 0xDC00 && v < 0xE000) u = 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00);
                    else i->p = back;
                }
                if (u < 0x20 || u == 0x7F) u = ' ';
                if (u >= 0xD800 && u < 0xE000) u = '?';         // half of one
                if (u < 0x80) b[0] = u;
                else if (u < 0x800) { b[0] = 0xC0 | u >> 6; b[1] = 0x80 | (u & 63); k = 2; }
                else if (u < 0x10000) { b[0] = 0xE0 | u >> 12; b[1] = 0x80 | (u >> 6 & 63); b[2] = 0x80 | (u & 63); k = 3; }
                else { b[0] = 0xF0 | u >> 18; b[1] = 0x80 | (u >> 12 & 63); b[2] = 0x80 | (u >> 6 & 63); b[3] = 0x80 | (u & 63); k = 4; }
            } else if (c == '"' || c == '\\' || c == '/') b[0] = c;
            else if (c && strchr("bfnrt", c)) b[0] = ' ';
            else { i->bad = true; return; }
        }
        if (!out || full) continue;
        if (n + k >= max) { full = true; continue; }
        memcpy(out + n, b, k);
        n += k;
    }
    if (!out) return;
    // cut off in the middle of a letter that came as plain bytes: that one goes
    if (full) { while (n && ((uint8_t)out[n - 1] & 0xC0) == 0x80) n--; if (n && (uint8_t)out[n - 1] >= 0xC0) n--; }
    out[n] = 0;
}
static void skip(in_t *i, int deep)         // any value
{
    space(i);
    if (i->bad || i->p >= i->end || deep > 8) { i->bad = true; return; }
    char c = *i->p;
    if (c == '"') { string(i, NULL, 0); return; }
    if (c == '[' || c == '{') {
        char z = c == '[' ? ']' : '}';
        i->p++;
        if (next(i, z)) return;
        do {
            if (c == '{') { string(i, NULL, 0); want(i, ':'); }
            skip(i, deep + 1);
        } while (!i->bad && next(i, ','));
        want(i, z);
        return;
    }
    const char *from = i->p;                // a number, true, false, null: not looked at closely
    while (i->p < i->end && ((*i->p >= '0' && *i->p <= '9') || (*i->p >= 'a' && *i->p <= 'z') || strchr("+-.E", *i->p))) i->p++;
    if (i->p == from) i->bad = true;
}
static void names(in_t *i, names_t *l)
{
    char s[256];
    want(i, '[');
    l->n = 0;
    if (next(i, ']')) return;
    do {
        string(i, s, sizeof s);
        if (i->bad || l->n >= ASK_MAX || !clean(s, l->s[l->n], true) || !l->s[l->n][0]) { i->bad = true; return; }
        l->n++;
    } while (next(i, ','));
    want(i, ']');
}
static bool read_ask(const char *json, int n, names_t ask[2])       // 0 = in, 1 = out
{
    in_t i = {json, json + n, false};
    want(&i, '{');
    if (!next(&i, '}')) {
        do {
            char key[8];
            string(&i, key, sizeof key);
            want(&i, ':');
            if (i.bad) return false;
            if (!strcmp(key, "in")) names(&i, &ask[0]);
            else if (!strcmp(key, "out")) names(&i, &ask[1]);
            else skip(&i, 0);
        } while (!i.bad && next(&i, ','));
        want(&i, '}');
    }
    space(&i);
    return !i.bad && i.p == i.end;
}
static void list(text_t *t, const char *key, const names_t *l)
{
    add(t, ",\"%s\":[", key);
    for (int i = 0; i < l->n; i++) { if (i) add(t, ","); quoted(t, l->s[i]); }
    add(t, "]");
}
int load_apply(const char *json, int n, char *out, int max)
{
    names_t *q = heap_caps_calloc(4, sizeof *q, MALLOC_CAP_SPIRAM);     // in, out, not found, no room
    text_t t = {out, 0, max};
    if (q && read_ask(json, n, q)) {
        LOCK();
        for (int k = 0; k < q[1].n; k++) {
            int i = meant(q[1].s[k]);
            if (i >= 0) take(i, BY_APPY); else strcpy(q[2].s[q[2].n++], q[1].s[k]);
        }
        for (int k = 0; k < q[0].n; k++) {
            static const char none[LOAD_NAME];
            int i = preset(q[0].s[k]);
            if (!(i >= 0 ? put(none, now->l.preset[i], BY_APPY) : put(q[0].s[k], none, BY_APPY))) strcpy(q[3].s[q[3].n++], q[0].s[k]);
        }
        add(&t, "{\"ok\":%s,", q[2].n || q[3].n ? "false" : "true");
        carrying(&t, &now->l);
        UNLOCK();
        list(&t, "not_found", &q[2]);
        list(&t, "no_room", &q[3]);
        add(&t, "}");
    }
    heap_caps_free(q);
    return t.n;
}
