// What maps.c, map.c, themes.c and store.c need from ESP-IDF, played by maps_test.c and themes_test.c
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef int lv_obj_t, portMUX_TYPE;
int64_t esp_timer_get_time(void);
uint32_t esp_random(void);
static inline void t_log(const char *tag, const char *fmt, ...) { (void)tag; (void)fmt; }
#define ESP_LOGI t_log
#define ESP_LOGW t_log
#define ESP_LOGE t_log
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define portMAX_DELAY 0
typedef void *SemaphoreHandle_t;
SemaphoreHandle_t t_mutex(void);
void t_lock(SemaphoreHandle_t m), t_unlock(SemaphoreHandle_t m);
#define xSemaphoreCreateMutex() t_mutex()
#define xSemaphoreTake(m, t) t_lock(m)
#define xSemaphoreGive(m) t_unlock(m)

// memory: counted, and gone with a restart
#define MALLOC_CAP_SPIRAM 0
void *t_alloc(size_t n);
void t_free(void *p);
static inline void *t_malloc(size_t n) { void *p = t_alloc(n); return p ? memset(p, 0x11, n) : p; }      // as on her: whatever was there before
#define heap_caps_malloc(n, c) t_malloc(n)
#define heap_caps_calloc(n, s, c) t_alloc((size_t)(n) * (s))
#define heap_caps_free(p) t_free(p)
#define free(p) t_free(p)

typedef int esp_err_t, nvs_handle_t;
#define ESP_ERR_NVS_NO_FREE_PAGES 1
#define ESP_ERR_NVS_NEW_VERSION_FOUND 2
#define NVS_READONLY 0
#define NVS_READWRITE 1
static inline esp_err_t nvs_flash_init(void) { return 0; }
#define nvs_flash_erase() (void)0
#define nvs_open(name, mode, h) (*(h) = 1, 0)
#define nvs_close(h) (void)(h)
esp_err_t nvs_get_str(nvs_handle_t h, const char *key, char *v, size_t *n);
esp_err_t nvs_set_str(nvs_handle_t h, const char *key, const char *v);
#ifdef REAL_BLOB                          // bridge/her.c keeps them
esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *b, size_t *n);
esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *b, size_t n);
#else
#define nvs_get_blob(h, k, b, n) ((void)(b), (void)(n), -1)
#define nvs_set_blob(h, k, b, n) ((void)(b), (void)(n), -1)
#endif
esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *v);
esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v);
esp_err_t nvs_commit(nvs_handle_t h);

