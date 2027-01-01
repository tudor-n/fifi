#!/bin/sh
# What Appy may ask her (appy.c, with the real load.c) on the PC with a pretend web server. ./appy.sh [BUILD_DIR]
set -e
cd "$(dirname "$0")"; B=${1:-$(mktemp -d)}; mkdir -p "$B/inc/freertos"
echo 'typedef int lv_obj_t;' > "$B/inc/lvgl.h"
echo '#define ESP_LOGI(...) (void)TAG
#define ESP_LOGW(...) (void)TAG' > "$B/inc/esp_log.h"
for h in esp_heap_caps esp_random esp_rom_crc esp_timer freertos/FreeRTOS freertos/semphr; do echo '#include "load_fake.h"' > "$B/inc/$h.h"; done
cat > "$B/inc/esp_http_server.h" <<'H'
#pragma once
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define ESP_ERROR_CHECK(x) do { if (x) abort(); } while (0)
#define HTTPD_SOCK_ERR_TIMEOUT (-3)
enum { HTTP_GET = 1, HTTP_POST = 3 };
typedef struct { const char *uri; size_t content_len; const char *body, *origin; size_t at; long cut; int sock; } httpd_req_t;
typedef struct { const char *uri; int method; esp_err_t (*handler)(httpd_req_t *); void *user_ctx; } httpd_uri_t;
typedef int httpd_handle_t;
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u);
size_t httpd_req_get_hdr_value_len(httpd_req_t *r, const char *k);
int httpd_req_recv(httpd_req_t *r, char *b, size_t n);
int httpd_req_to_sockfd(httpd_req_t *r);
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s);
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *s);
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *k, const char *v);
esp_err_t httpd_resp_send(httpd_req_t *r, const char *b, int n);
H
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-unused-parameter -I"$B/inc" -I. -I../main appy_test.c ../main/appy.c ../main/load.c ../main/mapview.c ../main/theme.c -lm -o "$B/appy_test"
ASAN_OPTIONS=detect_leaks=0 "$B/appy_test" "$B"
python3 - "$B" <<'P'
import json, sys
s = json.load(open(sys.argv[1] + "/state.json", encoding="utf-8"))
need = "live awake limp arm page_open busy moving held voice_mode appy_mode seq carrying changes battery_pct docked".split()
assert all(k in s for k in need), set(need) - set(s)
assert s["live"] is False and s["arm"] == "up" and s["held"] == "Cola, Tool" and s["carrying"] == [{"name": "Cola", "kind": "Drink"}, {"name": "", "kind": "Tool"}] and s["changes"][0]["by"] == "phone", s
json.load(open(sys.argv[1] + "/full.json", encoding="utf-8"))
print("ok   her state is valid JSON with every key of docs/APPY_LINK.md")
P
