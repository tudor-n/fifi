// fifi head: the owner's design on the Waveshare ESP32-S3-Touch-LCD-4 (Rev 4, CH32V003 IO chip).
// face.c = faces, screens.c = gestures + sheets, touch.c = touch chip + backlight, sim/ = the same on the PC.
// Mounted with the green terminal at the TOP = the panel's
// own upright (owner checked 22 Dec, the print on the back is upside down then) -> no rotation.
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "face.h"
#include "link.h"
#include "map.h"
#include "net.h"
#include "screens.h"
#include "settings.h"
#include "store.h"
#include "touch.h"

static const char *TAG = "fifi";

static void map_task(void *arg)                 // plans her ways; keeps the map and settings in flash
{
    int64_t busy = 0, saved = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(100));
        map_tick();
        if (!link_moving(link_body())) settings_tick();    // writing flash stalls the chip: not while she drives, it waits
        int64_t now = esp_timer_get_time() / 1000000;
        if (link_moving(link_body()) || map_info().nav == NAV_GOING) busy = now;
        else if (map_worth_saving() && now - busy > 8 && now - saved > 30) { saved = now; store_map_save(); }
    }
}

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
    settings_load();                             // before the link: her first "fifi" is already at this volume
    lv_obj_t *scr = lv_screen_active();
    face_create(scr);
    screens_create(scr);
    touch_start(bsp_display_get_input_dev());
    touch_backlight(settings_get().light);
    bsp_display_unlock();

    for (int a = 8; a < 0x78; a++)               // who is on the I2C bus (the Pico will join it at 0x42)
        if (i2c_master_probe(bsp_i2c_get_handle(), a, 20) == ESP_OK) ESP_LOGI(TAG, "I2C device 0x%02x", a);
    if (map_init()) {
        store_map_load();
        link_start();
        xTaskCreate(map_task, "map", 6144, NULL, 2, NULL);
    } else ESP_LOGE(TAG, "no memory for the map");
    net_start();
    ESP_LOGI(TAG, "face running, free heap %u, internal %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)esp_get_free_internal_heap_size());
}
