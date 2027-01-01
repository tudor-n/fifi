#!/bin/sh
# Her WebSocket (net.c, from ws_check to h_ws) on the PC with a pretend web server. ./ws.sh [BUILD_DIR]
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B"
sed -n '/^\/\/ Only her own page may open the WebSocket/,/^\/\/ mDNS sets itself/p' ../main/net.c | sed '$d' > "$B/net_ws.inc"
sed -n '/^static esp_err_t h_status/,/^static esp_err_t h_nonce/p' ../main/net.c | sed '$d' > "$B/net_status.inc"
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I"$B" -I../main ws_test.c -o "$B/ws_test"
"$B/ws_test"
