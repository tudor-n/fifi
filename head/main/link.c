#include "link.h"
#include "battery.h"
#include "map.h"
#include "step.h"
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
static struct { int8_t t, s; uint8_t mode; bool fresh; int64_t at; } drv;
static uint8_t path[6 + 4 * ROUTE_MAX];     // n, mode, crc, points
static int path_len;
static struct { uint8_t pct; int64_t say; } vol = {100, 0};    // say = until when "say it" is held
static int starts;                          // GO / TAP / PATH queued or not yet taken
static int64_t t_taken;                     // one was just taken: she has 600 ms to show the move (0 = none waited for)
static bool is_start(uint8_t c) { return c == CMD_GO || c == CMD_TAP || c == CMD_PATH; }

static bool send_path(void)                 // in pieces: the touch chip shares this bus
{
    uint8_t w[33];
    for (int i = 0; i < path_len; i += 32) {
        int n = path_len - i < 32 ? path_len - i : 32;
        w[0] = 40 + i;
        memcpy(w + 1, path + i, n);
        if (i2c_master_transmit(dev, w, n + 1, 50) != ESP_OK) return false;
    }
    return true;
}
static void task(void *arg)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x42,
        .scl_speed_hz = 100000,          // long loose wires: slow and safe
        .scl_wait_us = 5000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bsp_i2c_get_handle(), &cfg, &dev));
    uint8_t beat = 0, seq = 0, out[2] = {0}, vsent = 0;
    bool pending = false, synced = false, scrub = false;
    int64_t t_good = -10000000, t_beat = -10000000, t_send = 0, t_log = 0, t_vol = -10000000, t_step = 0;
    unsigned ok = 0, bad = 0;
    while (1) {
        xSemaphoreTake(lock, portMAX_DELAY);
        int64_t now = esp_timer_get_time();
        uint8_t reg = 0, m[32] = {0};
        bool news = false, took = false, good = i2c_master_transmit_receive(dev, &reg, 1, m, sizeof m, 30) == ESP_OK && m[0] == 0xF1;
        if (good) {
            ok++;
            t_good = now;
            news = m[2] != beat;
            if (news) { beat = m[2]; t_beat = now; }
            if (!pending) { seq = m[8]; synced = true; }              // continue from the Pico's last ack
            else if (m[8] == seq) { pending = false; took = is_start(out[0]); ESP_LOGI(TAG, "command %d taken", out[0]); }
        } else bad++;
        uint8_t state = good ? m[3] : body.state;      // a bad read says nothing: the last one known
        // one bad read isn't "offline": a touch in that time still has to stop her
        bool online = now - t_good <= 1000000 && now - t_beat < (state == ST_ROUTE ? 15 : 3) * 1000000LL;     // she loads the route: silent for seconds
        bool shown = good && link_moving((body_t){.online = true, .state = state});
        if (good) {                     // before mv is out: whoever sees it finds a % too
            body_t r = {.online = online, .state = state, .starting = body.starting};
            battery_feed(m[5] | m[6] << 8, !link_moving(r), now / 1000);
        }
        portENTER_CRITICAL(&mux);
        bool was = body.online;
        body.online = online;
        if (took) { starts--; t_taken = now; }
        if (!online || shown || now - t_taken >= 600000) t_taken = 0;      // moving, or she refused
        body.starting = online && (starts || t_taken);
        body.answers = good;
        body.ok = ok;
        body.bad = bad;
        if (good) { if (m[1] >> 7 && !body.waiting) body.asked = now / 1000;
            body.waiting = m[1] >> 7; body.state = m[3]; body.mood = m[4]; body.mv = m[5] | m[6] << 8; body.flags = m[7]; body.why = m[9];
            body.x = m[10] | m[11] << 8; body.y = m[12] | m[13] << 8; body.h = m[14] | m[15] << 8;
            body.speed = (int8_t)m[19] * 4; body.front = m[29]; body.left = m[30]; body.right = m[31]; }
        bool stop = drv.mode == 255;                    // waits until it's written, however long: a lost one and she goes on
        bool steer = drv.fresh && good && (stop || now - drv.at < 150000);      // never pass on an old stick
        uint8_t f[6] = {24, 0, drv.t, drv.s, drv.mode, 0};
        bool driving = now - drv.at < 1000000;
        if (!stop) drv.fresh = false;
        uint8_t v = vol.pct | (now < vol.say ? 128 : 0);
        portEXIT_CRITICAL(&mux);
        if (news && m[3] != ST_UPDATE) { body_t c = link_body(); map_feed(&c); }
        if (news || now - t_step >= 50000) {        // a step of her own screen: NULL = no new heartbeat
            body_t c = link_body();
            t_step = now;
            step_feed(news ? &c : NULL);
        }
        if (was != online) ESP_LOGI(TAG, "Pico %s", online ? "ONLINE" : "gone");
        if (steer) {
            f[1] = m[24] + 1;
            f[5] = f[1] ^ f[2] ^ f[3] ^ f[4] ^ 0x5A;
            if (i2c_master_transmit(dev, f, 6, 20) == ESP_OK && stop) {
                portENTER_CRITICAL(&mux);
                if (drv.mode == 255) drv.fresh = false;         // else a newer stick came meanwhile: that one goes next
                portEXIT_CRITICAL(&mux);
            }
        }
        // a start given up on still waits in her memory: blank it, or she sets off when she gets to it
        if (scrub && good) {
            uint8_t w0[2] = {16, CMD_NONE};
            scrub = i2c_master_transmit(dev, w0, 2, 30) != ESP_OK;
        }
        if (!pending && synced && xQueueReceive(q, out, 0) == pdTRUE) { seq++; pending = true; t_send = now; }
        portENTER_CRITICAL(&mux);
        bool stops = drv.fresh && drv.mode == 255;      // a stop still waits, this round didn't get it through: a start before it would be ended by it
        portEXIT_CRITICAL(&mux);
        if (pending && good && !(stops && is_start(out[0]))) {
            uint8_t w1[3] = {16, out[0], out[1]}, w2[2] = {18, seq};
            if ((out[0] != CMD_PATH || send_path()) && i2c_master_transmit(dev, w1, 3, 30) == ESP_OK) {
                scrub = false;                  // this is over it now
                i2c_master_transmit(dev, w2, 2, 30);
            }
        }
        if (pending && now - t_send > 2000000) {
            pending = false;
            scrub = is_start(out[0]);
            if (scrub) { portENTER_CRITICAL(&mux); starts--; portEXIT_CRITICAL(&mux); }
            ESP_LOGW(TAG, "command %d not taken", out[0]);
        }
        // the volume: after the sticks and commands. Not to the updater: its answers use these bytes
        if (good && m[3] != ST_UPDATE && (v != vsent || now - t_vol >= 1000000)) {
            uint8_t w[3] = {254, v, v ^ 0x5A};
            if (i2c_master_transmit(dev, w, 3, 20) == ESP_OK) { vsent = v; t_vol = now; }
        }
        if (now - t_log > 5000000) {
            t_log = now;
            ESP_LOGI(TAG, "%s state %d battery %d mV, reads ok %u bad %u", online ? "online" : "offline", m[3], m[5] | m[6] << 8, ok, bad);
        }
        xSemaphoreGive(lock);
        vTaskDelay(pdMS_TO_TICKS(!good ? (online || driving ? 50 : 500) : driving ? 20 : 50));          // nobody there: don't hog the touch chip's bus
    }
}

