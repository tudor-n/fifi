// Her volume, brightness and sleep: set on her screen or a phone, kept in flash.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint8_t volume, light, sleep; } settings_t;      // percent, percent, 1 = she sleeps when left alone
void settings_load(void);                   // from flash, else 100 / 100 / on
settings_t settings_get(void);
void settings_volume(int percent, bool say);        // 0-100; say = let her say "fifi" at it
void settings_light(int percent);                   // 10-100
void settings_sleep(bool on);
void settings_tick(void);                           // ~10 x a second from map_task: saves 1 s after the last change
