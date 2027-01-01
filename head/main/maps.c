#include "maps.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "link.h"
#include "map.h"
#include "rec.h"
#include "store.h"

#define AGAIN 10                    // s until a write that failed is tried again
#define STILL 8                     // s after her last move before what she learned is saved ...
#define APART 30                    // ... and at most so often
static const char *TAG = "maps";

// One map. What flash has to do for it is only noted here (save, old_def, old_cells, cells): write_one() does it, a record a time
typedef struct {
    bool there;
    bool locked;                    // its record can't be read: not ours to write over, not a free place
    bool stored;                    // a whole definition is in flash
    bool save;                      // the definition isn't in flash yet
    bool old_def, old_cells;        // of a map that was here before: to be deleted, or written over
    bool learned;                   // she has learned something on it (for the map she's on: map.c knows)
    uint8_t *cells;                 // map_pack_cells(), not in flash yet
    int n_cells;
    int64_t wait;                   // a write failed: not before this
    mapdef_t def;
} one_t;
typedef struct { bool there, locked, save; int64_t wait; int len; uint8_t b[SAVED_MAX]; } saved_t;     // b = the bytes of "R", also in flash

static one_t *map;
static saved_t *saved;
static mapdef_t *scratch;           // under LOCK
static uint8_t *work;               // map_task's: a record on its way
static SemaphoreHandle_t mu;        // the lists. Never held during flash work. map.c's own lock may be taken inside it, never the other way round
static bool ready;
static int cur;                     // changes together with map.c's map, under LOCK, in map_task only
static bool cur_save;
static int64_t cur_wait;
static unsigned lv;
static enum { J_NONE, J_USE, J_DELETE, J_COPY, J_NEW } job;
static int job_i;
static bool unplaced;               // map_task's
static maps_state_t state;          // a copy for who only asks: nobody waits for that
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#define LOCK() xSemaphoreTake(mu, portMAX_DELAY)

static int64_t sec(void) { return esp_timer_get_time() / 1000000; }
static bool moving(void) { return link_moving(link_body()) || map_info().nav == NAV_GOING; }
static bool is(int i) { return i >= 0 && i < MAPS && map[i].there; }
static bool learned(const uint8_t *m, int n) { return n > 10 && (m[6] || m[7]); }       // "M" is wider than 0
static void unlock(void)            // tells what has changed
{
    maps_state_t s = {.cur = cur, .rev = map[cur].def.rev, .lv = lv, .learn = map[cur].def.learn, .unsaved = cur_save};
    for (int i = 0; i < MAPS; i++) s.unsaved |= map[i].save || map[i].old_def || map[i].old_cells || map[i].cells;
    for (int i = 0; i < SAVED; i++) s.unsaved |= saved[i].save;
    portENTER_CRITICAL(&mux);
    state = s;
    portEXIT_CRITICAL(&mux);
    xSemaphoreGive(mu);
}

// ---- in memory, all under LOCK ----
static int free_place(void)         // rather one with no deleted map in flash any more
{
    int second = -1;
    for (int i = MAPS - 1; i >= 0; i--) if (!map[i].there && !map[i].locked && map[i].old_def) second = i;
    for (int i = 0; i < MAPS; i++) if (!map[i].there && !map[i].locked && !map[i].old_def) return i;
    return second;
}
static void put_in(int i, const mapdef_t *d)        // a new map in a free place
{
    uint16_t before = map[i].def.rev, rev = esp_random();
    map[i].def = *d;
    map[i].def.rev = rev == before ? rev + 1 : rev;     // an old page's save of the map that was here before must not fit this one
    map[i].there = map[i].save = true;
    map[i].old_cells = true;                        // whatever still lies there, she never learned it on this one
    map[i].learned = false;
}
static void take_out(int i)
{
    free(map[i].cells);
    map[i].cells = NULL;
    map[i].there = map[i].save = map[i].learned = map[i].stored = false;
    map[i].old_def = map[i].old_cells = true;
}
static bool taken(const char *name)
{
    for (int i = 0; i < MAPS; i++) if (map[i].there && !strcmp(map[i].def.name, name)) return true;
    return false;
}
static void copy_name(char *out, const char *from)  // "Desk 2", "Desk 3" ... cut to 16 characters and 48 bytes
{
    for (int k = 2;; k++) {
        char end[16];
        int more = snprintf(end, sizeof end, " %d", k), n = 0, chars = 0;
        for (int i = 0; from[i];) {                 // n = whole characters that still fit
            do i++; while ((from[i] & 0xC0) == 0x80);
            if (++chars + more > 16 || i + more > 48) break;
            n = i;
        }
        memcpy(out, from, n);
        strcpy(out + n, end);
        if (!taken(out)) return;
    }
}
static void empty(mapdef_t *d, const char *name)    // auto learn, and A at 0, 0, 0
{
    memset(d, 0, sizeof *d);
    strcpy(d->name, name);
    d->learn = d->starts = 1;
}

