// Small settings that survive a restart (NVS flash).
#pragma once
void store_init(void);                      // before the screens
void store_theme_load(void);                // theme_set() with the saved one, if any
void store_theme_save(const char *name);    // returns at once
