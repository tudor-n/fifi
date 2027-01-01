// rec.c as it was on 1 Jan 2027, before her own themes: 32 records. What's on her now was written with it, and an update that
// goes back runs it again. Never change it: rec_test.c holds the real one against it.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "esp_partition.h"
#include "esp_rom_crc.h"

enum { REC_DEF = 0, REC_CELLS = 10, REC_LINE = 20, REC_N = 32 };
#define BASE 0x10000u               // below it: the older firmware's map, never written
#define HEAD 16                     // then the data

// crc: over seq, len and the data. A delete is a record of length 0.
typedef struct { char magic[4]; uint32_t seq, len, crc; } head_t;

static const esp_partition_t *part(void) { return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage"); }
static uint32_t size(int id) { return id < REC_CELLS ? 0x2000 : id < REC_LINE ? 0x8000 : 0x1000; }     // one place
static uint32_t at(int id, int k)                   // the two places of each, next to each other, in the order of the ids
{
    uint32_t o = BASE;
    for (int i = 0; i < id; i++) o += 2 * size(i);
    return o + k * size(id);
}
static int rec_max(int id) { return id >= 0 && id < REC_N ? (int)size(id) - HEAD : 0; }

// is place k of record id whole? 1 yes, 0 no, -1 the flash can't be read
static int look(const esp_partition_t *p, int id, int k, head_t *h)
{
    uint32_t off = at(id, k);
    if (esp_partition_read(p, off, h, HEAD) != ESP_OK) return -1;
    if (memcmp(h->magic, "FREC", 4) || h->len > (uint32_t)rec_max(id)) return 0;
    uint32_t crc = esp_rom_crc32_le(0, (const uint8_t *)&h->seq, 8);
    uint8_t b[256];
    for (uint32_t i = 0, n; i < h->len; i += n) {
        n = h->len - i < sizeof b ? h->len - i : sizeof b;
        if (esp_partition_read(p, off + HEAD + i, b, n) != ESP_OK) return -1;
        crc = esp_rom_crc32_le(crc, b, n);
    }
    return crc == h->crc;
}
// the place with the newest whole record and its header. -1 = neither, -2 = can't tell
static int newest(const esp_partition_t *p, int id, head_t *h)
{
    head_t a, b;
    int va = look(p, id, 0, &a), vb = look(p, id, 1, &b);
    if (va < 0 || vb < 0) return -2;
    if (vb && (!va || (int32_t)(b.seq - a.seq) > 0)) { *h = b; return 1; }      // the numbers may go round
    if (!va) return -1;
    *h = a;
    return 0;
}

int before_read(int id, uint8_t *out, int max)
{
    const esp_partition_t *p = part();
    head_t h;
    if (!rec_max(id)) return 0;
    if (!p) return -1;
    int k = newest(p, id, &h);
    if (k == -2) return -1;
    if (k < 0 || !h.len) return 0;
    if ((int)h.len > max) return -1;
    return esp_partition_read(p, at(id, k) + HEAD, out, h.len) == ESP_OK ? (int)h.len : -1;
}

bool before_write(int id, const uint8_t *data, int len)
{
    const esp_partition_t *p = part();
    head_t old, h = {{'F', 'R', 'E', 'C'}, 1, len, 0}, back;
    if (!p || !rec_max(id) || len < 0 || len > rec_max(id)) return false;
    int k = newest(p, id, &old);
    if (k == -2) return false;
    if (k >= 0) h.seq = old.seq + 1;
    int to = k < 0 ? 0 : !k;        // never the one that holds the record now
    h.crc = esp_rom_crc32_le(0, (const uint8_t *)&h.seq, 8);
    if (len) h.crc = esp_rom_crc32_le(h.crc, data, len);
    uint32_t off = at(id, to);
    // only the sectors it needs: the header is in the first, so what was here is gone at once
    if (esp_partition_erase_range(p, off, (HEAD + len + 4095) / 4096 * 4096) != ESP_OK) return false;
    if (len && esp_partition_write(p, off + HEAD, data, len) != ESP_OK) return false;
    esp_partition_write(p, off, &h, HEAD);          // last: until it is there, the old one counts
    return look(p, id, to, &back) == 1 && !memcmp(&back, &h, HEAD);     // what is in flash decides
}
