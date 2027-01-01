// themes.c with real threads: two phones, map_task and her screen at once. themes_race.sh builds it with ThreadSanitizer and runs it
// for 8 s. (theme_name() by itself reads one number without the lock, on purpose: not called here.)
#define FAKE_FLASH_IMPL
#include "fake_flash.h"
#include "maps_fake.h"
#undef free
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "link.h"
#include "map.h"
#include "themes.h"

int64_t esp_timer_get_time(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }
body_t link_body(void) { return (body_t){.online = true, .state = ST_IDLE}; }
map_info_t map_info(void) { return (map_info_t){0}; }
bool step_busy(void) { return false; }
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
SemaphoreHandle_t t_mutex(void) { return &mu; }
void t_lock(SemaphoreHandle_t m) { pthread_mutex_lock(m); }
void t_unlock(SemaphoreHandle_t m) { pthread_mutex_unlock(m); }
void *t_alloc(size_t n) { return calloc(1, n); }
void t_free(void *p) { free(p); }
esp_err_t nvs_get_str(nvs_handle_t h, const char *key, char *v, size_t *n) { return ESP_FAIL; }
static int named, drawn;                // map_task's, her screen's
esp_err_t nvs_set_str(nvs_handle_t h, const char *key, const char *v) { named++; return ESP_OK; }
esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *v) { return ESP_FAIL; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v) { return ESP_FAIL; }
esp_err_t nvs_commit(nvs_handle_t h) { return ESP_OK; }
void screens_redraw(void) { drawn++; }

static int stop;
static bool on(void) { return !__atomic_load_n(&stop, __ATOMIC_RELAXED); }
static void *phone(void *a)             // anything, in any order
{
    unsigned r = *(unsigned *)a;
    char s[THEMES_LIST_MAX];
    six_t c;
    while (on()) {
        r = r * 1103515245 + 12345;
        int i = r >> 16 & 7, o;
        for (int k = 0; k < 18; k++) c.c[k / 3][k % 3] = r >> k % 8;
        switch (r >> 20 & 7) {
        case 0: snprintf(s, sizeof s, "N%u", r >> 24 & 15); themes_save(255, &c, s, &o); break;
        case 1: themes_delete(i); break;
        case 2: snprintf(s, sizeof s, "own%d", i); themes_use(s); break;
        case 3: themes_end(); break;
        case 4: themes_list(s, sizeof s); break;
        case 5: snprintf(s, sizeof s, "M%d", i); themes_save(i, &c, s, &o); break;
        case 6: themes_state(); break;
        default: themes_try(&c);
        }
    }
    return NULL;
}
static void *map_task(void *a) { while (on()) themes_tick(); return NULL; }
static void *her_screen(void *a)
{
    theme_t t;
    char name[49];
    while (on()) { themes_draw_tick(); for (int k = 0; k < themes_count(); k++) themes_at(k, &t, name); }
    return NULL;
}
int main(void)
{
    unsigned seed[2] = {1, 77};
    pthread_t t[4];
    fake_reset();
    themes_start();
    pthread_create(&t[0], NULL, phone, &seed[0]);
    pthread_create(&t[1], NULL, phone, &seed[1]);
    pthread_create(&t[2], NULL, map_task, NULL);
    pthread_create(&t[3], NULL, her_screen, NULL);
    sleep(8);
    __atomic_store_n(&stop, 1, __ATOMIC_RELAXED);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    printf("%s two phones, map_task and her screen at once (drawn %d times, %d writes of the one in use)\n", drawn && named ? "ok  " : "FAIL", drawn, named);
    return !(drawn && named);
}
