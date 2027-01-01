#!/bin/sh
# Builds mapdef_again, her side of web/mapdef_test.mjs, into $1. maps.sh and that test both call this.
set -e
cd "$(dirname "$0")"; B=${1:?where to build}; mkdir -p "$B/inc"
echo '#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(n, s, c) calloc(n, s)' > "$B/inc/esp_heap_caps.h"
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -I"$B/inc" -I../main mapdef_again.c ../main/mapdef.c -lm -o "$B/mapdef_again"
