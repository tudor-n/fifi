// Tests of the Send her screen (screen_send.c). maps_* and the rest of map_* and link_path get faked here.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim.h"
#include "../main/face.h"
#include "../main/maps.h"
#include "../main/mapview.h"
#include "../main/screens.h"
#include "../main/settings.h"
#include "../main/sheets.h"
#include "../main/themes.h"

// ---- the fakes ----
static mapdef_t map[MAPS];
static bool there[MAPS];
static maps_state_t st;
static struct { char name[49]; int n; int16_t xy[255][2]; } saved[SAVED];
static maps_r says;                                 // what maps_use / maps_put / maps_put_dock answer
static bool deaf;                                   // map_go, map_dock, map_same, link_path say no
static int used, put, puts_, docked, same, packs, rows, twice;       // rows: maps_row() calls. twice: sent off while she was on her way
static struct { int n, x, y, mode, dock; bool blind; } went;
static struct { int n, points, mode; int16_t xy[ROUTE_MAX][2]; bool blind; } line;
maps_row_t maps_row(int i)
{
    maps_row_t r = {0};
    rows++;
    if (i < 0 || i >= MAPS || !there[i]) return r;
    r = (maps_row_t){.starts = map[i].starts, .learn = map[i].learn, .there = true, .dock = map[i].has_dock};
    strcpy(r.name, map[i].name);
    return r;
}
bool maps_def(int i, mapdef_t *d) { if (i < 0 || i >= MAPS || !there[i]) return false; *d = map[i]; return true; }
maps_state_t maps_state(void) { return st; }
maps_r maps_use(int i) { used = i; return says; }
maps_r maps_put(int k)
{
    put = k; puts_++;
    if (says != M_OK) return says;
    mapi.x = map[st.cur].start[k].x; mapi.y = map[st.cur].start[k].y; mapi.h = map[st.cur].start[k].h;
    mapi.lost = false; mapi.same_ok = true; mapi.nav = NAV_NONE; mapi.ver++;
    return M_OK;
}
maps_r maps_put_dock(void)
{
    docked++;
    if (says != M_OK) return says;
    mapi.x = map[st.cur].dock.x; mapi.y = map[st.cur].dock.y; mapi.h = map[st.cur].dock.h;
    mapi.lost = false; mapi.same_ok = true; mapi.nav = NAV_NONE; mapi.ver++;
    return M_OK;
}
int maps_line(int s, char name[49], int16_t (*xy)[2])
{
    if (s < 0 || s >= SAVED || !saved[s].n) return 0;
    strcpy(name, saved[s].name);
    memcpy(xy, saved[s].xy, 4 * saved[s].n);
    return saved[s].n;
}
static void count(void) { twice += link_moving(body) || mapi.nav == NAV_GOING; }
static bool sets_off(int x, int y, int mode, bool dock)
{
    count();
    went.n++; starts += !deaf; went.x = x; went.y = y; went.mode = mode; went.dock += dock; went.blind = blind;
    if (deaf) return false;
    mapi.nav = NAV_GOING; mapi.bx = x; mapi.by = y; mapi.to_dock = dock; mapi.ver++;
    return true;
}
bool map_go(int x, int y, uint8_t mode) { return sets_off(x, y, mode, false); }
bool map_dock(uint8_t mode) { return sets_off(map[st.cur].dock.x + 220, map[st.cur].dock.y, mode, true); }
bool map_same(void) { same++; if (!deaf) { mapi.lost = false; mapi.nav = NAV_NONE; } return !deaf; }
// what she learned: a strip of desk, a thing at its end, an edge behind that
int map_pack(uint8_t *o)
{
    static const int16_t Q[4] = {-5, -5, 30, 4};
    packs++;
    memcpy(o, "M\1", 2);
    memcpy(o + 2, Q, 8);
    for (int i = 0; i < 30; i++) o[10 + i] = 0x55;
    for (int j = 0; j < 4; j++) { int k = j * 30 + 28; o[10 + k / 4] ^= (1 ^ 2) << (k % 4 * 2); k++; o[10 + k / 4] ^= (1 ^ 3) << (k % 4 * 2); }
    o[40] = 0;
    return 41;
}
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode)
{
    count();
    line.n++; starts += !deaf; line.points = n; line.mode = mode; line.blind = blind;
    if (n <= ROUTE_MAX) memcpy(line.xy, xy, 4 * n);
    if (deaf) return false;
    body.starting = true;
    return true;
}

// how long she takes to draw a map, ms, and how often she did (run.sh: --wrap)
static int slow, draws;
void __real_view_draw(view_t v, const mapdef_t *d, const uint8_t *c, uint16_t *px);
void __wrap_view_draw(view_t v, const mapdef_t *d, const uint8_t *c, uint16_t *px) { draws++; us += slow * 1000; __real_view_draw(v, d, c, px); }

