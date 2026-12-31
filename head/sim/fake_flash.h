// The flash on the PC, for tests of what is kept in it: 4 MB that behaves like the chip, and power that can go.
// Exactly one .c file defines FAKE_FLASH_IMPL before including this. The build script makes esp_partition.h and
// esp_rom_crc.h, each one line: #include "fake_flash.h"
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define ESP_PARTITION_TYPE_DATA 1
#define ESP_PARTITION_SUBTYPE_ANY 0xff
typedef struct { uint32_t size; } esp_partition_t;
const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label);
esp_err_t esp_partition_read(const esp_partition_t *p, size_t off, void *dst, size_t n);
esp_err_t esp_partition_write(const esp_partition_t *p, size_t off, const void *src, size_t n);
esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t off, size_t n);
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len);

#define FAKE_SIZE 0x400000
#define FAKE_OLD 0x10000            // below this: the older firmware's map, filled with 0x5A
extern uint8_t fake_flash[FAKE_SIZE];
extern int fake_old_touched;        // erases or writes that reached below FAKE_OLD
extern long fake_bad_at;            // reads that cover this byte fail, -1 = none
extern bool fake_dead;              // the power went
void fake_reset(void);              // a new chip
// The power goes after n more steps (a step = one sector erased or one byte written), -1 = never. The step it
// goes in is left: 0 = not begun, 1 and 2 = one half done, 3 = some bits of it done. Calling it powers on again.
void fake_power(long n, int torn);

#ifdef FAKE_FLASH_IMPL
uint8_t fake_flash[FAKE_SIZE];
int fake_old_touched;
long fake_bad_at = -1;
bool fake_dead;
static long fake_left = -1;
static int fake_torn;
static const esp_partition_t fake_part = {FAKE_SIZE};

void fake_power(long n, int torn) { fake_left = n; fake_torn = torn; fake_dead = false; }
void fake_reset(void)
{
    memset(fake_flash, 0xFF, FAKE_SIZE);
    memset(fake_flash, 0x5A, FAKE_OLD);
    fake_old_touched = 0;
    fake_bad_at = -1;
    fake_power(-1, 0);
}
const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
    return type == ESP_PARTITION_TYPE_DATA && !strcmp(label, "storage") ? &fake_part : NULL;
}
static bool fake_inside(size_t off, size_t n) { return off <= FAKE_SIZE && n <= FAKE_SIZE - off; }
esp_err_t esp_partition_read(const esp_partition_t *p, size_t off, void *dst, size_t n)
{
    if (!fake_inside(off, n)) return ESP_FAIL;
    if (fake_bad_at >= (long)off && fake_bad_at < (long)(off + n)) return ESP_FAIL;
    memcpy(dst, fake_flash + off, n);
    return ESP_OK;
}
static bool fake_step(void)         // false = the power goes in this one
{
    if (fake_left == 0) { fake_dead = true; return false; }
    if (fake_left > 0) fake_left--;
    return true;
}
esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t off, size_t n)
{
    if (fake_dead || !fake_inside(off, n) || off % 4096 || n % 4096) return ESP_FAIL;
    if (off < FAKE_OLD && n) fake_old_touched++;
    for (size_t s = off; s < off + n; s += 4096) {
        if (fake_step()) { memset(fake_flash + s, 0xFF, 4096); continue; }
        if (fake_torn == 1) memset(fake_flash + s, 0xFF, 2048);
        if (fake_torn == 2) memset(fake_flash + s + 2048, 0xFF, 2048);
        if (fake_torn == 3) for (int i = 0; i < 4096; i++) fake_flash[s + i] |= (uint8_t)(i * 37 + 11);
        return ESP_FAIL;
    }
    return ESP_OK;
}
esp_err_t esp_partition_write(const esp_partition_t *p, size_t off, const void *src, size_t n)
{
    static const uint8_t torn[4] = {0xFF, 0xF0, 0x0F, 0xFE};    // bits the torn byte keeps as they were
    const uint8_t *b = src;
    if (fake_dead || !fake_inside(off, n)) return ESP_FAIL;
    if (off < FAKE_OLD && n) fake_old_touched++;
    for (size_t i = 0; i < n; i++) {
        if (fake_step()) { fake_flash[off + i] &= b[i]; continue; }    // a write only clears bits
        fake_flash[off + i] &= b[i] | torn[fake_torn];
        return ESP_FAIL;
    }
    return ESP_OK;
}
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    static uint32_t t[256];
    if (!t[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
            t[i] = c;
        }
    crc = ~crc;
    while (len--) crc = t[(crc ^ *buf++) & 0xFF] ^ crc >> 8;
    return ~crc;
}
#endif
