#include "store.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "nvs.h"
#include "nvs_flash.h"

void store_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); nvs_flash_init(); }
}
bool store_theme_load(char id[16])
{
    nvs_handle_t h;
    size_t n = 16;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_str(h, "theme", id, &n) == ESP_OK;
    nvs_close(h);
    return ok;
}
bool store_theme_save(const char *id)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_str(h, "theme", id);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    return e == ESP_OK;
}

bool store_settings_load(settings_t *s)
{
    nvs_handle_t h;
    settings_t v;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_u8(h, "vol", &v.volume) == ESP_OK && nvs_get_u8(h, "light", &v.light) == ESP_OK &&
              v.volume <= 100 && v.light >= 10 && v.light <= 100;
    if (nvs_get_u8(h, "sleep", &v.sleep) != ESP_OK || v.sleep > 1) v.sleep = 1;      // saved by an older firmware: the others still count
    if (nvs_get_u8(h, "nap_min", &v.wait) != ESP_OK || v.wait < 1 || v.wait > WAIT_MAX) v.wait = 3;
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
        if (e == ESP_OK) e = nvs_set_u8(h, "sleep", s.sleep);
        if (e == ESP_OK) e = nvs_set_u8(h, "nap_min", s.wait);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI("store", "volume %d, brightness %d, sleep %d after %d min %s", s.volume, s.light, s.sleep, s.wait, e == ESP_OK ? "saved" : "NOT saved");
}

// ---- the password of her own network (wifi.c). Never in a log line ----
bool store_spot_load(char pass[11])
{
    nvs_handle_t h;
    size_t n = 11;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_str(h, "spot", pass, &n) == ESP_OK;
    nvs_close(h);
    return ok;
}
bool store_spot_save(const char *pass)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_str(h, "spot", pass);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI("store", "her own network's password %s", e == ESP_OK ? "saved" : "NOT saved");
    return e == ESP_OK;
}

// ---- her maps: which one she's on. The maps themselves: maps.c ----
int store_map_nr(void)
{
    nvs_handle_t h;
    uint8_t v;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return -1;
    bool ok = nvs_get_u8(h, "map", &v) == ESP_OK;
    nvs_close(h);
    return ok ? v : -1;
}
bool store_map_nr_save(int i)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_u8(h, "map", i);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    return e == ESP_OK;
}
// The older firmware's one map, at byte 0 of the "storage" partition: length, crc, "M". It stays there, in case that firmware comes back
int store_old_map(uint8_t *out, int max)
{
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
    uint32_t h[2];
    if (!p || esp_partition_read(p, 0, h, 8) != ESP_OK) return -1;
    if (h[0] < 11 || h[0] > (uint32_t)max) return 0;
    if (esp_partition_read(p, 8, out, h[0]) != ESP_OK) return -1;
    bool ok = esp_rom_crc32_le(0, out, h[0]) == h[1];
    ESP_LOGI("store", "the old map, %u bytes%s", (unsigned)h[0], ok ? "" : ", is damaged");
    return ok ? (int)h[0] : 0;
}

// ---- what's in her (load.c), in one piece ----
bool store_load_read(void *b, int n)
{
    nvs_handle_t h;
    size_t k = n;
    if (nvs_open("fifi", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_blob(h, "load", b, &k) == ESP_OK && k == (size_t)n;
    nvs_close(h);
    return ok;
}
bool store_load_save(const void *b, int n)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("fifi", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_blob(h, "load", b, n);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI("store", "what's in her %s", e == ESP_OK ? "saved" : "NOT saved");
    return e == ESP_OK;
}