// ---- the start ----
static int read_rec(int id, uint8_t *out, int max)  // -1 is rare and may pass
{
    int n = -1;
    for (int k = 0; k < 3 && n < 0; k++) n = rec_read(id, out, max);
    return n;
}
static bool line_len(const uint8_t *in, int len)    // "R": every length in it fits
{
    if (len < 5 || in[0] != 'R' || in[1] != 1 || in[3] < 1 || in[3] > 48 || len < 5 + in[3]) return false;
    int points = in[4 + in[3]];
    return points && len == 5 + in[3] + 4 * points;
}
static bool line_name(const uint8_t *in)            // the rule for names is mapdef.c's: a map with nothing but this name. Under LOCK
{
    uint8_t d[7 + 48 + 4] = {'D', 1, 0, 0, 0, 0, in[3]}, id;
    memcpy(d + 7, in + 4, in[3]);
    return mapdef_unpack(d, 7 + in[3] + 4, scratch, &id, NULL, NULL);
}
static bool keep_learned(void)      // what she has learned on this map: to be written. false = no memory. map_task
{
    uint8_t *b = heap_caps_malloc(MAP_CELLS_MAX, MALLOC_CAP_SPIRAM);
    if (!b) return false;
    map_saved();                    // what changes from here on is for the next time
    int n = map_pack_cells(b);
    LOCK();
    free(map[cur].cells);
    map[cur].cells = b;
    map[cur].n_cells = n;
    map[cur].learned = learned(b, n);
    unlock();
    return true;
}
void maps_start(void)
{
    mu = xSemaphoreCreateMutex();
    map = heap_caps_calloc(MAPS, sizeof *map, MALLOC_CAP_SPIRAM);
    saved = heap_caps_calloc(SAVED, sizeof *saved, MALLOC_CAP_SPIRAM);
    scratch = heap_caps_calloc(1, sizeof *scratch, MALLOC_CAP_SPIRAM);
    work = heap_caps_calloc(1, MAP_PACK_MAX, MALLOC_CAP_SPIRAM);
    ready = mu && map && saved && scratch && work;
    if (!ready) { ESP_LOGE(TAG, "no memory"); return; }

    int first = -1, locked = 0, n;
    uint8_t id;
    for (int i = 0; i < MAPS; i++) {
        one_t *m = &map[i];
        n = read_rec(REC_DEF + i, work, MAP_PACK_MAX);
        m->there = m->stored = n > 0 && mapdef_unpack(work, n, &m->def, &id, NULL, NULL);
        m->locked = n && !m->there;                 // also a whole one that isn't for us (a newer firmware's): left alone
        if (m->locked) { locked++; ESP_LOGW(TAG, "map %d can't be read", i); }
        if (!m->there) continue;
        if (first < 0) first = i;
        n = read_rec(REC_CELLS + i, work, MAP_PACK_MAX);
        m->learned = learned(work, n);
    }
    bool loaded;
    if (first >= 0) {
        int nr = store_map_nr();
        cur = is(nr) ? nr : first;
        n = read_rec(REC_CELLS + cur, work, MAP_PACK_MAX);
        loaded = map_load(&map[cur].def, work, n);
    } else {                                        // the first start with this version
        cur = free_place();
        if (cur < 0) cur = 0;                       // no flash at all: only in memory
        empty(scratch, "My map");
        put_in(cur, scratch);
        n = locked ? 0 : store_old_map(work, MAP_PACK_MAX);
        loaded = map_load(&map[cur].def, work, n);
        // saved like everything else, by map_task: her cells first, the definition last, so a switch-off in between just does it again
        if (n > 0 && !keep_learned()) n = -1;
        if (n < 0) map[cur].save = map[cur].old_cells = false;      // the old map may be there: the next start looks again
    }
    if (!loaded) ESP_LOGE(TAG, "no memory for map %d", cur);
    for (int s = 0; s < SAVED; s++) {
        saved_t *l = &saved[s];
        n = read_rec(REC_LINE + s, l->b, SAVED_MAX);
        l->there = n > 0 && line_len(l->b, n) && line_name(l->b);
        l->locked = n && !l->there;
        l->len = l->there ? n : 0;
    }
    LOCK();
    unlock();
    ESP_LOGI(TAG, "on map %d, \"%s\"", cur, map[cur].def.name);
}

