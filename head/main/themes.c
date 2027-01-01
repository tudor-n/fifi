#include "themes.h"
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "link.h"
#include "map.h"
#include "rec.h"
#include "screens.h"
#include "step.h"
#include "store.h"

#define OWN THEMES_OWN
#define TRY_US 5000000              // a try without another one is over: the phone has gone
#define CALM 333333                 // us between two redraws while she moves: each takes up to 0.3 s, and a touch or a Stop of her screen waits for it
#define AGAIN 10000000              // us until a write that failed is tried again
static const char *TAG = "themes";
static const char ID[OWN][5] = {"own0", "own1", "own2", "own3", "own4", "own5", "own6", "own7"};
static const char *const SHOWN[THEME_N] = {"appy", "appy mono", "fifi", "fifi black", "System"};      // the built-in ones' names

typedef struct {
    bool there;
    bool locked;                    // its record can't be read, or is a newer firmware's: left alone, not a free place
    bool save;                      // flash doesn't know it yet: that it's like this, or that it's gone
    int64_t wait;                   // a write failed: not before this
    six_t six;
    char name[49];
} own_t;
static own_t *own;
static SemaphoreHandle_t mu;        // all of this. Never held during flash work, and nothing else is taken inside it (the display's lock may be held around it)
static bool ready;
static int cur;                     // in use: 0 .. THEME_N - 1 built-in, THEME_N + i own i
static bool cur_save;
static int64_t cur_wait;
static bool trying;
static six_t tried;
static int64_t tried_at;
static unsigned tv;
#define LOCK() xSemaphoreTake(mu, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(mu)

static const char *id_of(int k) { theme_t t; return k < THEME_N ? theme_at(k, &t) : ID[k - THEME_N]; }
const char *theme_name(void) { return id_of(cur); }        // (one number, read at once: fine with or without LOCK)

// ---- in memory, all under LOCK ----
static int find(const char *id)     // -1 = none
{
    for (int k = 0; k < THEME_N + OWN; k++) if (!strcmp(id, id_of(k))) return k < THEME_N || own[k - THEME_N].there ? k : -1;
    return -1;
}
static bool taken(const char *name, int but)
{
    for (int k = 0; k < THEME_N; k++) if (!strcmp(name, id_of(k)) || !strcmp(name, SHOWN[k])) return true;
    for (int i = 0; i < OWN; i++) if (i != but && own[i].there && !strcmp(name, own[i].name)) return true;
    return false;
}
static bool try_on(void) { return trying = trying && esp_timer_get_time() - tried_at < TRY_US; }
static const six_t *six_now(void) { return try_on() ? &tried : cur >= THEME_N ? &own[cur - THEME_N].six : NULL; }       // NULL = a built-in one's
static theme_t theme_of(const six_t *s) { theme_t t = theme_make(s); theme_panel(&t); return t; }
static theme_t wanted(void)
{
    const six_t *s = six_now();
    theme_t t;
    if (s) return theme_of(s);
    theme_at(cur, &t);
    return t;
}
static void hex(const six_t *s, char c[37]) { for (int i = 0; i < 18; i++) snprintf(c + 2 * i, 3, "%02X", s->c[i / 3][i % 3]); }

// ---- flash. "T": 'T', 1, n, the name, the six colours ----
#define T_MAX (3 + 48 + 18)
static int pack(const own_t *o, uint8_t *b)
{
    int n = strlen(o->name);
    b[0] = 'T'; b[1] = 1; b[2] = n;
    memcpy(b + 3, o->name, n);
    memcpy(b + 3 + n, &o->six, 18);
    return 3 + n + 18;
}
static bool unpack(const uint8_t *b, int len, own_t *o)
{
    int n = len < 3 ? 0 : b[2];
    if (n < 1 || n > 48 || len != 3 + n + 18 || b[0] != 'T' || b[1] != 1 || !mapdef_name_ok(b + 3, n)) return false;
    memcpy(o->name, b + 3, n);
    o->name[n] = 0;
    memcpy(&o->six, b + 3 + n, 18);
    return true;
}
void themes_start(void)
{
    char id[16];
    uint8_t b[T_MAX];
    mu = xSemaphoreCreateMutex();
    own = heap_caps_calloc(OWN, sizeof *own, MALLOC_CAP_SPIRAM);
    ready = mu && own;
    theme_at(0, &TH);               // (nothing is drawn with it yet)
    if (!ready) { ESP_LOGE(TAG, "no memory"); return; }
    for (int i = 0; i < OWN; i++) {
        int n = -1;
        for (int k = 0; k < 3 && n < 0; k++) n = rec_read(REC_THEME + i, b, sizeof b);      // -1 is rare and may pass
        own[i].there = n > 0 && unpack(b, n, &own[i]);
        own[i].locked = n && !own[i].there;
        if (own[i].locked) ESP_LOGW(TAG, "%s can't be read", ID[i]);
    }
    if (!store_theme_load(id)) return;
    int k = find(id);
    if (k >= 0) cur = k;
    else {
        ESP_LOGW(TAG, "no theme %s: appy", id);
        // its place is empty: flash has to forget it, or the next one saved there would be in use. Anything else may be known again one day
        for (int i = 0; i < OWN; i++) if (!strcmp(id, ID[i]) && !own[i].locked) cur_save = true;
    }
    TH = wanted();
}
// The order matters for a switch-off in between: the theme in use, then that it's in use, then the rest. The place flash still names may
// have been deleted and have a new theme by now. A mark is taken away before the write and put back when it failed: what changes
// meanwhile is marked anew
void themes_tick(void)
{
    if (!ready || link_moving(link_body()) || map_info().nav == NAV_GOING) return;
    int64_t now = esp_timer_get_time();
    uint8_t b[T_MAX];
    int i = 0, n = 0;
    bool ok;
    LOCK();
    int first = cur_save && cur >= THEME_N && own[cur - THEME_N].save ? cur - THEME_N : -1;
    const char *id = cur_save && now >= cur_wait && first < 0 ? theme_name() : NULL;
    if (id) cur_save = false;
    else {
        if (first >= 0 && now >= own[first].wait) i = first;
        else while (i < OWN && !(own[i].save && now >= own[i].wait)) i++;
        if (i < OWN) { own[i].save = false; n = own[i].there ? pack(&own[i], b) : 0; }
    }
    UNLOCK();
    if (id) {
        ok = store_theme_save(id);
        LOCK();
        if (!ok) { cur_save = true; cur_wait = now + AGAIN; }
        UNLOCK();
    } else if (i < OWN) {
        id = ID[i];
        ok = n ? rec_write(REC_THEME + i, b, n) : rec_read(REC_THEME + i, b, sizeof b) == 0 || rec_write(REC_THEME + i, NULL, 0);
        LOCK();
        if (!ok) { own[i].save = true; own[i].wait = now + AGAIN; }
        UNLOCK();
    } else return;
    if (!ok) ESP_LOGW(TAG, "%s NOT saved", id);
}

