#include "store.h"
#include <string.h>
#include "esp_log.h"
#include "face.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static char want[16];
void store_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); nvs_flash_init(); }
}
void store_theme_load(void)
{
    nvs_handle_t h;
    char s[16];
    size_t n = sizeof s;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_str(h, "theme", s, &n) == ESP_OK) theme_set(s);
    nvs_close(h);
}
static void save(void *a)                   // own task: flash is slow, the face mustn't wait for it
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_str(h, "theme", want);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI("store", "theme %s %s", want, e == ESP_OK ? "saved" : "NOT saved");
    vTaskDelete(NULL);
}
void store_theme_save(const char *name)
{
    strlcpy(want, name, sizeof want);
    xTaskCreate(save, "save", 3072, NULL, 2, NULL);
}
