#!/bin/sh
# Her own themes (themes.c, with the real theme.c, rec.c, store.c and mapdef.c's rule for names) on the PC against a fake flash.
# ./themes.sh [BUILD_DIR]. They are one library: loading it again is a restart.
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc/freertos"
for h in lvgl esp_log esp_timer nvs nvs_flash esp_heap_caps freertos/FreeRTOS freertos/semphr; do echo '#include "maps_fake.h"' > "$B/inc/$h.h"; done
echo '#include "fake_flash.h"' > "$B/inc/esp_rom_crc.h"
echo '#include "fake_flash.h"
esp_err_t t_read(const esp_partition_t *p, size_t off, void *dst, size_t n);
esp_err_t t_write(const esp_partition_t *p, size_t off, const void *src, size_t n);
esp_err_t t_erase(const esp_partition_t *p, size_t off, size_t n);
#define esp_partition_read t_read
#define esp_partition_write t_write
#define esp_partition_erase_range t_erase' > "$B/inc/esp_partition.h"
M=../main; F="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I$B/inc -I. -I$M"
gcc $F -fPIC -shared $M/themes.c $M/theme.c $M/mapdef.c $M/rec.c $M/store.c -lm -o "$B/her.so"
gcc $F -rdynamic themes_test.c -ldl -o "$B/themes_test"
ASAN_OPTIONS=detect_leaks=0 "$B/themes_test" "$B"            # a restart leaves its memory behind
python3 -c 'import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8")); t = d["themes"]
assert [q["i"] for q in t] == list(range(8)) and all(len(q["n"]) == 16 and len(q["c"]) == 36 for q in t) and d["cur"] == "own7", d
print("ok   the list is valid JSON")' "$B/list.json"
