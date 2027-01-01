// Small settings that survive a restart (NVS flash).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "settings.h"
void store_init(void);                      // before the screens
bool store_theme_load(char id[16]);         // the theme in use (themes.c). false = none saved
bool store_theme_save(const char *id);      // slow (flash): only from map_task
int store_map_nr(void);                     // the map she's on, -1 = none saved
bool store_map_nr_save(int i);              // slow (flash): only from map_task
int store_old_map(uint8_t *out, int max);   // the older firmware's map: its length, 0 = none, or damaged, -1 = can't be read now. Read only
bool store_settings_load(settings_t *s);    // false = nothing saved, or damaged
void store_settings_save(settings_t s);     // slow (flash): only from map_task
bool store_spot_load(char pass[11]);        // the password of her own network, false = none yet
bool store_spot_save(const char *pass);     // slow (flash): only from map_task
// ---- what's in her: load.c knows what it means ----
bool store_load_read(void *b, int n);        // false = none, or another size
bool store_load_save(const void *b, int n);  // slow (flash): only from map_task
