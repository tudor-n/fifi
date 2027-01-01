#!/bin/sh
# -> $1/chain.so: her real link.c, step.c, map.c, mapdef.c, and from net.c the phone's messages (h_ws), updates and restarts together, for tools/test_chain.py
set -e
cd "$(dirname "$0")"; B=${1:?where to}; M=../../main; mkdir -p "$B/inc/bsp" "$B/inc/freertos"
for h in lvgl bsp/esp-bsp esp_log esp_timer esp_heap_caps esp_rom_crc freertos/FreeRTOS freertos/queue freertos/semphr freertos/task; do echo '#include "chain_fake.h"' > "$B/inc/$h.h"; done
sed -n '/^\/\/ Only her own page may open the WebSocket/,/^void net_start/p' $M/net.c | sed '$d' > "$B/net_ws.inc"
sed -n '/^\/\/ ---- an update coming in/,/^\/\/ ---- signed requests/p' $M/net.c > "$B/net_leave.inc"
sed -n '/^static esp_err_t ota_take/,/^static esp_err_t h_face/p' $M/net.c | sed '$d' > "$B/net_ota.inc"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -fPIC -shared ${SAN:-} -I"$B/inc" -I"$B" -I. -I$M shim.c $M/link.c $M/step.c $M/map.c $M/mapdef.c -lm -o "$B/chain.so"
