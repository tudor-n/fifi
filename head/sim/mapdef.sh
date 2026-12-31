#!/bin/sh
# One map's shapes (mapdef.c) on the PC. ./mapdef.sh [BUILD_DIR]
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc"
echo '#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(n, s, c) calloc(n, s)' > "$B/inc/esp_heap_caps.h"
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -I"$B/inc" -I../main mapdef_test.c ../main/mapdef.c -lm -o "$B/mapdef_test"
"$B/mapdef_test"
