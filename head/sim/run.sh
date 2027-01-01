#!/bin/sh
# All the display's tests on the PC: the maps (shapes, flash records, the list, the picture, the WebSocket), the body link, then pictures + touch
# checks of its screens.  ./run.sh OUTDIR (build files: /tmp/fifi_sim or $SIM_BUILD)
# SIM_FLAGS=-DALL_PICTURES: every screen in all built-in and five hard own themes too (350 MB)
set -e
cd "$(dirname "$0")"; L=../managed_components/lvgl__lvgl; B=${SIM_BUILD:-/tmp/fifi_sim}; O=${1:?where to put the pictures}
mkdir -p "$B/inc" "$O"
for t in mapdef rec maps mapview ws theme themes wifi load appy; do sh ./$t.sh "$B/$t"; done      # each with fake headers of its own, so a folder of its own
cat > "$B/inc/lv_conf.h" <<E
#pragma once
#define LV_CONF_H
#define LV_COLOR_DEPTH 16
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_DEF_REFR_PERIOD 20
#define LV_USE_LOG 1
#define LV_LOG_PRINTF 1
#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0
#define LV_USE_QRCODE 1
E
echo '#pragma once
#include <stdint.h>
int64_t esp_timer_get_time(void);' > "$B/inc/esp_timer.h"
echo '#pragma once
#include <stdint.h>
uint32_t esp_random(void);' > "$B/inc/esp_random.h"
echo '#pragma once
#include <stdlib.h>
#include <string.h>
#define MALLOC_CAP_SPIRAM 0
static inline void *sim_malloc(size_t n) { void *p = malloc(n); return p ? memset(p, 0x11, n) : p; }      // as on her: whatever was there before
extern int sim_no_mem;                          /* sim_hotspot.c: 1 = the next allocations find nothing */
#define heap_caps_malloc(n, c) (sim_no_mem ? NULL : sim_malloc(n))
#define heap_caps_calloc(n, s, c) calloc(n, s)
#define heap_caps_free(p) free(p)
#define heap_caps_get_free_size(c) 58000' > "$B/inc/esp_heap_caps.h"
mkdir -p "$B/inc/freertos"
echo '#pragma once
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)' > "$B/inc/freertos/FreeRTOS.h"
echo '#pragma once
typedef int SemaphoreHandle_t;
#define portMAX_DELAY 0
#define xSemaphoreCreateMutex() 1
#define xSemaphoreTake(m, t) (void)(m)
#define xSemaphoreGive(m) (void)(m)' > "$B/inc/freertos/semphr.h"
echo '#pragma once
#define ESP_LOGI(...) (void)TAG
#define ESP_LOGW(...) (void)TAG
#define ESP_LOGE(...) (void)TAG' > "$B/inc/esp_log.h"
echo '#pragma once
#include <stdint.h>
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len);' > "$B/inc/esp_rom_crc.h"
echo '#pragma once
typedef struct { char version[32]; } esp_app_desc_t;
static inline const esp_app_desc_t *esp_app_get_description(void) { static const esp_app_desc_t d = {"fi2.5.7"}; return &d; }
#define esp_app_get_elf_sha256(b, n) snprintf(b, n, "a1b2c3d4")' > "$B/inc/esp_app_desc.h"
# the body link alone: the real link.c, its ESP-IDF headers empty (link_test.c has what they'd give)
mkdir -p "$B/link/bsp" "$B/link/freertos"
for h in bsp/esp-bsp esp_log esp_timer esp_rom_crc freertos/FreeRTOS freertos/queue freertos/semphr freertos/task; do : > "$B/link/$h.h"; done
gcc -O1 -g -fsanitize=address,undefined -Wall -Wno-unused-parameter -I"$B/link" link_test.c -o "$B/link_test"
"$B/link_test"
F="-O1 -g -fsanitize=address,undefined -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I$B/inc -I$L"
find $L/src -name '*.c' | xargs -P 12 -I{} sh -c 'o='"$B"'/o_$(echo {} | tr / _).o; [ -f $o ] || gcc -O1 -w -DLV_CONF_INCLUDE_SIMPLE -I'"$B/inc"' -I'"$L"' -c {} -o $o'
gcc $F $SIM_FLAGS -Wl,--wrap=view_draw -Wall -Wno-unused-parameter sim.c sim_drive.c sim_send.c sim_hotspot.c sim_load.c ../main/battery.c ../main/face.c ../main/theme.c ../main/themes.c ../main/screens.c ../main/screen_drive.c ../main/screen_send.c ../main/screen_hotspot.c ../main/screen_load.c ../main/load.c ../main/mapdef.c ../main/mapview.c ../main/settings.c ../main/fonts/*.c "$B"/*.o -lm -lpthread -o "$B/sim"
"$B/sim" "$O"