// ---- flash: map_task, one record a call ----
static bool gone(int id) { return rec_read(id, work, MAP_PACK_MAX) == 0 || rec_write(id, NULL, 0); }
static void said(bool ok, const char *what, int i) { if (!ok) ESP_LOGW(TAG, "%s %d NOT saved", what, i); }      // not under LOCK: slow
// Every one of these takes its mark away first and puts it back when the write failed: what changes meanwhile is marked anew
static void write_cells(int i)
{
    one_t *m = &map[i];
    LOCK();
    m->old_cells = false;
    uint8_t *c = m->old_def ? NULL : m->cells;      // never this map's cells under a deleted one's definition. Only map_task touches m->cells
    unlock();
    bool ok = c ? rec_write(REC_CELLS + i, c, m->n_cells) : gone(REC_CELLS + i);
    LOCK();
    if (!ok) { m->old_cells = true; m->wait = sec() + AGAIN; }
    else if (c) { free(c); m->cells = NULL; }
    unlock();
    said(ok, "cells of map", i);
}
static void write_def(int i)
{
    one_t *m = &map[i];
    LOCK();
    int n = mapdef_pack(&m->def, i, work);
    m->save = false;
    unlock();
    bool ok = rec_write(REC_DEF + i, work, n);
    LOCK();
    if (ok) { m->stored = true; m->old_def = false; }
    else { m->save = true; m->wait = sec() + AGAIN; }
    unlock();
    said(ok, "map", i);
}
static void delete_def(int i)
{
    one_t *m = &map[i];
    LOCK();
    m->old_def = false;
    unlock();
    bool ok = gone(REC_DEF + i);
    LOCK();
    if (!ok) { m->old_def = true; m->wait = sec() + AGAIN; }
    unlock();
    said(ok, "delete of map", i);
}
static void write_nr(void)
{
    LOCK();
    cur_save = false;
    unlock();
    bool ok = store_map_nr_save(cur);
    LOCK();
    if (!ok) { cur_save = true; cur_wait = sec() + AGAIN; }
    unlock();
    said(ok, "number of map", cur);
}
static void write_line(int s)
{
    saved_t *l = &saved[s];
    LOCK();
    int n = l->there ? l->len : 0;
    memcpy(work, l->b, n);
    l->save = false;
    unlock();
    bool ok = n ? rec_write(REC_LINE + s, work, n) : gone(REC_LINE + s);
    LOCK();
    if (!ok) { l->save = true; l->wait = sec() + AGAIN; }
    unlock();
    said(ok, "line", s);
}
// The order matters for a switch-off in between. A map's cells before its definition: without one the place counts as free. New maps
// before old ones go: with none in flash the next start would bring back the older firmware's. A deleted map's definition goes before its
// cells. Only a new map in a place where that hasn't happened yet: the old cells go, its definition over the old one, then its own cells
static bool write_one(void)                         // false = nothing to do (now)
{
    int64_t now = sec();
    int whole = 0;
    for (int i = 0; i < MAPS; i++) {
        one_t *m = &map[i];
        whole += m->there && m->stored;
        if (!m->there || m->locked || now < m->wait) continue;
        if (m->old_cells || (m->cells && !m->old_def)) { write_cells(i); return true; }
        if (m->save) { write_def(i); return true; }
    }
    if (cur_save && map[cur].stored && now >= cur_wait) { write_nr(); return true; }
    for (int i = 0; i < MAPS; i++) {
        one_t *m = &map[i];
        if (m->there || m->locked || now < m->wait) continue;
        if (m->old_def && whole) { delete_def(i); return true; }
        if (!m->old_def && m->old_cells) { write_cells(i); return true; }
    }
    for (int s = 0; s < SAVED; s++)
        if (saved[s].save && !saved[s].locked && now >= saved[s].wait) { write_line(s); return true; }
    return false;
}

