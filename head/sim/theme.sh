#!/bin/sh
# The themes (theme.c) on the PC: build into $1 (or a new temporary folder) and run
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B"
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -I../main theme_test.c ../main/theme.c -o "$B/theme_test"
"$B/theme_test"
