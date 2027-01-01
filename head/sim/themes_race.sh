#!/bin/sh
# By hand, run.sh doesn't call it: her themes with real threads under ThreadSanitizer. ./themes_race.sh [BUILD_DIR]. Any race = exit 66
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc/freertos"
for h in lvgl esp_log esp_timer nvs nvs_flash esp_heap_caps freertos/FreeRTOS freertos/semphr; do echo '#include "maps_fake.h"' > "$B/inc/$h.h"; done
for h in esp_partition esp_rom_crc; do echo '#include "fake_flash.h"' > "$B/inc/$h.h"; done
M=../main
gcc -O1 -g -fsanitize=thread -Wall -Wextra -Wno-unused-parameter -I"$B/inc" -I. -I$M themes_race.c $M/themes.c $M/theme.c $M/mapdef.c $M/rec.c $M/store.c -lm -lpthread -o "$B/themes_race"
setarch -R "$B/themes_race"             # (-R: its memory layout doesn't get along with random addresses)
