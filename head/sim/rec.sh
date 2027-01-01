#!/bin/sh
# rec.c on the PC against a fake flash: build into $1 (or a new temporary folder) and run
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc"
for h in esp_partition esp_rom_crc; do echo '#include "fake_flash.h"' > "$B/inc/$h.h"; done
gcc -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-parameter -I"$B/inc" -I. -I../main rec_test.c rec_before.c ../main/rec.c -o "$B/rec_test"
"$B/rec_test"
