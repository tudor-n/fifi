// Tests of load.c: what's in her. load.sh builds and runs it
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "load_fake.h"
#include "load.h"
#include "store.h"

static int64_t us = 1000000;
int64_t esp_timer_get_time(void) { return us; }
uint32_t esp_random(void) { return 77; }
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *b, uint32_t n)
{
    for (c = ~c; n--; b++) { c ^= *b; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320 & -(c & 1)); }
    return ~c;
}
static uint8_t flash[4096]; static int flash_n, writes; static bool dead;
bool store_load_read(void *b, int n) { if (n != flash_n) return false; memcpy(b, flash, n); return true; }
bool store_load_save(const void *b, int n) { writes++; if (dead) return false; memcpy(flash, b, n); flash_n = n; return true; }

static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static void save(void) { us += 1100000; load_tick(); }
static void fresh(void) { flash_n = 0; load_start(); }
static char out[LOAD_JSON_MAX];
static int apply(const char *j) { return load_apply(j, strlen(j), out, sizeof out); }
static bool has(const char *s) { return strstr(out, s) != NULL; }
static bool is(const char *list)            // "Cola/Drink /Tool": every thing as name/kind
{
    static char s[2000]; int n = 0; s[0] = 0;
    load_t l = load_get();
    for (int i = 0; i < l.things; i++) n += sprintf(s + n, "%s%s/%s", i ? " " : "", l.thing[i].name, l.thing[i].kind);
    if (strcmp(s, list)) printf("     is: %s\n", s);
    return !strcmp(s, list);
}
static bool presets3(void) { load_t l = load_get(); return !l.things && l.presets == 3 && !strcmp(l.preset[0], "Drink") && !strcmp(l.preset[1], "Tool") && !strcmp(l.preset[2], "Snack"); }
static void put_file(const char *dir, const char *name, int n) { char f[300]; snprintf(f, 300, "%s/%s", dir, name); FILE *o = fopen(f, "wb"); fwrite(out, 1, n, o); fclose(o); }

