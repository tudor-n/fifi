#!/bin/sh
# What's in her (load.c) on the PC: the list, its JSON and what Appy may send. ./load.sh [BUILD_DIR]
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc/freertos"
echo 'typedef int lv_obj_t;' > "$B/inc/lvgl.h"
for h in esp_heap_caps esp_random esp_rom_crc esp_timer freertos/FreeRTOS freertos/semphr; do echo '#include "load_fake.h"' > "$B/inc/$h.h"; done
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I"$B/inc" -I. -I../main load_test.c ../main/load.c ../main/mapview.c ../main/theme.c -lm -o "$B/load_test"
ASAN_OPTIONS=detect_leaks=0 "$B/load_test" "$B"
python3 - "$B" <<'P'
import json, sys
b = sys.argv[1]
d = json.load(open(b + "/full.json", encoding="utf-8")); a = json.load(open(b + "/appy.json", encoding="utf-8")); r = json.load(open(b + "/answer.json", encoding="utf-8"))
q = '"' * 16
assert [t["name"] for t in d["things"]] == [q] * 8 and [t["kind"] for t in d["things"]] == [q] * 8 and len({t["id"] for t in d["things"]}) == 8 and len(d["presets"]) == 6, d
assert a["carrying"] == [{"name": q, "kind": q}] * 8 and a["held"] == ", ".join([q] * 8) and len(a["changes"]) == 20 and a["changes"][0] == {"what": q, "in": True, "by": "phone", "ago_s": 0}, a
assert r == {"ok": False, "carrying": [{"name": 'șurub', "kind": ""}, {"name": '🍎', "kind": ""}, {"name": 'a"b\\c', "kind": ""}], "not_found": ['x"y'], "no_room": []}, r
print("ok   all of it is valid JSON")
P