void link_start(void)
{
    esp_log_level_set("i2c.master", ESP_LOG_NONE);                    // a missing Pico isn't an error
    lock = xSemaphoreCreateMutex();
    q = xQueueCreate(8, 2);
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
    bool start = is_start(cmd);
    if (!q) return;                 // no memory for her map: the link never started, but an update has to get through
    // said before it's in the queue: from now on a press must pause her
    if (start) { portENTER_CRITICAL(&mux); starts++; body.starting = true; portEXIT_CRITICAL(&mux); }
    if (xQueueSend(q, c, 0) != pdTRUE && start) {          // full: nothing is on its way
        portENTER_CRITICAL(&mux);
        body.starting = --starts || t_taken;
        portEXIT_CRITICAL(&mux);
    }
}

void link_pause(int64_t landed) { link_send(CMD_PAUSE, link_pause_arg(link_body(), landed)); }

// repeats never pile up while the Pico is busy: they'd fill the 8 places, and a Stop would be lost or wait behind them
void link_touch(void) { if (!uxQueueMessagesWaiting(q)) link_send(CMD_TOUCH, 0); }

void link_drive(int8_t t, int8_t s, uint8_t mode)
{
    portENTER_CRITICAL(&mux);
    drv.t = t; drv.s = s; drv.mode = mode; drv.at = esp_timer_get_time(); drv.fresh = true;
    portEXIT_CRITICAL(&mux);
}
int link_steer(void)
{
    portENTER_CRITICAL(&mux);
    int s = esp_timer_get_time() - drv.at < 300000 ? drv.s : 0;
    portEXIT_CRITICAL(&mux);
    return s;
}
void link_volume(uint8_t percent, bool say)
{
    portENTER_CRITICAL(&mux);
    vol.pct = percent;
    if (say) vol.say = esp_timer_get_time() + 400000;
    portEXIT_CRITICAL(&mux);
}
bool link_path(const int16_t (*xy)[2], int n, uint8_t mode)
{
    if (n < 2 || n > ROUTE_MAX || uxQueueMessagesWaiting(q)) return false;
    xSemaphoreTake(lock, portMAX_DELAY);
    path[0] = n;
    path[1] = mode;
    memcpy(path + 6, xy, 4 * n);
    uint32_t c = esp_rom_crc32_le(esp_rom_crc32_le(0, path, 2), path + 6, 4 * n);
    memcpy(path + 2, &c, 4);
    path_len = 6 + 4 * n;
    xSemaphoreGive(lock);
    link_send(CMD_PATH, 0);
    return true;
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
    body_t b = link_body();
    if (b.online && b.answers && b.state == ST_UPDATE) return true;      // answers: "online" may be a state 1 s old
    uint8_t w[5] = {20, 'U', 'P', 'D', 'T'};
    for (int i = 0; i < 3; i++) {
        xSemaphoreTake(lock, portMAX_DELAY);
        i2c_master_transmit(dev, w, 5, 50);
        xSemaphoreGive(lock);
        for (int k = 0; k < 40; k++) {
            vTaskDelay(pdMS_TO_TICKS(100));
            b = link_body();
            if (b.online && b.answers && b.state == ST_UPDATE) return true;
        }
    }
    return false;
}