// ---- the stage ----
#define TOP 40                                      // y of the top row, and its two buttons
#define NAME 120, TOP
#define CROSS 428, TOP
#define LEFT 120, 424                               // the bottom row
#define GO 350, 424
static lv_obj_t *scr(void) { return lv_screen_active(); }
static bool reads(const char *t) { return find(scr(), t) != NULL; }
static uint16_t pix(int x, int y) { return ((uint16_t *)lv_display_get_buf_active(NULL)->data)[y * 480 + x]; }
static uint16_t rgb(uint32_t c) { return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F); }
static bool area(const char *t, lv_area_t *a)       // the button a label is in
{
    lv_obj_t *l = find(scr(), t);
    if (l) lv_obj_get_coords(lv_obj_get_parent(l), a);
    return l != NULL;
}
static bool is_at(const char *t, int x, int y, int w, int h)
{
    lv_area_t a;
    return area(t, &a) && a.x1 == x && a.y1 == y && lv_area_get_width(&a) == w && lv_area_get_height(&a) == h;
}
static bool lit(const char *t) { lv_area_t a; return area(t, &a) && pix(a.x1 + 30, a.y1 + 6) == rgb(TH.primary); }
static bool inside(lv_obj_t *o)                     // every label whole within the screen and within what it's in
{
    bool ok = true;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return true;
    if (lv_obj_check_type(o, &lv_label_class)) {
        lv_area_t a, p;
        lv_obj_get_coords(o, &a);
        lv_obj_get_coords(lv_obj_get_parent(o), &p);
        ok = a.x1 >= p.x1 && a.y1 >= p.y1 && a.x2 <= p.x2 && a.y2 <= p.y2;
        if (!ok) printf("     sticks out: \"%s\"\n", lv_label_get_text(o));
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) ok &= inside(lv_obj_get_child(o, i));
    return ok;
}
static void idle(void) { body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; }
static void desk(int i, const char *name)           // 120 x 60 cm with three start points and a thing on it
{
    mapdef_t *d = &map[i];
    memset(d, 0, sizeof *d);
    snprintf(d->name, sizeof d->name, "%s", name);
    d->rev = 1; d->learn = 1; d->starts = 7; d->n_rect = 2;
    d->start[0] = (spot_t){-100, 0, 0}; d->start[1] = (spot_t){100, 450, -900}; d->start[2] = (spot_t){-50, -450, 900};
    d->rect[0] = (rect_t){SHAPE_DESK, -200, -600, 400, 600};
    d->rect[1] = (rect_t){SHAPE_THING, 220, -380, 380, -180};
    there[i] = true;
}
static void reset(void)                             // one desk, she's on it and knows where
{
    memset(there, 0, sizeof there); memset(saved, 0, sizeof saved); memset(&went, 0, sizeof went); memset(&line, 0, sizeof line);
    desk(0, "Desk");
    st = (maps_state_t){.cur = 0, .rev = 1, .lv = st.lv + 1, .learn = true};
    mapi = (map_info_t){.x = 0, .y = 150, .h = 300, .ver = mapi.ver + 1, .same_ok = true};
    says = M_OK; deaf = false; used = put = -1; puts_ = docked = same = cmds = 0; blind = true;
    idle();
}
static void dock(int i) { map[i].has_dock = true; map[i].dock = (spot_t){-120, -500, 0}; }
static void open_it(void) { screens_command("auto"); run(2500); SCREEN_SEND.open(); run(700); }
static view_t view(int h) { return view_fit(&map[st.cur], NULL, (spot_t){mapi.x, mapi.y, mapi.h}, 448, h); }
static void tap_mm(int x, int y, int dx, int dy)    // the map's pixel for it, and a bit beside
{
    int u, v;
    view_px(view(280), x, y, &u, &v);
    tap(16 + u + dx, 84 + v + dy);
    run(100);
}
static void moves(void) { body.starting = false; body.state = ST_ROUTE; run(500); }
static void ends(uint8_t state, uint8_t why, uint8_t nav)
{
    body.state = state; body.why = why;
    if (nav) { mapi.nav = nav; mapi.ver++; }
    run(600);
}
static bool face(void) { return face_now() != FACE_NONE && !reads("Go") && !reads("She's here"); }
static void to_a(void) { open_it(); tap_mm(-100, 0, 0, 0); tap(GO); run(300); }