// ---- the slow jobs: map_task ----
static void done(const char *dropped)               // NULL = it went well. Under LOCK
{
    job = J_NONE;
    unlock();
    if (dropped) ESP_LOGW(TAG, "dropped: %s", dropped);
}
static void drop(const char *why) { LOCK(); done(why); }
static int cells_of(int i)                          // into work. -> length, 0 = nothing learned, -1 = can't tell
{
    if (i == cur) return map_pack_cells(work);
    if (map[i].cells) { memcpy(work, map[i].cells, map[i].n_cells); return map[i].n_cells; }
    return map[i].old_cells ? 0 : read_rec(REC_CELLS + i, work, MAP_PACK_MAX);
}
static void settle(void) { LOCK(); map_shapes(&map[cur].def); unlock(); }       // a trip that has just ended: what she found joins the map now
static bool leave(void)                             // what she learned here goes into flash first. false = not yet
{
    settle();
    if (!map_worth_saving()) return true;
    if (!keep_learned()) drop("no memory");
    return false;                                   // the next tick writes it, then the job comes round again
}
static const char *go_to(int i, int n)              // work = what she has learned there. NULL = done, else why not. Under LOCK
{
    if (!map_load(&map[i].def, work, n)) return moving() ? "she has set off" : "no memory, or she was driving when last heard of";
    cur = i;
    cur_save = true;
    lv++;
    return NULL;
}
static const char *begin(int i, const char *name)   // an empty map that starts where she stands: the same. Under LOCK
{
    empty(scratch, name);
    put_in(i, scratch);
    const char *why = go_to(i, 0);
    if (why) map[i].there = map[i].save = false;
    else unplaced = !map_put((spot_t){0, 0, 0});    // she set off in this moment, or was never heard yet: "I'm on A" is left
    return why;
}
static void placed(void) { if (unplaced) ESP_LOGW(TAG, "on a new map, but where on it isn't known"); unplaced = false; }        // not under LOCK
static int other(int i)                             // the first map that isn't i. Under LOCK
{
    for (int k = 0; k < MAPS; k++) if (k != i && map[k].there) return k;
    return -1;
}
static bool has_place(int i) { return map[i].def.starts || map[i].def.has_dock; }      // somewhere to put her on it. Under LOCK
static void use(int i)
{
    if (i != cur && !leave()) return;
    int n = i == cur ? 0 : cells_of(i);
    if (n < 0) { drop("what she learned there can't be read"); return; }
    LOCK();
    const char *why = NULL;
    if (i == cur) lv++;                             // she's on it
    else why = has_place(i) ? go_to(i, n) : "it has no start point or dock any more";
    done(why);
}
static void delete(int i)
{
    LOCK();
    int next = i == cur ? other(i) : -1;
    unlock();
    int n = next < 0 ? 0 : cells_of(next);
    if (n < 0) { drop("what she learned on the next one can't be read"); return; }
    LOCK();
    const char *why = NULL;
    if (i != cur) lv++;
    else if (next >= 0 || (next = other(i)) >= 0) why = go_to(next, n);     // other(): saved just now, so nothing's learned there
    else why = (next = free_place()) >= 0 ? begin(next, "My map") : "no place for an empty one";        // it was the last one
    if (!why) take_out(i);
    done(why);
    placed();
}
static void copy(int i)
{
    if (i == cur) settle();
    int n = cells_of(i);
    if (n < 0) { drop("what she learned there can't be read"); return; }
    uint8_t *b = learned(work, n) ? heap_caps_malloc(n, MALLOC_CAP_SPIRAM) : NULL;
    if (b) memcpy(b, work, n);
    else if (learned(work, n)) { drop("no memory"); return; }
    LOCK();
    int to = free_place();
    if (to < 0) { free(b); done("no place left"); return; }
    *scratch = map[i].def;
    copy_name(scratch->name, map[i].def.name);
    put_in(to, scratch);
    map[to].cells = b;
    map[to].n_cells = n;
    map[to].learned = b;
    lv++;
    done(NULL);
}
static void new_here(void)
{
    if (!leave()) return;
    LOCK();
    int to = free_place();
    if (to < 0) { done("no place left"); return; }
    char name[16];
    for (int k = 1; snprintf(name, sizeof name, "Map %d", k), taken(name);) k++;
    done(begin(to, name));
    placed();
}
void maps_tick(void)
{
    static int64_t moved, kept;
    if (!ready) return;
    int64_t now = sec();
    if (moving()) {
        moved = now;
        if (job) drop("she moves");
        return;
    }
    if (write_one()) return;
    switch (job) {
    case J_USE: use(job_i); break;
    case J_DELETE: delete(job_i); break;
    case J_COPY: copy(job_i); break;
    case J_NEW: new_here(); break;
    case J_NONE: if (map_worth_saving() && now - moved > STILL && now - kept > APART && keep_learned()) kept = now;
    }
}