int main(int argc, char **argv)
{
    fresh(); check("empty flash: nothing, three presets", presets3());
    save(); check("  nothing to save", writes == 0);
    unsigned v = load_rev();
    check("put in", load_put("Cola", "Drink", BY_SCREEN) && load_put("", "Tool", BY_SCREEN) && is("Cola/Drink /Tool"));
    check("  a new number each time", load_rev() == v + 2);
    load_tick(); check("  not saved at once", writes == 0);
    load_put("a", "", 0); load_put("b", "", 0); load_put("c", "", 0); us += 500000; load_tick(); save(); save();
    check("five changes: one write", writes == 1);
    load_t was = load_get(); load_start(); load_t now = load_get();
    check("restart: all there, same ids", is("Cola/Drink /Tool a/ b/ c/") && now.thing[1].id == was.thing[1].id);
    load_take(now.thing[4].id, 0); load_put("d", "", 0); check("  the last one's id isn't used again", load_get().thing[4].id > now.thing[4].id);
    dead = true; writes = 0; save(); dead = false; save(); check("a write that fails is tried again", writes == 2);
    flash[40] ^= 1; load_start(); check("a damaged byte: starts anew", presets3());
    fresh(); load_put("x", "", 0); save(); flash[0]++; load_start(); check("another version: starts anew", presets3());

    fresh(); for (int i = 0; i < 8; i++) load_put("", "Snack", BY_SCREEN);
    v = load_rev(); check("the ninth: full", !load_put("x", "", 0) && load_get().things == 8);
    uint16_t id = load_get().thing[3].id;
    fresh(); v = load_rev();
    check("refused: nothing, 17 letters, 49 bytes, broken, a line end", !load_put("", "", 0) && !load_put("12345678901234567", "", 0) &&
          !load_put("\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E\xF0\x9F\x8D\x8E", "", 0) &&
          !load_put("a\xC8", "", 0) && !load_put("a\nb", "", 0) && !load_put("  ", "", 0) && load_rev() == v);
    check("spaces round it go", load_put("  Cola ", "", 0) && is("Cola/"));
    check("presets: no second 'drink', no seventh", !load_preset_add("drink") && load_preset_add("A") && load_preset_add("B") && load_preset_add("C") && !load_preset_add("D") && load_get().presets == 6);
    check("  one that isn't there can't go", !load_preset_remove("Nope") && load_preset_remove("B") && load_get().presets == 5 && !strcmp(load_get().preset[4], "C"));
    fresh(); load_put("Cola", "Drink", 0); load_preset_remove("Drink"); check("  its things stay", is("Cola/Drink") && load_get().presets == 2);
    for (int i = 0; i < 2; i++) load_preset_remove(load_get().preset[0]);
    save(); load_start(); check("  none left is fine, also after a restart", load_get().presets == 0 && load_get().things == 1);

    fresh(); load_put("", "Drink", 0); id = load_get().thing[0].id; v = load_rev();
    check("name it", load_rename(id, "Cola") && is("Cola/Drink") && load_rev() == v + 1 && !strcmp(load_says(&(thing_t){.name = "Cola", .kind = "Drink"}), "Cola"));
    check("  and take the name off", load_rename(id, "") && is("/Drink") && !strcmp(load_says(&(thing_t){.kind = "Drink"}), "Drink"));
    load_put("hat", "", 0); check("  not if that's all it has", !load_rename(load_get().thing[1].id, "") && !load_rename(9999, "x"));
    check("take out twice: once", load_take(id, 0) && !load_take(id, 0) && is("hat/"));

    fresh(); for (int i = 0; i < 25; i++) { us += 10000000; load_put(i == 24 ? "last" : "x", "", BY_APPY); if (i < 24) load_take(load_get().thing[0].id, BY_PHONE); }
    us += 7000000; load_appy(out, sizeof out); int n = 0; for (char *p = out; (p = strstr(p, "ago_s")); p++) n++;
    check("20 changes kept, the newest first", n == 20 && has("\"changes\":[{\"what\":\"last\",\"in\":true,\"by\":\"appy\",\"ago_s\":7},{\"what\":\"x\",\"in\":false,\"by\":\"phone\",\"ago_s\":17}"));
    check("held", has("\"held\":\"last\"")); load_take(load_get().thing[0].id, 0); load_appy(out, sizeof out); check("  nothing: null", has("\"held\":null") && has("\"carrying\":[]"));

    fresh(); check("apply: a name, and a preset's name", apply("{\"in\":[\"Cola\",\"drink\"],\"out\":[]}") && is("Cola/ /Drink") && has("\"ok\":true"));
    check("  out: capitals don't matter", apply("{\"out\":[\"COLA\"]}") && is("/Drink"));
    fresh(); load_put("Suc de m\xC3\xA9re", "Drink", 0); check("  nor accents", apply("{\"out\":[\"suc de mere\"]}") && is(""));
    load_put("Cola", "Drink", 0); load_put("", "Drink", 0);
    check("  a kind: the one without a name first", apply("{\"out\":[\"drink\"]}") && is("Cola/Drink"));
    check("  then one with a name", apply("{\"out\":[\"drink\"]}") && is(""));
    load_put("", "Tool", 0); load_put("tool", "", 0); check("  a name before a kind", apply("{\"out\":[\"Tool\"]}") && is("/Tool"));
    check("  what isn't there", apply("{\"out\":[\"hat\",\"Tool\"]}") && is("") && has("\"not_found\":[\"hat\"]") && has("\"ok\":false"));
    fresh(); load_put("a", "", 0); for (int i = 0; i < 7; i++) load_put("z", "", 0);
    check("full: out goes first, the rest is named", apply("{\"in\":[\"x\",\"y\"],\"out\":[\"a\"]}") && is("z/ z/ z/ z/ z/ z/ z/ x/") && has("\"no_room\":[\"y\"]") && has("\"ok\":false"));
    fresh(); check("keys in any order, spaces, others skipped", apply(" { \"q\" : [ {\"in\":[\"no\"]} , -1.5e3, null ] , \"out\" : [ ] , \"in\" : [ \"a\" , \"b\" ] } ") && is("a/ b/"));
    fresh(); check("too long: cut, going in and out", apply("{\"in\":[\"the blue screwdriver\"]}") && is("the blue screwdr/") && apply("{\"out\":[\"the blue screwdriver\"]}") && is(""));
    fresh(); n = apply("{\"in\":[\"\\u0219urub\",\"\\ud83c\\udf4e\",\"a\\\"b\\\\c\"],\"out\":[\"x\\\"y\"]}");
    check("names as Python sends them", n && is("\xC8\x99urub/ \xF0\x9F\x8D\x8E/ a\"b\\c/")); put_file(argv[1], "answer.json", n);
    load_take(load_get().thing[0].id, 0); check("half an emoji is no reason to stop", apply("{\"in\":[\"a\\ud83c\"]}") && load_get().things == 3);

    fresh(); load_put("keep", "", 0); v = load_rev(); bool all = true;
    static const char *const NO[] = {"", "[]", "3", "{\"in\":\"x\"}", "{\"in\":[1]}", "{\"in\":[\"\"]}", "{\"in\":[\"x\"]} x", "{\"in\":[\"x\"],}", "{\"in\":[\"x\",]}", "{\"in\":[\"\\q\"]}", "{\"in\":[\"a\nb\"]}", "{\"in\":[\"a\xC8\"]}"};
    for (unsigned i = 0; i < sizeof NO / sizeof NO[0]; i++) if (apply(NO[i])) { printf("     taken: %s\n", NO[i]); all = false; }
    check("not what it should be: nothing happens", all && load_rev() == v && is("keep/"));
    const char *ok = "{\"in\":[\"\\u0219x\"],\"out\":[\"keep\"]}"; all = true;
    for (size_t i = 0; i < strlen(ok); i++) { char *c = malloc(i + 1); memcpy(c, ok, i); all &= !load_apply(c, i, out, sizeof out); free(c); }
    check("cut off anywhere: nothing happens", all && load_rev() == v);
    static char deep[1024]; memset(deep, '[', 1000); memcpy(deep, "{\"a\":", 5); check("a thousand brackets", !apply(deep));
    strcpy(deep, "{\"in\":["); for (int i = 0; i < 40; i++) strcat(deep, i ? ",\"x\"" : "\"x\""); strcat(deep, "]}"); check("40 things at once: no", !apply(deep) && load_rev() == v);

    fresh(); while (load_get().presets) load_preset_remove(load_get().preset[0]);
    for (int i = 0; i < 6; i++) { char p[17] = "\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\""; p[15] = 'a' + i; load_preset_add(p); }
    const char *q = "\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"";
    for (int i = 0; i < 20; i++) { load_put(q, q, BY_PHONE); if (i < 12) load_take(load_get().thing[0].id, BY_PHONE); }
    n = load_json(out, sizeof out); check("the longest list fits", n > 0 && n == (int)strlen(out)); put_file(argv[1], "full.json", n);
    n = snprintf(out, sizeof out, "{"); n += load_appy(out + n, sizeof out - n - 2); out[n++] = '}'; check("  and for Appy", n > 1000 && n < (int)sizeof out - 2); put_file(argv[1], "appy.json", n);
    return bad != 0;
}
