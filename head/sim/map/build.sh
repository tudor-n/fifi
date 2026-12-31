#!/bin/sh
# -> $1/map.so
set -e
cd "$(dirname "$0")"; B=${1:?where to}; mkdir -p "$B/inc/freertos"
echo '#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(n, s, c) calloc(n, s)' > "$B/inc/esp_heap_caps.h"
echo '#pragma once
#include <stdint.h>
int64_t esp_timer_get_time(void);' > "$B/inc/esp_timer.h"
echo '#pragma once' > "$B/inc/freertos/FreeRTOS.h"
echo '#pragma once
typedef void *SemaphoreHandle_t;
#define portMAX_DELAY 0
#define xSemaphoreCreateMutex() ((void *)1)
void locked(void);
void unlocked(void);
#define xSemaphoreTake(m, t) ((void)(m), locked())
#define xSemaphoreGive(m) ((void)(m), unlocked())' > "$B/inc/freertos/semphr.h"
gcc -O2 -g -Wall -Wextra -fPIC -shared ${SAN:-} -I"$B/inc" shim.c ../../main/map.c ../../main/mapdef.c -lm -o "$B/map.so"