// ---- what a phone (or her screen) asks for ----
static maps_r ask(int what, int i)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    LOCK();
    maps_r r = job ? M_BUSY : what != J_NEW && !is(i) ? M_BAD : what == J_USE && i != cur && !has_place(i) ? M_BAD :      // nowhere to put her
               (what == J_COPY || what == J_NEW) && free_place() < 0 ? M_FULL : M_OK;
    if (r == M_OK) { job_i = i; job = what; }
    unlock();
    return r;
}
maps_r maps_use(int i) { return ask(J_USE, i); }
maps_r maps_delete(int i) { return ask(J_DELETE, i); }
maps_r maps_copy(int i) { return ask(J_COPY, i); }
maps_r maps_new_here(void) { return ask(J_NEW, -1); }

maps_r maps_save(const uint8_t *in, int len, int *i)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    maps_r r = M_OK;
    const uint8_t *erase;
    uint8_t id;
    int n;
    LOCK();
    if (!mapdef_unpack(in, len, scratch, &id, &erase, &n)) r = M_BAD;
    else if (id == 255) {
        int to = free_place();
        if (to < 0) r = M_FULL;
        else put_in(id = to, scratch);
    } else if (!is(id)) r = M_BAD;
    else if (map[id].def.rev != scratch->rev) r = M_OLD;
    else {
        scratch->rev++;
        map[id].def = *scratch;
        map[id].save = true;
        if (id == cur) { map_shapes(&map[id].def); map_erase(erase, n); }
    }
    if (r == M_OK) { *i = id; lv++; }
    unlock();
    return r;
}
maps_r maps_put(int letter)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    LOCK();
    if (job && job != J_COPY) { unlock(); return M_BUSY; }      // it's about the map that comes, and she isn't on that yet
    const mapdef_t *d = &map[cur].def;
    bool ok = letter >= 0 && letter < STARTS && d->starts >> letter & 1 && mapdef_fits(d, d->start[letter]);
    maps_r r = !ok ? M_BAD : map_put(d->start[letter]) ? M_OK : link_body().online ? M_MOVING : M_BAD;
    unlock();
    return r;
}
maps_r maps_put_dock(void)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    LOCK();
    if (job && job != J_COPY) { unlock(); return M_BUSY; }
    const mapdef_t *d = &map[cur].def;
    maps_r r = !d->has_dock ? M_BAD : map_put(d->dock) ? M_OK : link_body().online ? M_MOVING : M_BAD;      // no mapdef_fits(): the dock is closer to the edge than she'd stand by herself
    unlock();
    return r;
}
maps_r maps_dock_here(void)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    LOCK();
    map_info_t at = map_info();
    maps_r r = job && job != J_COPY ? M_BUSY : at.lost || !link_body().online || abs(at.x) > 3000 || abs(at.y) > 3000 ? M_BAD : M_OK;
    if (r == M_OK) {
        mapdef_t *d = &map[cur].def;
        d->has_dock = true;
        d->dock = (spot_t){at.x, at.y, at.h};
        d->rev++;                                   // an open editor has the old spot: its save must not bring that back
        map[cur].save = true;
        map_shapes(d);
        lv++;
    }
    unlock();
    return r;
}
int maps_get(int i, uint8_t *out)
{
    if (!ready) return 0;
    LOCK();
    int n = is(i) ? mapdef_pack(&map[i].def, i, out) : 0;
    unlock();
    return n;
}
maps_row_t maps_row(int i)
{
    maps_row_t r = {0};
    if (!ready) return r;
    LOCK();
    if (is(i)) {
        const mapdef_t *d = &map[i].def;
        r = (maps_row_t){.starts = d->starts, .learn = d->learn, .there = true, .dock = d->has_dock};
        strcpy(r.name, d->name);
    }
    unlock();
    return r;
}
bool maps_def(int i, mapdef_t *d)
{
    if (!ready) return false;
    LOCK();
    bool ok = is(i);
    if (ok) *d = map[i].def;
    unlock();
    return ok;
}
static int add(char *out, int max, int n, const char *fmt, ...)
{
    va_list a;
    if (n >= max - 1) return n;
    va_start(a, fmt);
    n += vsnprintf(out + n, max - n, fmt, a);
    va_end(a);
    return n < max ? n : max - 1;
}
int maps_list(char *out, int max)
{
    int n = add(out, max, 0, "{\"maps\":["), on = 0;
    unsigned v = 0;
    if (ready) {
        uint8_t *b = heap_caps_malloc(MAP_CELLS_MAX, MALLOC_CAP_SPIRAM);
        LOCK();
        if (b) map[cur].learned = learned(b, map_pack_cells(b));
        for (int i = 0, some = 0; i < MAPS; i++) {
            if (!map[i].there) continue;
            const mapdef_t *d = &map[i].def;            // no " or \ in a name: mapdef.c
            n = add(out, max, n, "%s{\"i\":%d,\"n\":\"%s\",\"a\":%d,\"s\":%d,\"k\":%d,\"d\":%d}", some++ ? "," : "", i, d->name, d->learn, __builtin_popcount(d->starts), map[i].learned, d->has_dock);
        }
        on = cur;
        v = lv;
        unlock();
        free(b);
    }
    return add(out, max, n, "],\"cur\":%d,\"lv\":%u,\"sh\":[%d,%d,%d]}", on, v, SHELL_FRONT, SHELL_BACK, SHELL_SIDE);
}
maps_state_t maps_state(void)
{
    portENTER_CRITICAL(&mux);
    maps_state_t s = state;
    portEXIT_CRITICAL(&mux);
    s.unsaved |= map_worth_saving();
    return s;
}

