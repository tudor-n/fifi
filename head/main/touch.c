#include "touch.h"
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "touch";
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static struct { int n, x, y; } now_;
static int64_t answered = -250000;                       // when the chip last did
static volatile unsigned errors;
static volatile int want_light = -1;

static void task(void *arg)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    i2c_master_dev_handle_t dev = NULL;
    int64_t seen = 0;
    int light = -1, row = 0;                                 // errors in a row
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(row > 5 ? 200 : 12));
        if (want_light != light && row == 0) {
            int w = want_light;
            if (bsp_display_brightness_set(w) == ESP_OK) light = w;
        }
        if (!dev) {
            uint16_t a = i2c_master_probe(bus, 0x5d, 20) == ESP_OK ? 0x5d : i2c_master_probe(bus, 0x14, 20) == ESP_OK ? 0x14 : 0;
            if (!a) { row = 6; errors++; continue; }
            const i2c_device_config_t c = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = a, .scl_speed_hz = 100000};
            if (i2c_master_bus_add_device(bus, &c, &dev) != ESP_OK) { dev = NULL; row = 6; continue; }
            ESP_LOGI(TAG, "touch chip at 0x%02x", a);
            row = 0;
        }
        uint8_t reg[2] = {0x81, 0x4E}, st = 0, p[8] = {0}, clr[3] = {0x81, 0x4E, 0};
        bool ok = i2c_master_transmit_receive(dev, reg, 2, &st, 1, 20) == ESP_OK;
        int n = st & 0x0F;
        if (ok && (st & 0x80)) {
            if (n > 5) n = 0;
            reg[1] = 0x4F;                                    // first point: id, x, y (little endian), size
            if (n) ok = i2c_master_transmit_receive(dev, reg, 2, p, 8, 20) == ESP_OK;
            if (ok) ok = i2c_master_transmit(dev, clr, 3, 20) == ESP_OK;
            if (ok) {
                seen = esp_timer_get_time();
                portENTER_CRITICAL(&mux);
                now_.n = n;
                if (n) { now_.x = LV_CLAMP(0, p[1] | p[2] << 8, 479); now_.y = LV_CLAMP(0, p[3] | p[4] << 8, 479); }
                portEXIT_CRITICAL(&mux);
            }
        }
        if (now_.n && esp_timer_get_time() - seen > 250000) {  // nothing new for long: the finger is gone
            portENTER_CRITICAL(&mux);
            now_.n = 0;
            portEXIT_CRITICAL(&mux);
        }
        if (ok) {
            if (row > 5) ESP_LOGI(TAG, "touch is back");
            row = 0;
            portENTER_CRITICAL(&mux);
            answered = esp_timer_get_time();
            portEXIT_CRITICAL(&mux);
        }
        else {
            errors++;
            if (++row == 6) ESP_LOGW(TAG, "touch chip doesn't answer (I2C wires?), trying on");
            if (row > 5 && row % 10 == 0) i2c_master_bus_reset(bus);   // frees a stuck data line
        }
    }
}
static void read_cb(lv_indev_t *i, lv_indev_data_t *d)
{
    portENTER_CRITICAL(&mux);
    d->point.x = now_.x; d->point.y = now_.y;
    d->state = now_.n ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    portEXIT_CRITICAL(&mux);
}
void touch_start(lv_indev_t *indev)
{
    want_light = 100;
    lv_indev_set_read_cb(indev, read_cb);
    xTaskCreate(task, "touch", 4096, NULL, 5, NULL);
}
int touch_fingers(void) { return now_.n; }
unsigned touch_errors(void) { return errors; }
bool touch_alive(void)
{
    portENTER_CRITICAL(&mux);
    int64_t t = answered;
    portEXIT_CRITICAL(&mux);
    return esp_timer_get_time() - t < 250000;
}
void touch_backlight(int p) { want_light = p; }
