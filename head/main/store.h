// Small settings that survive a restart (NVS flash).
#pragma once
void store_init(void);                      // before the screens
void store_theme_load(void);                // theme_set() with the saved one, if any
void store_theme_save(const char *name);    // returns at once
void store_map_load(void);                  // before the link starts
void store_map_save(void);                  // slow (~0.5 s): from the map's own task
