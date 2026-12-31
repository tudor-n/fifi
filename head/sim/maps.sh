#!/bin/sh
# Her list of maps (maps.c, with the real map.c, mapdef.c, rec.c, store.c) on the PC against a fake flash. ./maps.sh [BUILD_DIR]
# The five are one library: loading it again is a restart.
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc/freertos"
for h in lvgl esp_log esp_timer esp_random nvs nvs_flash esp_heap_caps freertos/FreeRTOS freertos/semphr freertos/task; do echo '#include "maps_fake.h"' > "$B/inc/$h.h"; done
echo '#include "fake_flash.h"' > "$B/inc/esp_rom_crc.h"
echo '#include "fake_flash.h"
#include "maps_fake.h"
esp_err_t t_read(const esp_partition_t *p, size_t off, void *dst, size_t n);
esp_err_t t_write(const esp_partition_t *p, size_t off, const void *src, size_t n);
esp_err_t t_erase(const esp_partition_t *p, size_t off, size_t n);
#define esp_partition_read t_read
#define esp_partition_write t_write
#define esp_partition_erase_range t_erase' > "$B/inc/esp_partition.h"
sh ./again.sh "$B/again"                                      # her side of web/mapdef_test.mjs
M=../main; F="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I$B/inc -I. -I$M"
gcc $F -fPIC -shared $M/maps.c $M/map.c $M/mapdef.c $M/rec.c $M/store.c -lm -o "$B/her.so"
gcc $F -rdynamic maps_test.c -ldl -lm -o "$B/maps_test"
ASAN_OPTIONS=detect_leaks=0 "$B/maps_test" "$B"            # it counts what isn't freed itself
python3 -c 'import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8")); m = d["maps"]
assert [q["i"] for q in m] == list(range(10)) and all(len(q["n"].encode()) == 48 for q in m) and d["sh"] == [80, 59, 59], d
print("ok   the list is valid JSON")' "$B/list.json"
