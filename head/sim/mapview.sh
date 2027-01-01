#!/bin/sh
# Her map as a picture, and names and lines for her screen (mapview.c), on the PC. ./mapview.sh [BUILD_DIR]
# desk.ppm in there is a picture to look at.
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc"
echo 'typedef int lv_obj_t;' > "$B/inc/lvgl.h"          # face.h: only its colours are used
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -I"$B/inc" -I../main mapview_test.c ../main/mapview.c ../main/theme.c -lm -o "$B/mapview_test"
"$B/mapview_test" "$B"
