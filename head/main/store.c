#include "store.h"
#include <string.h>
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "face.h"
#include "map.h"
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

bool store_settings_load(settings_t *s)
{
    nvs_handle_t h;
    settings_t v;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_u8(h, "vol", &v.volume) == ESP_OK && nvs_get_u8(h, "light", &v.light) == ESP_OK &&
              v.volume <= 100 && v.light >= 10 && v.light <= 100;
    nvs_close(h);
    if (ok) *s = v;
    return ok;
}
void store_settings_save(settings_t s)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_u8(h, "vol", s.volume);
        if (e == ESP_OK) e = nvs_set_u8(h, "light", s.light);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI("store", "volume %d, brightness %d %s", s.volume, s.light, e == ESP_OK ? "saved" : "NOT saved");
}

// ---- her map: straight into the "storage" partition: length, crc, map_pack() ----
static const esp_partition_t *part(void) { return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage"); }
void store_map_load(void)
{
    const esp_partition_t *p = part();
    uint32_t h[2];
    if (!p || esp_partition_read(p, 0, h, 8) != ESP_OK || h[0] < 11 || h[0] > MAP_PACK_MAX) return;
    uint8_t *b = heap_caps_malloc(h[0], MALLOC_CAP_SPIRAM);
    if (!b) return;
    bool ok = esp_partition_read(p, 8, b, h[0]) == ESP_OK && esp_rom_crc32_le(0, b, h[0]) == h[1] && map_unpack(b, h[0]);
    ESP_LOGI("store", "map %s, %u bytes", ok ? "loaded" : "NOT loaded", (unsigned)h[0]);
    free(b);
}
void store_map_save(void)
{
    const esp_partition_t *p = part();
    uint8_t *b = heap_caps_malloc(8 + MAP_PACK_MAX, MALLOC_CAP_SPIRAM);
    if (!p || !b) { free(b); return; }
    map_saved();                                // what changes from here on is for the next time
    uint32_t h[2] = {map_pack(b + 8), 0};
    h[1] = esp_rom_crc32_le(0, b + 8, h[0]);
    memcpy(b, h, 8);
    size_t n = h[0] + 8, sec = (n + 4095) / 4096 * 4096;
    esp_err_t e = esp_partition_erase_range(p, 0, sec);
    if (e == ESP_OK) e = esp_partition_write(p, 0, b, n);
    ESP_LOGI("store", "map %s, %u bytes", e == ESP_OK ? "saved" : "NOT saved", (unsigned)n);
    free(b);
}