// ---- saved lines ----
maps_r maps_line_save(const uint8_t *in, int len, int *slot)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    if (!line_len(in, len)) return M_BAD;
    LOCK();
    maps_r r = M_OK;
    int s = in[2];
    if (!line_name(in)) r = M_BAD;
    else if (s == 255) {
        for (s = 0; s < SAVED && (saved[s].there || saved[s].locked);) s++;
        if (s == SAVED) r = M_FULL;
    } else if (s >= SAVED || saved[s].locked) r = M_BAD;
    if (r == M_OK) {
        memcpy(saved[s].b, in, len);
        saved[s].b[2] = s;
        saved[s].len = len;
        saved[s].there = saved[s].save = true;
        *slot = s;
        lv++;
    }
    unlock();
    return r;
}
maps_r maps_line_delete(int slot)
{
    if (!ready) return M_BUSY;
    if (moving()) return M_MOVING;
    if (slot < 0 || slot >= SAVED) return M_BAD;
    LOCK();
    bool ok = saved[slot].there;
    if (ok) { saved[slot].there = false; saved[slot].save = true; lv++; }
    unlock();
    return ok ? M_OK : M_BAD;
}
int maps_line(int slot, char name[49], int16_t (*xy)[2])
{
    if (!ready || slot < 0 || slot >= SAVED) return 0;
    LOCK();
    int points = 0;
    if (saved[slot].there) {                        // "R": 'R', 1, slot, k, name, n, the points. line_len() has checked it
        const uint8_t *b = saved[slot].b;
        int k = b[3];
        points = b[4 + k];
        memcpy(name, b + 4, k);
        name[k] = 0;
        memcpy(xy, b + 5 + k, 4 * points);
    }
    unlock();
    return points;
}
int maps_lines(uint8_t *out)
{
    uint8_t *p = out + 3;
    memcpy(out, "L\1", 3);
    if (!ready) return 3;
    LOCK();
    for (int s = 0; s < SAVED; s++) {
        if (!saved[s].there) continue;
        out[2]++;
        *p++ = s;
        memcpy(p, saved[s].b + 3, saved[s].len - 3);
        p += saved[s].len - 3;
    }
    unlock();
    return p - out;
}
