// Tests of the "In me" screen (screen_load.c, with the real load.c), two fingers held on her face, and the Status row.
#include <stdio.h>
#include <string.h>
#include "../main/face.h"
#include "../main/load.h"
#include "../main/screens.h"
#include "../main/sheets.h"
#include "../main/store.h"
#include "../main/themes.h"
#include "sim.h"

bool store_load_read(void *b, int n) { return false; }
bool store_load_save(const void *b, int n) { return true; }
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *b, uint32_t n) { return 0; }

static bool up(void) { return find(lv_screen_active(), "In me"); }
static void two(int ms) { pt = (lv_point_t){200, 240}; fingers = 2; run(ms); fingers = 0; run(600); }
static void idle(void) { screens_command("auto"); body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000, .mood = 255}; mapi.nav = 0; fingers = 0; run(2500); cmds = 0; }
static void empty(void) { while (load_get().things) load_take(load_get().thing[0].id, BY_PHONE); while (load_get().presets > 3) load_preset_remove(load_get().preset[3]); }
#define THING(i) 126 + 228 * ((i) % 2), 132 + 76 * ((i) / 2)
#define PRESET(i, n) 16 + (448 + 8) / (n) * (i) + 40, 440
#define CROSS 428, 52
static bool inside(lv_obj_t *l, int x1, int x2) { lv_area_t a; if (!l) return false; lv_obj_get_coords(l, &a); return a.x1 >= x1 && a.x2 <= x2; }
static lv_obj_t *ends(lv_obj_t *o, const char *end)         // the first label that ends in it
{
    if (lv_obj_check_type(o, &lv_label_class)) { const char *s = lv_label_get_text(o); size_t n = strlen(s), k = strlen(end); if (n > k && !strcmp(s + n - k, end)) return o; }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) { lv_obj_t *f = ends(lv_obj_get_child(o, i), end); if (f) return f; }
    return NULL;
}

