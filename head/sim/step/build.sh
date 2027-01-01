#!/bin/sh
# -> $1/step.so
set -e
cd "$(dirname "$0")"; B=${1:?where to}; mkdir -p "$B/inc/freertos"
echo '#pragma once
#include <stdint.h>
int64_t esp_timer_get_time(void);' > "$B/inc/esp_timer.h"
echo '#pragma once
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
void locked(void);
void unlocked(void);
#define portENTER_CRITICAL(m) ((void)(m), locked())
#define portEXIT_CRITICAL(m) ((void)(m), unlocked())' > "$B/inc/freertos/FreeRTOS.h"
echo '#pragma once' > "$B/inc/lvgl.h"
echo 'typedef void lv_indev_t;' >> "$B/inc/lvgl.h"
gcc -O2 -g -Wall -Wextra -fPIC -shared ${SAN:-} -I"$B/inc" shim.c ../../main/step.c -lm -o "$B/step.so"
