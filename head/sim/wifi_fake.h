// What wifi.c needs from ESP-IDF, for wifi_test.c: the clock, timers, event loop and WiFi driver are pretend, time goes by hand.
// wifi.sh puts this in place of every ESP-IDF header, and her home networks below in place of the real ones.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIFI_NETWORKS { {"one", "secret-one"}, {"two", "secret-two"}, {"three", "secret-three"} }

typedef int esp_err_t, portMUX_TYPE;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define ESP_ERR_NO_MEM 0x101
#define ESP_ERR_INVALID_STATE 0x103
#define ESP_ERR_WIFI_MODE 0x3005
#define ESP_ERROR_CHECK(x) do { if ((x) != ESP_OK) { printf("FAIL she restarts: %s\n", #x); exit(1); } } while (0)
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
void say_log(char level, const char *tag, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
#define ESP_LOGI(t, ...) say_log('I', t, __VA_ARGS__)
#define ESP_LOGW(t, ...) say_log('W', t, __VA_ARGS__)
#define ESP_LOGE(t, ...) say_log('E', t, __VA_ARGS__)
uint32_t esp_random(void);
const char *esp_err_to_name(esp_err_t e);

// ---- timers
typedef struct fake_timer *esp_timer_handle_t;
typedef struct { void (*callback)(void *); void *arg; const char *name; } esp_timer_create_args_t;
int64_t esp_timer_get_time(void);
esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *t);
esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t us);
esp_err_t esp_timer_stop(esp_timer_handle_t t);

// ---- events
typedef const char *esp_event_base_t;
typedef void (*esp_event_handler_t)(void *, esp_event_base_t, int32_t, void *);
extern esp_event_base_t const WIFI_EVENT, IP_EVENT;
#define ESP_EVENT_ANY_ID (-1)
enum { WIFI_EVENT_STA_START = 2, WIFI_EVENT_STA_STOP, WIFI_EVENT_STA_CONNECTED, WIFI_EVENT_STA_DISCONNECTED,
       WIFI_EVENT_AP_START = 12, WIFI_EVENT_AP_STOP, WIFI_EVENT_AP_STACONNECTED, WIFI_EVENT_AP_STADISCONNECTED, WIFI_EVENT_MAX = 47 };
enum { IP_EVENT_STA_GOT_IP };
typedef struct { uint8_t reason; } wifi_event_sta_disconnected_t;
typedef struct { uint8_t mac[6], aid; } wifi_event_ap_staconnected_t, wifi_event_ap_stadisconnected_t;
typedef struct { uint8_t b[4]; } esp_ip4_addr_t;
typedef struct { struct { esp_ip4_addr_t ip; } ip_info; } ip_event_got_ip_t;
#define IPSTR "%d.%d.%d.%d"
#define IP2STR(a) (a)->b[0], (a)->b[1], (a)->b[2], (a)->b[3]
esp_err_t esp_event_loop_create_default(void);
esp_err_t esp_event_handler_register(esp_event_base_t base, int32_t id, esp_event_handler_t f, void *arg);
esp_err_t esp_event_post(esp_event_base_t base, int32_t id, const void *data, size_t n, uint32_t ticks);

// ---- network interfaces
typedef struct fake_netif esp_netif_t;
typedef struct { int which; } esp_netif_config_t;
#define ESP_NETIF_DEFAULT_WIFI_AP() {1}
esp_err_t esp_netif_init(void);
esp_netif_t *esp_netif_create_default_wifi_sta(void);
esp_err_t esp_netif_set_hostname(esp_netif_t *n, const char *name);
esp_netif_t *esp_netif_new(const esp_netif_config_t *c);
esp_err_t esp_netif_attach_wifi_ap(esp_netif_t *n);
esp_err_t esp_wifi_set_default_wifi_ap_handlers(void);
void esp_netif_destroy_default_wifi(void *n);

// ---- WiFi driver
typedef enum { WIFI_MODE_NULL, WIFI_MODE_STA, WIFI_MODE_AP, WIFI_MODE_APSTA } wifi_mode_t;
typedef enum { WIFI_IF_STA, WIFI_IF_AP } wifi_interface_t;
typedef enum { WIFI_PS_NONE, WIFI_PS_MIN_MODEM } wifi_ps_type_t;
enum { WIFI_ALL_CHANNEL_SCAN = 1 };
enum { WIFI_CONNECT_AP_BY_SIGNAL = 0 };
enum { WIFI_STORAGE_FLASH, WIFI_STORAGE_RAM };
enum { WIFI_AUTH_OPEN, WIFI_AUTH_WPA2_PSK = 3 };
enum { WIFI_CIPHER_TYPE_NONE, WIFI_CIPHER_TYPE_TKIP = 3, WIFI_CIPHER_TYPE_CCMP };
typedef union {
    struct { uint8_t ssid[32], password[64]; int scan_method, sort_method; struct { bool capable, required; } pmf_cfg; } sta;
    struct { uint8_t ssid[32], password[64], ssid_len, channel; int authmode; uint8_t ssid_hidden, max_connection; int pairwise_cipher; } ap;
} wifi_config_t;
typedef struct { int x; } wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() {0}
esp_err_t esp_wifi_init(const wifi_init_config_t *c);
esp_err_t esp_wifi_set_storage(int s);
esp_err_t esp_wifi_set_mode(wifi_mode_t m);
esp_err_t esp_wifi_set_config(wifi_interface_t i, wifi_config_t *c);
esp_err_t esp_wifi_start(void);
esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_connect(void);
esp_err_t esp_wifi_set_ps(wifi_ps_type_t t);

// ---- the task this runs in: its stack's room so far
unsigned uxTaskGetStackHighWaterMark(void *task);
