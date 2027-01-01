// What load.c needs of ESP-IDF, on the PC
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(n, s, c) calloc(n, s)
#define heap_caps_malloc(n, c) malloc(n)
#define heap_caps_free(p) free(p)
typedef int SemaphoreHandle_t;
#define portMAX_DELAY 0
#define xSemaphoreCreateMutex() 1
#define xSemaphoreTake(m, t) (void)(m)
#define xSemaphoreGive(m) (void)(m)
int64_t esp_timer_get_time(void);
uint32_t esp_random(void);
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len);