// ---- the map, a spot, Go ----
static void spots(void)
{
    reset(); open_it();
    check("Send her: the map's name, Routes and Go, no eyes", reads("Desk") && is_at("Routes", 16, 384, 220, 80) && is_at("Go", 244, 384, 220, 80) && face_now() == FACE_NONE);
    check("  Where to?", reads("Where to? Tap a spot") && !lit("Go") && inside(scr()));
    int u, v, x, y;
    view_px(view(280), 300, 300, &u, &v);
    check("  the desk is on it", pix(16 + u, 84 + v) != rgb(TH.bg) && pix(16 + u, 84 + v) != rgb(TH.surface));
    shot("send-map");
    tap(GO); run(300); check("Go with no spot: nothing", !went.n && reads("Where to? Tap a spot"));
    tap(216, 250); run(300);
    view_mm(view(280), 200, 166, &x, &y);
    char far[40];
    int mm = lroundf(hypotf(x - mapi.x, y - mapi.y));
    snprintf(far, sizeof far, "%d cm away", (mm + 5) / 10);
    check("a tap on the map: that far away", reads(far) && lit("Go"));
    shot("send-spot");
    tap(GO); run(300);
    check("Go: there, crawling, once, nothing blind", went.n == 1 && went.x == x && went.y == y && went.mode == 1 && !went.dock && !went.blind);
    check("  she thinks: says so, Go is gone", reads("Finding a way. Hands off") && !lit("Go") && face_now() == FACE_NONE);
    shot("send-thinking");
    moves(); check("  she sets off: her face", face() && went.n == 1);
    ends(ST_DOCKED, 10, NAV_THERE); run(3000); check("  there: nothing comes back", face());

    reset(); open_it(); tap_mm(-100, 0, 17, 16); check("23 px beside A = A", reads("To A")); shot("send-to-a");
    tap(GO); run(200); check("  exactly A", went.n == 1 && went.x == -100 && went.y == 0); mapi.nav = NAV_NONE; run(600);
    open_it(); tap_mm(-100, 0, 18, 18); check("25 px beside A = a spot", !reads("To A") && lit("Go"));
    tap_mm(100, 450, -5, 5); check("  another tap: B", reads("To B"));
    tap(40, 380); run(200); check("  a tap under the map changes nothing", reads("To B"));
    tap(CROSS); run(500); check("the cross closes it", face());
    SCREEN_SEND.open(); run(700); check("  opened again: no spot", reads("Where to? Tap a spot"));
    deaf = true; tap_mm(-100, 0, 0, 0); tap(GO); run(300);
    check("refused: says so and stays", went.n == 2 && reads("She didn't start") && reads("Try again") && reads("To A") && lit("Go") && inside(scr()));
    shot("send-refused");
    deaf = false; tap(240, 340); run(200); check("  a tap on the words takes them away, no more", !reads("She didn't start") && reads("To A"));
    tap(GO); run(200); check("  once more", went.n == 3 && mapi.nav == NAV_GOING); moves(); ends(ST_IDLE, 0, NAV_THERE);

    reset(); open_it(); tap_mm(-100, 0, 0, 0); body.state = ST_DRIVE; run(300);
    check("a phone drives her: no Go, still open", !lit("Go") && reads("Not while she's moving")); cmds = 0;
    tap(GO); run(300); check("  a touch then stops her, nothing else", !went.n && sent(CMD_PAUSE) == 1);
    mapi.x = 300; mapi.y = -100; run(1000); body.state = ST_STOPPED; run(1000); check("  and after: To A as before", reads("To A") && lit("Go")); shot("send-moved");
    body = (body_t){0}; run(300); check("offline: says so", reads("Body's not answering") && !lit("Go")); idle(); run(300);
    body.state = ST_LOWBATT; run(300); check("low battery closes it", face_now() == FACE_LOW && !reads("Go"));
    run(2500); tap(240, 240); tap(240, 240); run(500); tap(240, 286); run(700); check("  opened from the menu on a low battery: says that, no Go", reads(why_text(6)) && !reads("Not while she's moving") && !lit("Go") && inside(scr())); shot("send-low"); sheet_close(); idle(); run(2500);
}
// ---- the picture: in place, twice a second at most ----
static void pictures(void)
{
    reset(); open_it(); packs = 0;
    lv_obj_t *b = find(scr(), "Routes");
    for (int i = 0; i < 40; i++) { mapi.ver++; mapi.x += 2; run(100); }
    check("the map changes all the time: drawn twice a second at most, the page stays", packs >= 6 && packs <= 9 && find(scr(), "Routes") == b);
    run(600); packs = 0; run(3000); check("  nothing changes: not at all", !packs);
    rows = 0; run(3000); check("  nor are the lists asked (a save holds their lock)", !rows);
    int u, v;
    view_px(view(280), mapi.x, mapi.y, &u, &v);
    int n = 0;
    for (int y = -40; y < 40; y++) for (int x = -40; x < 40; x++) n += pix(16 + u + x, 84 + v + y) == rgb(TH.eye);
    check("  she's on it", n > 100);
    sheet_close(); run(300);
}
// ---- how a trip ends ----
static void endings(void)
{
    static const struct { uint8_t nav; const char *a, *b, *shot; } E[] = {
        {NAV_NEAR, "As close as she can get", "Something's there, or it's too close to an edge", "send-near"},
        {NAV_NOWAY, "No way there", "It's blocked all round on her map, or the desk ends there", "send-noway"},
        {NAV_GAVE_UP, "She gave up", "Too many dead ends. Drive her closer, or pick another spot", "send-gaveup"}};
    for (int i = 0; i < 3; i++) {
        reset(); to_a(); moves(); bool gone = face();
        ends(ST_STOPPED, 3, E[i].nav);
        check(E[i].a, gone && reads(E[i].a) && reads(E[i].b) && reads("To A") && inside(scr()));
        shot(E[i].shot);
        sheet_close(); run(300);
    }
    reset(); to_a(); moves(); mapi.lost = true; mapi.same_ok = false; ends(ST_STOPPED, 1, NAV_SHORT);
    check("The desk ends sooner: and where is she?", reads("The desk ends sooner than you drew it") && reads("Is she on the right start point?") && reads("Where is she?") && inside(scr())); shot("send-short");
    reset(); to_a(); ends(ST_IDLE, 0, NAV_NOWAY); check("no way before she moves: the same words, never closed", reads("No way there") && went.n == 1 && lit("Go"));
    static const struct { uint8_t why; bool back; } W[] = {{0, false}, {5, true}, {6, false}, {7, true}, {8, false}, {9, false}, {10, false}, {11, true}, {12, true}, {15, true}, {16, true}, {17, true},
        {3, false}};                                // 3: she was thinking of another way, map.c doesn't end a trip for it. So it was a Stop
    for (int i = 0; i < 13; i++) {
        char t[60];
        reset(); to_a(); moves(); ends(W[i].why == 8 || W[i].why == 9 ? ST_IDLE : ST_STOPPED, W[i].why, NAV_STOPPED); run(2000);
        snprintf(t, sizeof t, "stopped, why %d: %s", W[i].why, W[i].back ? "her screen says it" : "nothing comes");
        check(t, W[i].back ? reads("She stopped") && reads(why_text(W[i].why)) && inside(scr()) : face());
        if (W[i].why == 15) shot("send-odd");
        sheet_close(); run(300);
    }
    reset(); body.why = 5; to_a(); tap(240, 200); run(1500); check("touched while she thinks: over, no words", mapi.nav == NAV_STOPPED && reads("To A") && !reads("She stopped") && !reads("She didn't start"));
    reset(); to_a(); run(4500); mapi.nav = NAV_STOPPED; run(500); check("she never set off: says so", reads("She didn't start") && reads("Try again"));
    // touched on the way: she asks "fi?" and waits. Picked up then, that's no news
    for (int i = 0; i < 3; i++) {
        static const char *T[] = {"touched, then picked up: nothing comes", "touched, carried on, touched again, picked up: nothing", "touched, carried on, later picked up: her screen says it"};
        reset(); to_a(); moves(); body.speed = 100; body.mood = FACE_DRIVING; run(1500);
        for (int k = 0; k < (i ? 3 - i + 1 : 1); k++) {
            tap(240, 240); body.speed = k == 1 ? 100 : 0; body.mood = k == 1 ? FACE_DRIVING : FACE_IDLE; run(700);
            body.waiting = k != 1; run(k == 1 ? 3000 : 1500);
        }
        ends(ST_STOPPED, 5, NAV_STOPPED); run(1000);
        check(T[i], i == 2 ? reads("She stopped") && reads(why_text(5)) : face());
        sheet_close(); run(300);
    }
    // touched, and then she backs away from what she's at: that isn't driving on
    reset(); to_a(); moves(); body.speed = 100; body.mood = FACE_DRIVING; run(1500); tap(240, 240); body.mood = FACE_IDLE; body.speed = -60; run(3000); body.speed = 0; ends(ST_STOPPED, 5, NAV_STOPPED); run(1000);
    check("touched, backs off, picked up: nothing comes", face()); sheet_close(); run(300);
    // an edge, then thinking, and map.c gives up waiting for her after 4 s: nobody stopped her
    reset(); to_a(); moves(); body.state = ST_STOPPED; body.why = 3; run(4300); ends(ST_STOPPED, 3, NAV_STOPPED); check("no other way set off within 4 s: She stopped", reads("She stopped") && reads(why_text(3)));
    reset(); to_a(); moves(); body.state = ST_STOPPED; body.why = 3; run(2000); ends(ST_STOPPED, 3, NAV_STOPPED); run(1000); check("  ended sooner: somebody's Stop, nothing", face());
    reset(); to_a(); moves(); body.state = ST_STOPPED; body.why = 3; run(4300); tap(240, 240); run(1500); check("  touched after 4 s: nothing", mapi.nav == NAV_STOPPED && !reads("She stopped"));
    reset(); to_a(); moves(); mapi.bx = 77; run(300); ends(ST_STOPPED, 5, NAV_STOPPED); check("a phone sent her elsewhere: not ours any more", face());
    reset(); to_a(); moves(); mapi.nav = NAV_NONE; body.state = ST_IDLE; run(1000); check("put down by a phone: nothing", face());
    reset(); to_a(); moves(); SCREEN_DRIVE.open(); run(300); face_t f = face_now(); ends(ST_STOPPED, 5, NAV_STOPPED); run(1000);
    check("another screen is open then: it stays, and nothing comes later", face_now() == f && !reads("She stopped")); screens_command("auto"); run(2000); check("  really", face());
    // the same with a sheet of the old kind, before she ends and the words would come: it stays too (sheet_free)
    static const char *const OPEN[] = {"menu", "status", "settings"}, *const HAS[] = {"Send her", "Carrying", "Volume"};
    char f2[80];
    for (int i = 0; i < 3; i++) {
        reset(); to_a(); moves(); body.state = ST_STOPPED; body.why = 5; mapi.nav = NAV_STOPPED; run(70); screens_command(OPEN[i]); run(1000);
        snprintf(f2, sizeof f2, "  %s is open as she stops: it stays", OPEN[i]); check(f2, reads(HAS[i]) && !reads("She stopped")); screens_command("auto"); run(2000); check("    nothing comes later", face());
    }
    reset(); to_a(); moves(); body.state = ST_LOWBATT; run(300); ends(ST_LOWBATT, 6, NAV_STOPPED); run(1000); check("battery low on the way: nothing", face_now() == FACE_LOW);
    reset(); to_a(); moves(); body.state = ST_STOPPED; body.why = 5; mapi.nav = NAV_STOPPED; run(105); bool yet = face(); pt.x = 120; pt.y = 424; fingers = 1; run(400); fingers = 0; run(600);
    check("it comes back under a finger: that one taps nothing", yet && reads("She stopped") && reads("Go") && !reads("No saved lines. Draw one on the phone"));
    sheet_close(); run(300);
}
static void no_update(void)                  // one is coming in: nobody's sent anywhere
{
    reset(); dock(0); memset(&saved[0], 0, sizeof saved[0]); strcpy(saved[0].name, "Short"); saved[0].n = 1; saved[0].xy[0][0] = 300; open_it(); updating = true; starts = 0;
    tap_mm(-100, 0, 0, 0); tap(GO); run(500); check("an update comes in: Go says why not", reads("Not during an update") && !went.n && reads("To A") && lit("Go") && inside(scr())); shot("send-update");
    tap_mm(-120, -500, 0, 0); tap(GO); run(300); check("  the dock: the same", reads("Not during an update") && !went.n);
    tap(LEFT); run(300); tap(240, 120); run(300); tap(GO); run(300); check("  a saved line too", reads("Not during an update") && !line.n && !starts && mapi.nav == NAV_NONE);
    updating = false; tap(GO); run(300); check("  over: Go goes", line.n == 1 && starts == 1);
    idle(); screens_command("auto"); run(6000); mapi.nav = NAV_NONE; updating = false;
}
// ---- where is she? ----
static void lost(void)
{
    reset(); mapi.lost = true; mapi.same_ok = false; open_it();
    check("lost: Where is she?, A B C in one row, A picked", reads("Where is she?") && reads("Desk") && is_at("A", 16, 296, 144, 72) && is_at("B", 168, 296, 144, 72) && is_at("C", 320, 296, 144, 72) && lit("A") && !lit("B"));
    check("  She's here, no Not moved", is_at("She's here", 16, 384, 448, 80) && lit("She's here") && !reads("Not moved") && !reads("Routes") && inside(scr()));
    shot("send-lost");
    int u, v;
    spot_t a0 = map[0].start[0];
    view_px(view_fit(&map[0], NULL, a0, 448, 200), 100, 450, &u, &v); tap(16 + u + 10, 84 + v); run(300); check("B tapped on the map: picked", lit("B") && !lit("A"));
    tap(392, 332); run(700); check("pick C", lit("C") && !lit("A")); shot("send-lost-c");
    tap(GO); run(300); check("  She's here: she stands on C", puts_ == 1 && put == 2 && !docked && !went.n && reads("Where to? Tap a spot"));
    shot("send-found");
    reset(); mapi.lost = true; open_it(); check("not moved perhaps: offered", is_at("Not moved", 16, 384, 220, 80) && is_at("She's here", 244, 384, 220, 80)); shot("send-same");
    deaf = true; tap(LEFT); run(300); check("  it can't be: says so", same == 1 && reads("That didn't work. Try again")); deaf = false;
    tap(LEFT); run(300); check("  Not moved: found", same == 2 && !puts_ && reads("Where to? Tap a spot"));

    reset(); mapi.lost = true; mapi.same_ok = false; map[0].start[0] = (spot_t){390, 0, 0}; open_it();
    check("A start point where she doesn't fit: the next is picked", lit("B") && !lit("A"));
    tap(88, 332); run(300); check("  picked anyway: says so, She's here is off", !lit("A") && !lit("B") && reads("She doesn't fit there any more") && !lit("She's here") && inside(scr())); shot("send-nofit");
    tap(GO); run(300); check("  and can't be sent", !puts_);
    tap(240, 332); run(200); says = M_BAD; tap(GO); run(300); check("refused: says so and stays", puts_ == 1 && reads("That didn't work") && reads("She doesn't fit there any more") && reads("Where is she?"));
    says = M_BUSY; tap(240, 332); tap(GO); run(300); check("  busy", puts_ == 2 && reads("She's still busy with the last one. Try again") && inside(scr()));

    reset(); mapi.lost = true; mapi.same_ok = false; map[0].starts = 0; open_it();
    check("no start point: draw one", reads("Draw a start point on the phone first") && !lit("She's here") && inside(scr())); shot("send-nostart");
    tap(GO); run(200); check("  nothing to send", !puts_ && !docked);

    reset(); dock(0); mapi.lost = true; mapi.same_ok = false; map[0].starts = 63;
    for (int i = 3; i < 6; i++) map[0].start[i] = (spot_t){100, -300 + 150 * (i - 2), 0};
    open_it(); check("a dock and six: seven in a row, the dock picked", lit("Dock") && !lit("A") && reads("F") && inside(scr()));
    lv_area_t a, d; area("A", &a); area("Dock", &d); check("  from edge to edge", a.x1 == 16 && a.y1 == 296 && d.x2 == 463 && d.y2 == 367); shot("send-lost-dock");
    tap(GO); run(300); check("  She's here: in the dock", docked == 1 && !puts_ && reads("Where to? Tap a spot"));
    reset(); dock(0); mapi.lost = true; map[0].starts = 0; open_it(); tap(GO); run(300); check("only a dock: can be used", docked == 1);

    reset(); open_it(); tap_mm(-100, 0, 0, 0); mapi.lost = true; run(300); check("lost while it's open: asks", reads("Where is she?") && !reads("To A"));
    pt.x = 350; pt.y = 424; fingers = 1; run(60); mapi.lost = false; run(200); fingers = 0; run(200);
    check("found by a phone under the finger: She's here isn't Go", !went.n && !puts_ && reads("Where to? Tap a spot"));
}
// ---- the dock ----
static void docks(void)
{
    reset(); dock(0); open_it(); shot("send-dock-map"); tap_mm(-120, -500, 15, 15); check("a tap beside the dock: to the dock", reads("To the dock") && lit("Go")); shot("send-to-dock");
    tap(GO); run(200); check("  Go: into it, crawling", went.n == 1 && went.dock == 1 && went.mode == 1 && !went.blind);
    moves(); ends(ST_DOCKED, 10, NAV_THERE); run(1000); check("  in it: nothing comes back", face());
    reset(); dock(0); open_it(); tap_mm(-120, -500, 0, 0); tap(GO); run(200); moves(); ends(ST_STOPPED, 17, NAV_STOPPED);
    check("  not in it: says why", reads("She stopped") && reads(why_text(17)) && reads("To the dock") && inside(scr())); shot("send-nodock");
}
// ---- the lists ----
static bool row(const char *t, int i) { lv_area_t a; return area(t, &a) && a.x1 == 16 && a.x2 == 463 && a.y1 == 84 + 97 * i && a.y2 == 171 + 97 * i; }
static void sleeping(void)                          // left alone (screens.c): not on a trip
{
    const settings_t was = settings_get();
    settings_sleep(true); settings_wait(1);
    reset(); to_a(); run(70000); check("sent off, she thinks for over a minute: awake", went.n == 1 && mapi.nav == NAV_GOING && face_now() != FACE_ASLEEP && reads("Finding a way. Hands off"));
    moves(); cmds = 0; run(70000); check("  on her way: awake", face_now() != FACE_ASLEEP && !cmds);
    body.waiting = true; run(70000); check("  touched, she waits there: awake", face_now() != FACE_ASLEEP); body.waiting = false;
    mapi.nav = NAV_GOING; body.state = ST_IDLE; run(70000); check("  she thinks about the next way: awake", face_now() != FACE_ASLEEP);
    moves(); ends(ST_IDLE, 10, NAV_THERE); run(50000); check("  there: not yet", face_now() != FACE_ASLEEP); run(13000); check("  then asleep", face_now() == FACE_ASLEEP && light == 10);
    tap(240, 240); reset(); open_it(); tap_mm(-100, 0, 0, 0); run(300); bool ready = reads("Go"); run(62000);
    check("a spot picked, left alone: asleep, her map closed", ready && face_now() == FACE_ASLEEP && !reads("Go") && !reads("To A") && mapi.nav == NAV_NONE && !went.n);
    cmds = 0; tap(GO); run(2000); check("a touch where Go was only wakes her", face_now() == FACE_IDLE && !went.n && !line.n && cmds == 1 && sent(CMD_TOUCH) == 1);
    reset(); open_it(); mapi.lost = true; run(300); run(62000); puts_ = 0; tap(GO); run(1500); check("  the same where She's here was", !puts_ && !went.n && face_now() == FACE_IDLE);
    screens_command("auto"); settings_sleep(was.sleep); settings_wait(was.wait); run(500);
}
static void lists(void)
{
    char t[49];
    reset();
    for (int i = 1; i < 10; i++) { snprintf(t, sizeof t, "Desk number %d", i + 1); desk(i, t); }
    strcpy(map[1].name, "Bucătărie și 🤖"); strcpy(map[2].name, "WWWWWWWWWWWWWWWW WWWWWWWWWWWWWW"); map[3].starts = 0; map[4].starts = 1; dock(5); map[5].starts = 0; map[1].learn = 0;
    open_it(); tap(NAME); run(300);
    check("the name opens the list, four rows", reads("Maps") && row("Desk", 0) && row("Bucatarie si ?", 1) && row("Desk number 4", 3) && !reads("Desk number 5") && reads("More") && inside(scr()));
    check("  what's in use, how many start points", reads("in use") && reads("Auto learn, 3 start points") && reads("3 start points") && reads("No start point yet"));
    shot("send-list");
    tap(340, TOP); run(300); check("More: the next four", row("Desk number 5", 0) && row("Desk number 8", 3) && reads("Auto learn, 1 start point") && reads("Auto learn, dock")); shot("send-list2");
    tap(240, 220); run(300); check("  only a dock: that's enough to use it", used == 5); st.cur = 5; st.lv++; run(300); tap(NAME); run(300); st.cur = 0; st.lv++; used = -1; run(300);
    tap(340, TOP); run(300); check("  the last two", row("Desk number 9", 0) && row("Desk number 10", 1) && !reads("Desk number 8")); shot("send-list3");
    tap(340, TOP); run(300); check("  and round", row("Desk", 0));
    tap(240, 420); run(300); check("no start point: can't be used", used == -1 && reads("Draw a start point on the phone first") && inside(scr())); shot("send-list-nostart");
    tap(240, 440); run(200); check("  the words go, no row under them", used == -1 && !reads("Draw a start point on the phone first"));
    tap(240, 220); run(1000); check("a tap uses it", used == 1 && reads("One moment") && reads("in use"));
    used = -1; tap(240, 120); run(200); check("  one at a time", used == -1);
    st.cur = 1; st.lv++; mapi.lost = true; mapi.same_ok = false; mapi.ver++; run(700);
    check("  she's on it: back, and where is she?", reads("Where is she?") && reads("Bucatarie si ?")); shot("send-name");
    tap(NAME); run(300); tap(240, 120); run(4700); check("no switch for 4.8 s: still waiting", used == 0 && reads("One moment"));
    run(500); check("  after 5 s: says so", reads("Didn't work. Try again") && reads("Maps")); shot("send-list-failed");
    tap(240, 440); run(200); says = M_MOVING; tap(240, 120); run(200); check("refused: says so and stays", reads("Not while she's moving") && reads("Maps")); says = M_OK;
    tap(CROSS); run(300); check("the cross: back to the map", reads("Where is she?")); tap(NAME); run(300); used = -1;
    tap(240, 220); run(300); check("the one in use: just back", used == -1 && reads("Where is she?"));
    st.cur = 2; st.lv++; mapi.ver++; run(700); check("switched on a phone while it's open", !reads("Bucatarie si ?") && reads("Where is she?") && inside(scr())); shot("send-longname");
    tap(NAME); run(300); tap(340, TOP); tap(340, TOP); run(200); there[8] = there[9] = false; st.lv++; run(300); check("maps deleted on a phone: an emptied page isn't shown", reads("Desk number 8") || reads("Desk")); tap(CROSS);
    st.cur = 9; run(300); there[9] = true; st.lv++; st.rev = 5; run(300); tap(NAME); run(300); check("the list opens where hers is", reads("Desk number 10") && reads("in use"));
    sheet_close(); run(300);

    reset(); map[0].starts = 0; desk(1, "Two"); map[1].starts = 0; open_it(); tap(NAME); run(300); check("no maps with start points: the list says it", reads("No start point yet") && !reads("More"));
    tap(240, 220); run(200); check("  a tap says what to do", used == -1 && reads("Draw a start point on the phone first"));
    reset(); there[0] = false; open_it(); check("no map at all: no crash", reads("Maps")); tap(NAME); run(300); tap(240, 120); tap(GO); run(300);
    sheet_close(); run(300);
}
static int greens(void) { int n = 0; for (int y = 84; y < 364; y++) for (int x = 16; x < 464; x++) n += pix(x, y) == rgb(TH.ok); return n; }
static void routes(void)
{
    reset(); open_it(); tap(LEFT); run(300); check("no saved lines: says so", reads("Routes") && reads("No saved lines. Draw one on the phone") && inside(scr())); shot("send-noroutes");
    tap(CROSS); run(300);
    strcpy(saved[0].name, "Square");                // from where she stands: ahead, left, back
    static const int16_t Q[3][2] = {{200, 0}, {200, 150}, {-50, 150}};
    saved[0].n = 3; memcpy(saved[0].xy, Q, sizeof Q);
    st.lv++; open_it(); tap(LEFT); run(300); check("the list, before any line was picked: the right length", reads("60 cm, about 10 s")); tap(CROSS); run(300);
    strcpy(saved[3].name, "Long");
    saved[3].n = 255;
    for (int i = 0; i < 255; i++) { saved[3].xy[i][0] = lroundf(150 * sinf((i + 1) / 20.0f)); saved[3].xy[i][1] = (i + 1) * -2; }
    strcpy(saved[11].name, "Zigzag");
    saved[11].n = 255;
    for (int i = 0; i < 255; i++) { saved[11].xy[i][0] = i * 4; saved[11].xy[i][1] = i % 2 ? 200 : -200; }
    st.lv++; run(300); tap(LEFT); run(300);
    check("her saved lines", row("Square", 0) && row("Long", 1) && row("Zigzag", 2) && reads("60 cm, about 10 s") && !reads("More") && inside(scr())); shot("send-routes");
    tap(240, 120); run(700); check("a tap shows it on the map", reads("60 cm, about 10 s") && lit("Go"));
    float a = mapi.h * (float)M_PI / 1800;          // 120, 0 in her frame is on the line
    int u, v;
    view_px(view(280), lroundf(mapi.x + 120 * cosf(a)), lroundf(mapi.y + 120 * sinf(a)), &u, &v);
    check("  from where she stands, the way she looks", pix(16 + u, 84 + v) == rgb(TH.ok)); shot("send-route");
    tap(GO); run(300); static const int16_t W[4][2] = {{0, 0}, {200, 0}, {200, 150}, {-50, 150}};
    check("  Go: that line, from her, crawling", line.n == 1 && line.points == 4 && line.mode == 1 && !line.blind && !memcmp(line.xy, W, sizeof W) && !went.n);
    check("  Off she goes", reads("Off she goes. Hands off") && !lit("Go"));
    moves(); check("  her face", face()); ends(ST_DOCKED, 10, 0); run(1000); check("  done: nothing comes back", face());
    static const struct { uint8_t state, why; bool back; } W2[] = {{ST_STOPPED, 3, true}, {ST_STOPPED, 1, true}, {ST_IDLE, 8, false}, {ST_IDLE, 9, false}, {ST_STOPPED, 6, false}, {ST_IDLE, 0, false}, {ST_DRIVE, 0, false}};
    for (int i = 0; i < 7; i++) {
        idle(); open_it(); tap(LEFT); run(300); tap(240, 120); run(300); tap(GO); run(300); moves(); ends(W2[i].state, W2[i].why, 0); run(1000);
        char t[60];
        snprintf(t, sizeof t, "a line ends, why %d: %s", W2[i].why, W2[i].back ? "her screen says it" : "nothing comes");
        check(t, W2[i].back ? reads("She stopped") && reads(why_text(W2[i].why)) && reads("Where to? Tap a spot") : face());
        sheet_close(); run(300);
    }
    // two lines of as many points: the second one gets a view of its own
    strcpy(saved[4].name, "Far"); saved[4].n = 3;
    static const int16_t F[3][2] = {{900, 0}, {900, 900}, {-50, 900}};
    memcpy(saved[4].xy, F, sizeof F); st.lv++;
    idle(); open_it(); tap(LEFT); run(300); tap(240, 314); run(900); int alone = greens(); shot("send-route-far");
    sheet_close(); run(300); open_it(); tap(LEFT); run(300); tap(240, 120); run(900); tap(LEFT); run(300); tap(240, 314); run(900); shot("send-route-second");
    check("a second line of as many points: seen whole as well", alone > 1000 && greens() == alone);
    saved[4].n = 0; st.lv++; sheet_close(); run(300);
    idle(); open_it(); tap(LEFT); run(300); tap(240, 120); run(300); tap(GO); run(4500); body.starting = false; run(600); check("a line she never begins: says so", reads("She didn't start") && lit("Go"));
    line.n = 0; tap(240, 200); run(100); tap(LEFT); run(300); tap(240, 220); run(700); shot("send-route-long"); tap(GO); run(300);
    check("255 points go as 52 at most, both ends kept", line.n == 1 && line.points > 4 && line.points <= ROUTE_MAX && !line.xy[0][0] && !line.xy[0][1] && line.xy[line.points - 1][0] == saved[3].xy[254][0] && line.xy[line.points - 1][1] == -510);
    moves(); ends(ST_DOCKED, 10, 0);
    idle(); open_it(); tap(LEFT); run(300); tap(240, 314); run(300); check("too many bends: says so, stays in the list", reads("Too many bends") && reads("Draw it a bit simpler on the phone") && reads("Square")); shot("send-bends");
    tap(240, 440); run(100); tap(240, 120); run(300); tap_mm(-100, 0, 0, 0); check("a tap on the map instead: A, the line is gone", reads("To A")); line.n = 0; tap(GO); run(200);
    check("  and Go goes to A", went.n == 1 && !line.n); mapi.nav = NAV_NONE; run(600);
    open_it(); tap(LEFT); run(300); deaf = true; tap(240, 120); run(300); tap(GO); run(300); check("line refused: says so and stays", reads("She didn't start") && lit("Go")); deaf = false;
    // a map learned by driving, no desk drawn: a line that goes further than what she knows is still seen whole
    map[0].n_rect = 0; map[0].starts = 1; saved[0].xy[1][1] = saved[0].xy[2][1] = 1500; st.rev = ++map[0].rev; open_it(); tap(LEFT); run(300); tap(240, 120); run(900); shot("send-route-nodesk");
    int n = 0; for (int y = 84; y < 364; y++) for (int x = 16; x < 464; x++) n += pix(x, y) == rgb(TH.ok);
    int edge = 0; for (int y = 84; y < 364; y++) edge += pix(16, y) == rgb(TH.ok) || pix(463, y) == rgb(TH.ok); for (int x = 16; x < 464; x++) edge += pix(x, 84) == rgb(TH.ok) || pix(x, 363) == rgb(TH.ok);
    check("a line further than the map: seen whole", n > 1000 && !edge);
    sheet_close(); run(300);
}
// the same screen again, in a display with no memory left
#include "esp_heap_caps.h"
extern const screen_t poor_screen;
static void poor(void)
{
    reset(); screens_command("auto"); run(2500); poor_screen.open(); run(500);
    check("no memory: says so", reads("Didn't work. Try again") && inside(scr()) && !reads("Go")); shot("send-nomem");
    tap(240, 200); tap(GO); tap(LEFT); tap(NAME); run(1000); check("  nothing to tap but the cross", reads("Didn't work. Try again") && !went.n);
    mapi.lost = true; mapi.ver++; st.lv++; run(1000); check("  whatever changes", reads("Didn't work. Try again"));
    tap(CROSS); run(500); check("  which closes it", face());
}
void sim_send(void)
{
    spots(); pictures(); endings(); no_update(); lost(); docks(); sleeping(); lists(); routes(); poor();
    static const char *N[THEME_N] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    for (int i = THEME_N - 1; i >= 0; i--) {
        char f[40];
        snprintf(f, sizeof f, "theme %s", N[i]); screens_command(f);
        reset(); dock(0); open_it(); tap_mm(100, 450, 0, 0); run(700); snprintf(f, sizeof f, "send-%s", N[i]); shot(f);
        mapi.lost = true; run(700); snprintf(f, sizeof f, "send-lost-%s", N[i]); shot(f);
    }
    srand(5); reset(); memcpy(saved[0].xy, map[0].start, 12); twice = 0;      // (any three points)
    for (int i = 0; i < 3000; i++) {                // random fingers while everything changes: no crash, no second trip while one is on
        if (i % 20 == 0) { SCREEN_SEND.open(); run(450); }
        int k = rand() % 40;
        if (k == 0) mapi.lost = !mapi.lost;
        else if (k == 1) { st.cur = rand() % 3; st.lv++; there[1] = !there[1]; }
        else if (k == 2) { static const uint8_t S[] = {ST_IDLE, ST_ROUTE, ST_STOPPED, ST_LOWBATT}; body.state = S[rand() % 4]; body.starting = false; mapi.nav = rand() % 8; }
        else if (k == 3) body.online = !body.online;
        else if (k == 4) { says = rand() % 6; deaf = rand() % 2; }
        else if (k == 5) { saved[0].n = rand() % 2 * 3; st.rev++; }
        tap(rand() % 480, rand() % 480);
        if (k > 30) { run(60); tap(GO); }        // (Go has to be seen first)
    }
    mapi = (map_info_t){0}; idle(); screens_command("auto"); run(6000);
    check("random touches: she was sent off, never while on her way", went.n + line.n > 20 && !twice);
    printf("     sent off %d + %d times, %d on her way\n", went.n, line.n, twice);
    check("Send her: idle again after 3000 random touches", face_now() == FACE_IDLE);
    body = (body_t){0};
}
// ---- a phone picks colours, 16 a second, and every screen in every theme ----
static bool seen_img = true;
static bool whole(lv_obj_t *o)                      // the map's picture is there, not hidden
{
    if (lv_obj_check_type(o, &lv_image_class)) return !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) if (whole(lv_obj_get_child(o, i))) return true;
    return false;
}
static int fits_;                             // after how many of them the picture had the same colours as the marks
static void picks(int ms) { for (; ms > 0; ms -= 60) { pick_colours(); run(65); seen_img &= whole(scr()); fits_ += pix(18, 86) == rgb(TH.bg); } }
static void picking(void)
{
    reset(); open_it(); tap_mm(-100, 0, 0, 0); packs = 0; seen_img = true; picks(3000);
    check("colours change: the chosen goal stays, the map never goes", reads("To A") && lit("Go") && seen_img && TH.own && packs <= 7);
    fits_ = 0; picks(1800); check("  the marks don't stand on old colours", fits_ == 30);
    for (int i = 0; i < 2; i++) {
        slow = i ? 300 : 30; pick_colours(); run(700); draws = 0;
        int64_t t = us; picks(6000); t = (us - t) / 1000;
        printf("     (%d ms each: drawn %d times in %d ms)\n", slow, draws, (int)t);
        check(i ? "  one that takes very long: still twice a second" : "  a map that takes long to draw: a fifth of the time at most", draws * (i ? 500 : 5 * slow) <= t + 500 && draws * (i ? 700 : 9 * slow) >= t && seen_img);
    }
    slow = 0;
    run(600); int u, v; view_px(view(280), 380, 580, &u, &v); check("  and is drawn in the new ones", pix(18, 86) == rgb(TH.bg) && pix(16 + u, 84 + v) != rgb(TH.bg));
    themes_end(); run(700); check("  over: in the old ones again", pix(18, 86) == rgb(TH.bg) && !TH.own && reads("To A"));
    pick_colours(); run(60); tap(GO); check("  Go: to A, once", went.n == 1 && went.x == -100 && went.y == 0 && reads("Finding a way. Hands off"));
    picks(1500); check("  while she thinks: not sent again, not stopped", went.n == 1 && mapi.nav == NAV_GOING && reads("Finding a way. Hands off") && !lit("Go"));
    moves(); picks(600); check("  she sets off: her face", face()); ends(ST_STOPPED, 3, NAV_NEAR); check("  the trip's end still comes", reads("As close as she can get") && went.n == 1);
    picks(600); check("    and the words stay", reads("As close as she can get") && reads("To A")); sheet_close(); run(300);
    reset(); open_it(); pt.x = 216; pt.y = 250; fingers = 1; picks(240); fingers = 0; run(100); check("under a finger: one spot", lit("Go") && !went.n);
    pt.x = 350; pt.y = 424; fingers = 1; picks(240); check("  on Go: not before it's lifted", !went.n); fingers = 0; run(100); check("  once", went.n == 1); mapi.nav = NAV_NONE; run(600);
    reset(); mapi.lost = true; open_it(); tap(392, 332); picks(600); themes_end(); run(700); check("where is she: C stays picked", lit("C") && !lit("A") && !puts_);
    reset(); for (int i = 1; i < 10; i++) { char t[24]; snprintf(t, sizeof t, "Desk number %d", i + 1); desk(i, t); }
    open_it(); tap(NAME); run(300); tap(340, TOP); run(300); picks(600); check("the list stays on its second page", reads("Desk number 5") && !reads("Desk number 4") && used == -1);
    tap(240, 220); picks(600); check("  a switch goes on waiting", used == 5 && reads("One moment")); used = -1; run(5000); check("  once", used == -1 && reads("Didn't work. Try again"));
    reset(); strcpy(saved[0].name, "Square"); static const int16_t Q[3][2] = {{200, 0}, {200, 150}, {-50, 150}}; saved[0].n = 3; memcpy(saved[0].xy, Q, sizeof Q); st.lv++;
    open_it(); tap(LEFT); run(300); picks(300); tap(240, 120); picks(600); check("a saved line stays picked", reads("60 cm, about 10 s") && lit("Go") && !line.n); themes_end(); run(700); check("  on the map too", greens() > 300);
    tap(GO); picks(600); check("  sent once", line.n == 1 && line.points == 4 && !went.n); body.starting = false; screens_command("auto"); run(6000); themes_end(); run(200);
}
static int at_mm(int x, int y, int dx) { int u, v; view_px(view(280), x, y, &u, &v); return (84 + v) * 480 + 16 + u + dx; }        // the pixel of a place on the map
static int apart(int a, int b) { return gap(a % 480, a / 480, b % 480, b / 480); }
static bool drawn(int x, int y, int r, int back)    // something round there that can be seen against pixel `back`
{
    for (int k = at_mm(x, y, 0), v = -r; v <= r; v++) for (int u = -r; u <= r; u++) if (apart(k + 480 * v + u, back) >= READS) return true;
    return false;
}
void sim_send_themes(void)
{
    picking();
    for (int i = WEAR_FROM; i < WEARS; i++) {
        const char *n = wear(i);
        char f[80];
        bool own = i >= THEME_N;
#define OWN(what, ok) do { if (own) { snprintf(f, sizeof f, "  %s: %s", n, what); check(f, ok); } } while (0)
        reset(); dock(0); open_it(); seen("send", i);
        int desk_ = at_mm(300, 250, 0), a = at_mm(-100, 0, -12), edge = at_mm(300, 600, -2);
        OWN("the edge, from the desk and from beside it", apart(edge, desk_) >= READS && apart(edge, edge - 8) >= READS);
        OWN("an obstacle", apart(at_mm(300, -280, 0), desk_) >= READS);
        OWN("a start point and its letter", apart(a, desk_) >= READS && drawn(-100, 0, 7, a));
        OWN("the dock", drawn(-120, -500, 25, desk_)); OWN("she", drawn(0, 150, 20, desk_));
        tap_mm(300, 300, 0, 0); run(600); seen("send-spot", i); OWN("the goal, its middle", apart(at_mm(300, 300, -10), desk_) >= READS && apart(at_mm(300, 300, -10), at_mm(300, 300, 0)) >= READS);
        tap_mm(-120, -500, 0, 0); run(600); seen("send-to-dock", i); OWN("the dock as goal", drawn(-120, -500, 25, desk_));
        deaf = true; tap(GO); run(300); seen("send-refused", i); deaf = false;
        tap(8, 470); tap_mm(-100, 0, 0, 0); run(600); seen("send-to-a", i); int ring = apart(at_mm(-100, 0, 20), desk_), other = at_mm(100, 450, 0) - 12 * 480, chosen = at_mm(-100, 0, 12);
        bool same = view_alike(view_seen(TH.ok), view_seen(TH.muted)); snprintf(f, sizeof f, "  %s: the chosen start point has a ring, or a colour of its own", n); check(f, same ? ring >= READS - 14 : ring < 30 && pix(chosen % 480, chosen / 480) != pix(other % 480, other / 480));
        map[0].start[0] = (spot_t){390, 0, 0}; mapi.lost = true; st.rev++; run(900); tap(240, 262); run(600); seen("send-lost", i);
        lv_area_t on, off; OWN("the place that's picked", area("Dock", &on) && area("B", &off) && gap(on.x1 + 12, 332, off.x1 + 12, 332) >= READS); tap(40, 332); run(600); seen("send-nofit", i);
        reset(); map[0].n_rect = 0; map[0].n_line = 2; map[0].line[0] = (line_t){SHAPE_EDGE, 2, 0}; map[0].line[1] = (line_t){SHAPE_THING, 2, 2};
        static const int16_t P[4][2] = {{-150, 500}, {520, 500}, {-150, -500}, {520, -500}}; memcpy(map[0].pt, P, sizeof P);
        open_it(); seen("send-nodesk", i); int floor = at_mm(200, -60, 0);
        int thing = at_mm(470, -60, 0);
        OWN("lines drawn by hand: edge, obstacle", drawn(200, 500, 4, at_mm(200, 400, 0)) && drawn(200, -500, 4, at_mm(200, -400, 0)));
        OWN("what she learned: an obstacle, an edge", apart(thing, floor) >= READS && drawn(490, -60, 2, floor));
        desk(1, "Two"); desk(2, "Three"); map[1].starts = 0; st.lv++; run(300); tap(NAME); run(300); seen("send-list", i); OWN("  that is the list", reads("Maps")); tap(CROSS); run(200);
        strcpy(saved[0].name, "Square"); static const int16_t Q[3][2] = {{200, 0}, {200, 150}, {-50, 150}}; saved[0].n = 3; memcpy(saved[0].xy, Q, sizeof Q); st.lv++; run(300);
        tap(LEFT); run(300); seen("send-routes", i); OWN("  that are the routes", reads("Routes") && !reads("Go")); tap(240, 120); run(900); seen("send-route", i); OWN("  that is one on the map", reads("Go"));
    }
#undef OWN
    wear(-1); mapi = (map_info_t){0}; idle(); screens_command("auto"); run(2500); body = (body_t){0};
}
// ---- every redraw slow: a finger from before the page could be seen ----
static int came;                                    // when Go was there first
static void comes_back(int t)                       // her trip ends badly; one tap while the page is drawn for the first time
{
    if (t == 100) { body.state = ST_STOPPED; body.why = 5; mapi.nav = NAV_STOPPED; mapi.ver++; }
    if (came < 0 && reads("She stopped")) { came = t; pt.x = 350; pt.y = 424; }
    fingers = came >= 0 && t >= came + 5 && t < came + 65;
}
void sim_send_late(void)
{
    static const finger_at ROW4[] = {{0, 1, GO}, {60, 0, GO}, {120, 1, GO}, {180, 0, GO}}, SPOT_GO[] = {{0, 1, 216, 250}, {60, 0, 216, 250}, {500, 1, GO}, {560, 0, GO}};
    for (int i = 0; i < 8; i++) {
        int T = TS[i], n = 0, back = 0, row4 = 0, go_ = 0;
        char f[90];
        for (int ph = 0; ph < T; ph += 10) {
            n++;
            reset(); to_a(); moves(); came = -1; play(T, ph, NULL, 0, 3000, comes_back); back += came >= 0 && !starts && reads("Go");
            reset(); for (int k = 0; k < 4; k++) { snprintf(saved[k].name, sizeof saved[k].name, "Line %d", k); static const int16_t Q[3][2] = {{200, 0}, {200, 150}, {-50, 150}}; saved[k].n = 3; memcpy(saved[k].xy, Q, sizeof Q); }
            st.lv++; open_it(); tap(LEFT); run(500); play(T, ph, ROW4, 4, 3000, NULL); row4 += !starts && reads("60 cm, about 10 s") && lit("Go");
            reset(); open_it(); play(T, ph, SPOT_GO, 4, 1500, NULL); go_ += starts == 1 && went.n == 1;
        }
        snprintf(f, sizeof f, "  T %3d: a tap as Send her comes back: not on Go", T); check(f, back == n);
        snprintf(f, sizeof f, "  T %3d: a double tap on the fourth line: not on Go", T); check(f, row4 == n);
        if (T <= 110) { snprintf(f, sizeof f, "  T %3d: a spot, then Go: she goes", T); check(f, go_ == n); }
    }
    mapi = (map_info_t){0}; idle(); screens_command("auto"); run(2500); body = (body_t){0};
}
#undef heap_caps_malloc
#define heap_caps_malloc(n, c) NULL
#define SCREEN_SEND poor_screen
#define view view_                                  // (names of its own that are taken here)
#define row row_
#include "../main/screen_send.c"
