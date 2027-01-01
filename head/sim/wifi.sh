#!/bin/sh
# Home WiFi or her own network (wifi.c) on the PC with a pretend WiFi. ./wifi.sh [BUILD_DIR]
# TODAY=<commit> ./wifi.sh: what net.c of that commit did before wifi.c, for wifi_today.txt (made from 5dd12b7)
# Then update_test.c: when net.c says an update is coming in (the switch is off meanwhile).
# wifi.c is copied next to a made-up secrets.h and ../main is on no path: the real one can't get in.
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; rm -rf "$B/wifi"; mkdir -p "$B/wifi"; B=$B/wifi
for h in esp_err esp_event esp_log esp_netif esp_random esp_timer esp_wifi secrets; do echo '#include "wifi_fake.h"' > "$B/$h.h"; done
mkdir "$B/freertos"; for h in FreeRTOS task; do echo '#include "wifi_fake.h"' > "$B/freertos/$h.h"; done
cp wifi_fake.h wifi_test.c wifi_today.txt "$B" 2>/dev/null || [ -n "$TODAY" ]
CC="gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I$B"
if [ -n "$TODAY" ]; then
    git show "$TODAY:head/main/net.c" > "$B/net_then.c"
    { echo '#include "wifi_fake.h"'; echo 'static const char *TAG = "net";'
      sed -n '/^static const struct { const char \*ssid/,/^#define N_NETS/p; /^\/\/ ---- WiFi: keeps/,/^static void calm/p' "$B/net_then.c"
      echo 'void wifi_start(void)'; echo '{'
      sed -n '/^void net_start/,$p' "$B/net_then.c" | sed -n '/esp_netif_init/,/esp_wifi_start/p'
      echo '}'; echo 'const char *ip_then(void) { return ip; }'; echo 'esp_timer_handle_t *calm_then(void) { return &calm_t; }'
    } > "$B/wifi_then.c"
    $CC -Wno-unused-function -DTODAY "$B/wifi_test.c" "$B/wifi_then.c" -o "$B/wifi_test"
else
    cp ../main/wifi.c ../main/wifi.h ../main/net.h ../main/store.h ../main/settings.h "$B"
    $CC "$B/wifi_test.c" "$B/wifi.c" -o "$B/wifi_test"
fi
[ -n "$TODAY" ] || { sed -n '/^static bool ota_in/,/^bool net_updating/p; /^static esp_err_t ota_take/,/^static esp_err_t h_confirm/p; /^static esp_err_t h_enter/,/^static esp_err_t h_face/p; /^static esp_err_t h_body/,/^}/p' ../main/net.c |
    sed '/^static esp_err_t h_confirm/d; /^static esp_err_t h_face/d' > "$B/net_update.inc"
    $CC update_test.c -o "$B/update_test"; }
cd "$B" && ./wifi_test && { [ -n "$TODAY" ] || ./update_test; }
