// Small settings that survive a restart (NVS flash).
#pragma once
#include "settings.h"
void store_init(void);                      // before the screens
void store_theme_load(void);                // theme_set() with the saved one, if any
void store_theme_save(const char *name);    // returns at once
void store_map_load(void);                  // before the link starts
void store_map_save(void);                  // slow (~0.5 s): from the map's own task
bool store_settings_load(settings_t *s);    // false = nothing saved, or damaged
void store_settings_save(settings_t s);     // slow (flash): only from map_task
