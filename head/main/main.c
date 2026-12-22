// fifi head: the owner's design on the Waveshare ESP32-S3-Touch-LCD-4 (Rev 4, CH32V003 IO chip).
// face.c = faces, screens.c = gestures + sheets, touch.c = touch chip + backlight, sim/ = the same on the PC.
// Mounted with the green terminal at the TOP = the panel's
// own upright (owner checked 22 Dec, the print on the back is upside down then) -> no rotation.
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "face.h"
#include "link.h"
#include "net.h"
#include "screens.h"
#include "store.h"
#include "touch.h"

static const char *TAG = "fifi";

void app_main(void)
{
    net_early();
    lv_display_t *disp = bsp_display_start();
    if (!disp) {
        ESP_LOGE(TAG, "display didn't start");
        return;
    }
    bsp_display_lock(0);
    store_init();
    store_theme_load();
    lv_obj_t *scr = lv_screen_active();
    face_create(scr);
    screens_create(scr);
    touch_start(bsp_display_get_input_dev());
    bsp_display_unlock();

    for (int a = 8; a < 0x78; a++)               // who is on the I2C bus (the Pico will join it at 0x42)
        if (i2c_master_probe(bsp_i2c_get_handle(), a, 20) == ESP_OK) ESP_LOGI(TAG, "I2C device 0x%02x", a);
    link_start();
    net_start();
    ESP_LOGI(TAG, "face running, free heap %u, internal %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)esp_get_free_internal_heap_size());
}
