#!/bin/sh
# -> $1/her: her real h_ws (net.c), maps.c, map.c, mapdef.c, themes.c, theme.c, rec.c, load.c and store.c as one program. web/bridge_test.mjs starts it
set -e
cd "$(dirname "$0")"; B=${1:?where to build}; M=../../main; mkdir -p "$B/inc/freertos"
for h in lvgl esp_log esp_timer esp_random nvs nvs_flash esp_heap_caps freertos/FreeRTOS freertos/semphr freertos/task; do echo '#include "maps_fake.h"' > "$B/inc/$h.h"; done
for h in esp_partition esp_rom_crc; do echo '#include "fake_flash.h"' > "$B/inc/$h.h"; done
sed -n '/^\/\/ Only her own page may open the WebSocket/,/^void net_start/p' $M/net.c | sed '$d' > "$B/net_ws.inc"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -I"$B/inc" -I"$B" -I.. -I$M -DREAL_BLOB her.c $M/maps.c $M/map.c $M/mapdef.c $M/themes.c $M/theme.c $M/rec.c $M/store.c $M/load.c $M/mapview.c -lm -o "$B/her"
