// What link.c, step.c and map.c need from ESP-IDF, played by shim.c
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
typedef void lv_indev_t;
typedef int esp_err_t, portMUX_TYPE;
typedef void *QueueHandle_t, *SemaphoreHandle_t, *i2c_master_dev_handle_t;
typedef struct { int dev_addr_length, device_address, scl_speed_hz, scl_wait_us; } i2c_device_config_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define ESP_ERROR_CHECK(x) (void)(x)
#define ESP_LOGI(...) (void)TAG
#define ESP_LOGW(...) (void)TAG
#define ESP_LOGE(...) (void)TAG
#define esp_log_level_set(t, l) (void)0
#define I2C_ADDR_BIT_LEN_7 0
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define portMAX_DELAY 0
#define pdTRUE 1
#define pdMS_TO_TICKS(ms) (ms)
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_malloc(n, c) malloc(n)
#define heap_caps_calloc(n, s, c) calloc(n, s)
#define xSemaphoreCreateMutex() ((void *)1)
#define xSemaphoreTake(m, t) (void)(m)
#define xSemaphoreGive(m) (void)(m)
#define bsp_i2c_get_handle() NULL
#define i2c_master_bus_add_device(b, c, d) ((void)(b), (void)(c), (void)(d), ESP_OK)
int64_t esp_timer_get_time(void);
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *d, uint32_t n);
void vTaskDelay(int ms);
void xTaskCreate(void (*f)(void *), const char *n, int size, void *arg, int prio, void *h);
QueueHandle_t xQueueCreate(int n, int size);
int xQueueSend(QueueHandle_t h, const void *c, int t), xQueueReceive(QueueHandle_t h, void *c, int t), uxQueueMessagesWaiting(QueueHandle_t h);
esp_err_t i2c_master_transmit(void *d, const uint8_t *w, int n, int ms), i2c_master_transmit_receive(void *d, const uint8_t *w, int wn, uint8_t *r, int n, int ms);
