// fifi head, step 1 (22 Dec): the face on the Waveshare ESP32-S3-Touch-LCD-4 (Rev 4, CH32V003 IO chip).
// Eyes follow a finger; a short tap = next mood. Mounted with the green terminal at the TOP = the panel's
// own upright (owner checked 22 Dec, the print on the back is upside down then) -> no rotation.
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "face.h"
#include "link.h"
#include "net.h"

static const char *TAG = "fifi";

static void on_touch(lv_event_t *e)
{
    static int64_t t0;
    static lv_point_t p0;
    lv_point_t pt;
    lv_indev_get_point(lv_indev_active(), &pt);
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        t0 = esp_timer_get_time();
        p0 = pt;
        ESP_LOGI(TAG, "touch at %d,%d", (int)pt.x, (int)pt.y);
        /* fall through */
    case LV_EVENT_PRESSING:
        face_look((pt.x - 240) / 240.0f, (pt.y - 240) / 240.0f);
        break;
    case LV_EVENT_RELEASED:
        face_look_auto();
        if (esp_timer_get_time() - t0 < 350000 && LV_ABS(pt.x - p0.x) + LV_ABS(pt.y - p0.y) < 30) {
            face_set_mood((face_mood() + 1) % MOOD_COUNT);
            link_send(CMD_TAP, 0);
            ESP_LOGI(TAG, "mood -> %s", face_mood_name(face_mood()));
        }
        break;
    default:
        break;
    }
}

// the Pico is in its updater (motors off, waiting): sleepy eyes until it runs again
static void watch_body(lv_timer_t *t)
{
    static bool was;
    body_t b = link_body();
    bool upd = b.online && b.state == ST_UPDATE;
    if (upd != was) face_set_mood(upd ? MOOD_SLEEPY : MOOD_IDLE);
    was = upd;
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
    lv_obj_t *scr = lv_screen_active();
    face_create(scr);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, on_touch, LV_EVENT_ALL, NULL);
    lv_timer_create(watch_body, 300, NULL);
    bsp_display_unlock();

    for (int a = 8; a < 0x78; a++)               // who is on the I2C bus (the Pico will join it at 0x42)
        if (i2c_master_probe(bsp_i2c_get_handle(), a, 20) == ESP_OK) ESP_LOGI(TAG, "I2C device 0x%02x", a);
    link_start();
    net_start();
    ESP_LOGI(TAG, "face running, free heap %u, internal %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)esp_get_free_internal_heap_size());
}
