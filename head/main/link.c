#include "link.h"
#include <string.h>
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_rom_crc.h"

static const char *TAG = "link";
static body_t body;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t q;
static SemaphoreHandle_t lock;             // one conversation with the Pico at a time
static i2c_master_dev_handle_t dev;

static void task(void *arg)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x42,
        .scl_speed_hz = 100000,          // long loose wires: slow and safe
        .scl_wait_us = 5000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bsp_i2c_get_handle(), &cfg, &dev));
    uint8_t beat = 0, seq = 0, out[2] = {0};
    bool pending = false, synced = false;
    int64_t t_beat = -10000000, t_send = 0, t_log = 0;
    unsigned ok = 0, bad = 0;
    while (1) {
        xSemaphoreTake(lock, portMAX_DELAY);
        int64_t now = esp_timer_get_time();
        uint8_t reg = 0, m[9] = {0};
        bool good = i2c_master_transmit_receive(dev, &reg, 1, m, sizeof m, 30) == ESP_OK && m[0] == 0xF1;
        if (good) {
            ok++;
            if (m[2] != beat) { beat = m[2]; t_beat = now; }
            if (!pending) { seq = m[8]; synced = true; }              // continue from the Pico's last ack
            else if (m[8] == seq) { pending = false; ESP_LOGI(TAG, "command %d taken", out[0]); }
        } else bad++;
        bool online = good && now - t_beat < 3000000;
        portENTER_CRITICAL(&mux);
        bool was = body.online;
        body.online = online;
        body.answers = good;
        body.ok = ok;
        body.bad = bad;
        if (good) { body.state = m[3]; body.mood = m[4]; body.mv = m[5] | m[6] << 8; body.flags = m[7]; }
        portEXIT_CRITICAL(&mux);
        if (was != online) ESP_LOGI(TAG, "Pico %s", online ? "ONLINE" : "gone");
        if (!pending && synced && xQueueReceive(q, out, 0) == pdTRUE) { seq++; pending = true; t_send = now; }
        if (pending && good) {
            uint8_t w1[3] = {16, out[0], out[1]}, w2[2] = {18, seq};
            if (i2c_master_transmit(dev, w1, 3, 30) == ESP_OK) i2c_master_transmit(dev, w2, 2, 30);
        }
        if (pending && now - t_send > 2000000) { pending = false; ESP_LOGW(TAG, "command %d not taken", out[0]); }
        if (now - t_log > 5000000) {
            t_log = now;
            ESP_LOGI(TAG, "%s state %d battery %d mV, reads ok %u bad %u", online ? "online" : "offline", m[3], m[5] | m[6] << 8, ok, bad);
        }
        xSemaphoreGive(lock);
        vTaskDelay(pdMS_TO_TICKS(good ? 50 : 500));                   // nobody there: don't hog the touch chip's bus
    }
}

void link_start(void)
{
    esp_log_level_set("i2c.master", ESP_LOG_NONE);                    // a missing Pico isn't an error
    lock = xSemaphoreCreateMutex();
    q = xQueueCreate(4, 2);
    xTaskCreate(task, "link", 4096, NULL, 4, NULL);
}
body_t link_body(void)
{
    portENTER_CRITICAL(&mux);
    body_t b = body;
    portEXIT_CRITICAL(&mux);
    return b;
}
void link_send(uint8_t cmd, uint8_t arg)
{
    uint8_t c[2] = {cmd, arg};
    xQueueSend(q, c, 0);
}

// ---- updates (memory layout: firmware/updater.py) ----
// The Pico can't answer while it writes its flash (up to ~0.3 s): failed reads are normal, everything is repeated.
static uint32_t crc(uint8_t seq, const uint8_t *d, uint8_t n)
{
    uint8_t h[2] = {seq, n};
    return esp_rom_crc32_le(esp_rom_crc32_le(0, h, 2), d, n);
}
int link_rpc(const uint8_t *req, int len, uint8_t *ans)
{
    int res = -1;
    uint8_t reg = 168, a[8 + LINK_ANS], w[9 + LINK_REQ];
    if (len < 1 || len > LINK_REQ) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    int64_t end = esp_timer_get_time() + 1000000;
    bool ok = false;
    while (!ok && esp_timer_get_time() < end) {
        ok = i2c_master_transmit_receive(dev, &reg, 1, a, 1, 50) == ESP_OK;
        if (!ok) vTaskDelay(pdMS_TO_TICKS(10));
    }
    uint8_t seq = a[0] + 1;
    for (int go = 0; ok && go < 6 && res < 0; go++) {
        if (go) body.resent++;
        w[0] = 33;
        w[1] = len;
        uint32_t c = crc(seq, req, len);
        memcpy(w + 2, &c, 4);
        w[6] = w[7] = 0;
        memcpy(w + 8, req, len);
        uint8_t s[2] = {32, seq};
        if (i2c_master_transmit(dev, w, 8 + len, 100) != ESP_OK || i2c_master_transmit(dev, s, 2, 50) != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        end = esp_timer_get_time() + 2500000;
        for (int wait = 2; esp_timer_get_time() < end; wait = wait < 20 ? wait + 2 : 20) {
            vTaskDelay(pdMS_TO_TICKS(wait));
            if (i2c_master_transmit_receive(dev, &reg, 1, a, 2, 50) != ESP_OK || a[0] != seq || a[1] > LINK_ANS) continue;
            int n = a[1];
            if (i2c_master_transmit_receive(dev, &reg, 1, a, 8 + n, 100) != ESP_OK || a[0] != seq || a[1] != n) continue;
            memcpy(&c, a + 2, 4);
            if (c != crc(seq, a + 8, n)) continue;
            memcpy(ans, a + 8, n);
            res = n;
            break;
        }
    }
    xSemaphoreGive(lock);
    return res;
}
bool link_enter_updater(void)
{
    if (link_body().online && link_body().state == ST_UPDATE) return true;
    uint8_t w[5] = {20, 'U', 'P', 'D', 'T'};
    for (int i = 0; i < 3; i++) {
        xSemaphoreTake(lock, portMAX_DELAY);
        i2c_master_transmit(dev, w, 5, 50);
        xSemaphoreGive(lock);
        for (int k = 0; k < 40; k++) {
            vTaskDelay(pdMS_TO_TICKS(100));
            body_t b = link_body();
            if (b.online && b.state == ST_UPDATE) return true;
        }
    }
    return false;
}