void sim_load(void)
{
    load_start(); idle();
    two(900); check("two fingers for 0.9 s: nothing", !up()); run(600); check("  no tap passed on", sent(CMD_TAP) == 0 && face_now() == FACE_IDLE);
    pt = (lv_point_t){200, 240}; fingers = 2; run(1200); check("two fingers for 1 s: open, still held", up());
    check("  her body is told all along", sent(CMD_TOUCH) >= 3); int t = sent(CMD_TOUCH); fingers = 0; run(600);
    check("  also as they lift, and nothing else happens", up() && sent(CMD_TOUCH) == t + 1 && sent(CMD_TAP) == 0 && !load_get().things); shot("load-empty");
    tap(CROSS); run(300); check("the cross closes it", !up() && face_now() == FACE_IDLE); idle();

    fingers = 1; run(300); fingers = 2; run(400); fingers = 1; run(200); fingers = 0; run(900); check("one by one, too short: no tap, no emote", !up() && sent(CMD_TAP) == 0); idle();
    fingers = 1; run(300); fingers = 2; run(1100); check("the second one later: opens", up()); fingers = 0; idle();
    pt = (lv_point_t){240, 400}; fingers = 2; run(60); pt.y = 200; run(200); fingers = 0; run(600); check("two fingers swiped up: not the status", face_now() == FACE_IDLE); idle();
    fingers = 2; run(300); fingers = 3; run(2200); check("three fingers: debug", find(lv_screen_active(), "debug") && !up()); fingers = 0; idle();
    fingers = 3; run(1000); fingers = 2; run(1500); check("  let go of too early: nothing", !up() && face_now() == FACE_IDLE); fingers = 0; idle();

    body.state = ST_ROUTE; body.speed = 100; run(300); cmds = 0; fingers = 2; run(300); check("while she moves it stops her", sent(CMD_PAUSE) == 1); body.state = ST_STOPPED; body.speed = 0; run(1500); check("  and opens nothing", !up()); fingers = 0; idle();
    mapi.nav = NAV_GOING; fingers = 2; run(1500); check("while she plans a way: stops that", !up() && sent(CMD_STOP) == 1); fingers = 0; idle();
    body.state = ST_LOWBATT; run(300); two(1500); check("low battery: no", !up()); idle();
    settings_t s = settings_get(); settings_sleep(true); settings_wait(1); run(65000); bool slept = face_now() == FACE_ASLEEP; two(1500); check("asleep: that only wakes her", slept && !up() && face_now() == FACE_IDLE); settings_sleep(s.sleep); settings_wait(s.wait); idle();
    body = (body_t){0}; run(300); two(1100); check("her body offline: opens all the same", up()); idle();

    two(1100); tap(PRESET(0, 3)); tap(PRESET(0, 3)); run(300); check("Drink twice: two in her", load_get().things == 2 && !strcmp(load_get().thing[1].kind, "Drink") && find(lv_screen_active(), "Drink"));
    uint16_t second = load_get().thing[1].id; tap(THING(0)); run(300); check("a tap on the first: out, the other stays", load_get().things == 1 && load_get().thing[0].id == second);
    load_put("A", "", BY_PHONE); load_put("B", "", BY_PHONE); run(900); tap(THING(0)); tap(THING(0)); run(300); check("a double tap takes out one", load_get().things == 2);
    run(300); tap(THING(0)); run(600); check("  a later tap the next one", load_get().things == 1 && !strcmp(load_get().thing[0].name, "B"));
    load_put("C", "", BY_PHONE); run(900); load_take(load_get().thing[0].id, BY_PHONE); run(150); tap(THING(0)); run(300); check("another one came there a moment before the finger: nothing", load_get().things == 1);
    run(600); tap(THING(0)); run(600); load_put("", "Drink", BY_PHONE); second = load_get().thing[0].id; run(600);
    load_rename(second, "Cola"); load_put("Surubelnita mare", "Tool", BY_PHONE); load_put("m\xC4\x83r", "", BY_APPY); run(500);
    check("changed elsewhere: shown", find(lv_screen_active(), "Cola") && find(lv_screen_active(), "mar")); shot("load-three");
    pt = (lv_point_t){THING(0)}; fingers = 1; run(60); load_take(second, BY_PHONE); run(200); fingers = 0; run(300);
    check("gone on a phone under the finger: no other one goes", load_get().things == 2);
    pt = (lv_point_t){THING(0)}; fingers = 1; run(60); pt = (lv_point_t){THING(1)}; run(60); fingers = 0; run(300); check("slid onto another one: nothing", load_get().things == 2);
    while (load_get().things < 8) tap(PRESET(2, 3));
    tap(PRESET(1, 3)); run(200); check("full: says so", load_get().things == 8 && find(lv_screen_active(), "She's full. Take something out first")); shot("load-full");
    run(4000); check("  for a while", !find(lv_screen_active(), "She's full. Take something out first")); tap(THING(7)); run(300); check("  the last one can go", load_get().things == 7);
    load_preset_add("Charger"); run(300); check("four presets: all four", find(lv_screen_active(), "Charger") && !find(lv_screen_active(), "More"));
    load_preset_add("WWWWWWWWWWWWWWWW"); load_preset_add("Last"); run(300); check("six: three and More", find(lv_screen_active(), "More") && !find(lv_screen_active(), "Charger")); shot("load-six");
    tap(PRESET(3, 4)); run(300); check("  More: the others", find(lv_screen_active(), "Charger") && find(lv_screen_active(), "Last")); shot("load-six-more");
    tap(PRESET(0, 4)); run(300); check("  and it's that one that goes in", !strcmp(load_get().thing[7].kind, "Charger")); tap(PRESET(3, 4)); run(300); check("  More: back", !find(lv_screen_active(), "Last") && find(lv_screen_active(), "Drink"));
    while (load_get().presets) load_preset_remove(load_get().preset[0]);
    run(300); tap(PRESET(1, 3)); check("no presets: no row", up() && load_get().things == 8);
    run(25000); tap(240, 60); run(20000); check("touched: stays", up()); run(12000); check("left alone for 30 s: closed", !up()); idle();
    two(1100); mapi.nav = NAV_GOING; run(200); check("she plans a way: closed", !up()); idle(); two(1100); body.state = ST_DRIVE; body.speed = 80; run(200); check("she sets off: closed", !up()); idle();

    load_start(); screens_command("status"); run(900); check("status: nothing in her", find(lv_screen_active(), "Carrying") && find(lv_screen_active(), "Nothing"));
    load_put("Cola", "Drink", BY_APPY); load_put("", "Tool", BY_APPY); run(600); check("  two things", find(lv_screen_active(), "Cola, Tool")); shot("status-carrying");
    for (int i = 0; i < 6; i++) load_put("WWWWWWWWWWWWWWWW", "", BY_APPY);
    run(600); check("  many: cut, inside the card", inside(ends(lv_screen_active(), "..."), 130, 440)); shot("status-carrying-many"); idle();

    empty(); load_put("Cola", "Drink", 0); load_put("Screwdriver", "Tool", 0); load_put("", "Snack", 0);
    static const char *const N[] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    for (int i = 0; i < 5; i++) { char f[40]; snprintf(f, 40, "theme %s", N[i]); screens_command(f); screens_command("load"); run(900); snprintf(f, 40, "load-%s", N[i]); shot(f); }
    check("from the PC: load", up()); screens_command("theme appy"); empty(); load_start(); idle(); body = (body_t){0}; run(500);
}

// every theme, and a phone that picks colours while it's open
void sim_load_themes(void)
{
    idle(); empty(); load_put("Cola", "Drink", 0); load_put("Tape", "", 0); two(1100); run(500);
    pt = (lv_point_t){THING(0)}; fingers = 1; for (int i = 0; i < 5; i++) { pick_colours(); run(60); } fingers = 0; run(100);
    check("a phone picks colours under the finger: it still takes that one out", up() && TH.own && load_get().things == 1 && !strcmp(load_get().thing[0].name, "Tape"));
    while (load_get().things < 8) load_put("", "Drink", 0);
    load_preset_add("Charger"); load_preset_add("Last"); run(600); tap(PRESET(3, 4)); run(300); tap(PRESET(0, 4)); run(100); pick_colours(); run(100);
    check("  the page of presets and what she says stay", find(lv_screen_active(), "Last") && find(lv_screen_active(), "She's full. Take something out first"));
    run(4000); check("  that for a while only", !find(lv_screen_active(), "She's full. Take something out first")); themes_end(); idle();
    for (int i = WEAR_FROM; i < WEARS; i++) {
        wear(i); empty(); load_start(); while (load_get().things) load_take(load_get().thing[0].id, 0);
        two(1100); run(600); seen("load-empty", i);
        load_put("Cola", "Drink", 0); load_put("", "Tool", 0); run(600); seen("load-two", i);
        screens_command("status"); run(900); seen("status-carrying", i); idle();
        while (load_get().things < 8) load_put("Tape", "Tool", 0);
        load_preset_add("Charger"); load_preset_add("Last"); two(1100); tap(PRESET(0, 4)); run(300); seen("load-full", i); idle();
    }
    wear(-1); empty(); while (load_get().things) load_take(load_get().thing[0].id, 0);
    idle(); body = (body_t){0}; run(500);
}