// ---- her screen ----
void themes_draw_tick(void)
{
    static int64_t drawn;
    if (!ready) return;
    LOCK();
    theme_t t = wanted();
    UNLOCK();
    if (!memcmp(&t, &TH, sizeof t)) return;
    int64_t now = esp_timer_get_time();
    if (now - drawn < CALM && (link_moving(link_body()) || map_info().nav == NAV_GOING || step_busy())) return;     // the last one lands too: a later tick's
    drawn = now;
    TH = t;
    screens_redraw();
}
int themes_count(void)
{
    int n = THEME_N;
    if (!ready) return n;
    LOCK();
    for (int i = 0; i < OWN; i++) n += own[i].there;
    UNLOCK();
    return n;
}
const char *themes_at(int k, theme_t *t, char name[49])
{
    const char *id = NULL;
    if (k >= 0 && k < THEME_N) { strcpy(name, SHOWN[k]); return theme_at(k, t); }
    if (k < 0 || !ready) return NULL;
    LOCK();
    for (int i = 0; i < OWN && !id; i++) {
        if (!own[i].there || k-- > THEME_N) continue;
        id = ID[i];
        *t = theme_of(&own[i].six);
        strcpy(name, own[i].name);
    }
    UNLOCK();
    return id;
}

// ---- what a phone (or her screen) asks for ----
maps_r themes_use(const char *id)
{
    if (!ready) return M_BUSY;
    LOCK();
    int k = find(id);
    if (k >= 0) { cur = k; cur_save = true; trying = false; }      // also the same one: flash may name another that couldn't be read
    UNLOCK();
    return k >= 0 ? M_OK : M_BAD;
}
maps_r themes_try(const six_t *s)
{
    if (!ready) return M_BUSY;
    LOCK();
    tried = *s;
    tried_at = esp_timer_get_time();
    trying = true;
    UNLOCK();
    return M_OK;
}
void themes_end(void)
{
    if (!ready) return;
    LOCK();
    trying = false;
    UNLOCK();
}
maps_r themes_save(int i, const six_t *s, const char *name, int *out)
{
    if (!ready) return M_BUSY;
    size_t n = strlen(name);
    if (n > 48 || !mapdef_name_ok((const uint8_t *)name, n)) return M_BAD;
    LOCK();
    maps_r r = M_OK;
    bool new = i == 255;
    if (new) for (i = 0; i < OWN && (own[i].there || own[i].locked);) i++;
    if (taken(name, i) || (!new && (i < 0 || i >= OWN || !own[i].there))) r = M_BAD;
    else if (i == OWN) r = M_FULL;
    else {
        own_t *o = &own[i];
        if (new || memcmp(&o->six, s, sizeof *s) || strcmp(o->name, name)) {
            o->six = *s;
            strcpy(o->name, name);
            o->there = o->save = true;
            tv++;
        }
        if (try_on() && !memcmp(&tried, s, sizeof *s)) { cur = THEME_N + i; cur_save = true; trying = false; }
        *out = i;
    }
    UNLOCK();
    return r;
}
maps_r themes_delete(int i)
{
    if (!ready) return M_BUSY;
    if (i < 0 || i >= OWN) return M_BAD;
    LOCK();
    bool ok = own[i].there;
    if (ok) {
        own[i].there = false;
        own[i].save = true;
        if (cur == THEME_N + i) { cur = 0; cur_save = true; }
        tv++;
    }
    UNLOCK();
    return ok ? M_OK : M_BAD;
}
int themes_list(char *out, int max)
{
    int n = snprintf(out, max, "{\"themes\":["), some = 0;
    char c[37];
    if (ready) LOCK();
    for (int i = 0; ready && i < OWN; i++) {
        if (!own[i].there || n >= max) continue;
        hex(&own[i].six, c);                        // no " or \ in a name: mapdef_name_ok()
        n += snprintf(out + n, max - n, "%s{\"i\":%d,\"n\":\"%s\",\"c\":\"%s\"}", some++ ? "," : "", i, own[i].name, c);
    }
    if (n < max) n += snprintf(out + n, max - n, "],\"cur\":\"%s\",\"tv\":%u}", theme_name(), tv);
    if (ready) UNLOCK();
    return n < max ? n : max - 1;
}
themes_state_t themes_state(void)
{
    themes_state_t t = {0};
    if (!ready) { t.id = theme_name(); return t; }
    LOCK();
    const six_t *s = six_now();
    if (s) hex(s, t.c);
    t.id = theme_name();
    t.tv = tv;
    UNLOCK();
    return t;
}
