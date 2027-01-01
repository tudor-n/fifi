#include "settings.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "link.h"
#include "store.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;     // the web server and LVGL both set them
static settings_t set = {100, 100, 1, 3};
static int64_t changed;                                     // 0 = saved

void settings_load(void)
{
    settings_t s;
    if (store_settings_load(&s)) set = s;
    link_volume(set.volume, false);
}
settings_t settings_get(void)
{
    portENTER_CRITICAL(&mux);
    settings_t s = set;
    portEXIT_CRITICAL(&mux);
    return s;
}
static void put(uint8_t *v, int percent, int min)           // inside mux
{
    uint8_t p = percent < min ? min : percent > 100 ? 100 : percent;
    if (p != *v) { *v = p; changed = esp_timer_get_time(); }
}
void settings_volume(int percent, bool say)
{
    portENTER_CRITICAL(&mux);
    put(&set.volume, percent, 0);
    link_volume(set.volume, say);       // in here, so two setters can't leave the Pico with the older one (link.c never calls back)
    portEXIT_CRITICAL(&mux);
}
void settings_light(int percent)
{
    portENTER_CRITICAL(&mux);
    put(&set.light, percent, 10);
    portEXIT_CRITICAL(&mux);
}
void settings_sleep(bool on)
{
    portENTER_CRITICAL(&mux);
    if (on != set.sleep) { set.sleep = on; changed = esp_timer_get_time(); }
    portEXIT_CRITICAL(&mux);
}
void settings_wait(int minutes)
{
    uint8_t m = minutes < 1 ? 1 : minutes > WAIT_MAX ? WAIT_MAX : minutes;
    portENTER_CRITICAL(&mux);
    if (m != set.wait) { set.wait = m; changed = esp_timer_get_time(); }
    portEXIT_CRITICAL(&mux);
}
void settings_tick(void)
{
    portENTER_CRITICAL(&mux);
    bool due = changed && esp_timer_get_time() - changed > 1000000;
    if (due) changed = 0;
    settings_t s = set;
    portEXIT_CRITICAL(&mux);
    if (due) store_settings_save(s);
}
