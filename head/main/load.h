// What's in her. She can't feel it: she knows what she's told, on her screen, the phone page or by Appy.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define LOAD_MAX 8
#define PRESET_MAX 6
#define LOAD_NAME 49                        // 16 letters, 48 bytes, as a map's name
#define LOAD_JSON_MAX 6144
enum { BY_SCREEN, BY_PHONE, BY_APPY };
typedef struct { uint16_t id; char name[LOAD_NAME], kind[LOAD_NAME]; } thing_t;      // one of the two may be "". id: never 0, never used twice
typedef struct { thing_t thing[LOAD_MAX]; char preset[PRESET_MAX][LOAD_NAME]; uint8_t things, presets; } load_t;
// from any task, except start and tick
void load_start(void);                      // from flash, before the screens and the web server
load_t load_get(void);                      // a copy, 1.1 KB
unsigned load_rev(void);                    // another one after every change
bool load_put(const char *name, const char *kind, int by);      // false = full, both empty, or a bad name
bool load_take(uint16_t id, int by);        // false = it isn't in her (any more)
bool load_rename(uint16_t id, const char *name);                // "" = no name, if it has a kind
bool load_preset_add(const char *name);     // false = full, there already, or a bad name
bool load_preset_remove(const char *name);
const char *load_says(const thing_t *t);    // its name, else its kind
int load_json(char *out, int max);          // for the phone: {"things":[{"id":1,"name":"","kind":""}],"presets":[""]}
int load_appy(char *out, int max);          // for Appy, without the { }: "held":..,"carrying":[..],"changes":[..]
// {"in":["Cola"],"out":["hat"]} -> the answer's length, 0 = not that, and nothing has changed
int load_apply(const char *json, int n, char *out, int max);
void load_tick(void);                       // ~10 x a second from map_task, not while she moves: saves 1 s after the last change
