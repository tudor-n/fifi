// The display's face and screens on the PC: ./run.sh OUTDIR -> one picture per state (same face.c / screens.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
#include "../main/face.h"
#include "../main/link.h"
#include "../main/screens.h"
static int64_t us;
static int fingers; static lv_point_t pt;
static body_t body;
int64_t esp_timer_get_time(void) { return us; }
uint32_t esp_random(void) { return rand(); }
body_t link_body(void) { return body; }
void link_send(uint8_t c, uint8_t a) {}
int touch_fingers(void) { return fingers; }
unsigned touch_errors(void) { return 0; }
void touch_backlight(int p) {}
static char saved[16];
void store_theme_save(const char *n) { snprintf(saved, sizeof saved, "%s", n); }
static uint32_t ms(void) { return us / 1000; }
static uint16_t fb[480 * 480];
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { lv_display_flush_ready(d); }
static void rd(lv_indev_t *i, lv_indev_data_t *d) { d->point.x = LV_CLAMP(0, pt.x, 479); d->point.y = LV_CLAMP(0, pt.y, 479); d->state = fingers ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static void run(int t) { for (; t > 0; t -= 5) { us += 5000; lv_timer_handler(); } }
static const char *dir;
static void shot(const char *n)
{
    char f[300]; snprintf(f, 300, "%s/%s.ppm", dir, n);
    FILE *o = fopen(f, "wb"); fprintf(o, "P6 480 480 255\n");
    for (int i = 0; i < 480 * 480; i++) { int c = fb[i]; uint8_t p[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(p, 1, 3, o); }
    fclose(o);
}
static void tap(int x, int y) { pt.x = x; pt.y = y; fingers = 1; run(60); fingers = 0; run(60); }
static void swipe(int x, int y, int dx, int dy) { fingers = 1; for (int i = 0; i <= 10; i++) { pt.x = x + dx * i / 10; pt.y = y + dy * i / 10; run(20); } fingers = 0; run(60); }
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
int main(int c, char **v)
{
    dir = v[1];
    lv_init();
    lv_tick_set_cb(ms);
    lv_display_t *d = lv_display_create(480, 480);
    lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    lv_indev_t *in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(in, rd);
    face_create(lv_screen_active()); screens_create(lv_screen_active());
    run(1500); shot("idle");
    for (int i = 1; i < FACE_COUNT; i++) { screens_command(face_name(i)); run(i == FACE_ARRIVED ? 1500 : 1400); shot(face_name(i)); }
    body = (body_t){.online = true, .state = ST_DOCKED, .mv = 8000}; run(1700); shot("asleep-battery");
    body = (body_t){0}; run(1500);
    screens_command("auto"); run(1000);
    tap(100, 240); run(60); check("tap = wink", face_now() == FACE_BOOP_L); run(1500);
    tap(200, 240); tap(200, 240); run(900); check("double tap = menu", face_now() == FACE_MENU); shot("menu");
    tap(240, 60); run(500); check("tap her eyes closes it", face_now() == FACE_IDLE);
    swipe(240, 400, 0, -250); run(900); check("swipe up = status", face_now() == FACE_STATUS); shot("status-offline");
    body = (body_t){.online = true, .state = ST_IDLE, .mv = 8000}; run(900); shot("status-online"); body = (body_t){0};
    swipe(240, 100, 0, 250); run(500); check("swipe down closes it", face_now() == FACE_IDLE);
    swipe(240, 400, 0, -250); run(500); tap(150, 40); run(900); shot("themes-appy");
    static const char *N[THEME_N] = {"appy", "appy-mono", "fifi", "fifi-black", "system"};
    for (int i = 1; i <= THEME_N; i++) {
        int k = i % THEME_N; char f[40];
        tap(120 + 228 * (k % 2), 190 + 112 * (k / 2)); run(900);
        check(N[k], !strcmp(theme_name(), N[k]) && !strcmp(saved, N[k]) && face_now() == FACE_STATUS);
        snprintf(f, 40, "themes-%s", N[k]); shot(f);
    }
    tap(60, 40); run(700); shot("tab-status"); swipe(400, 300, -250, 0); run(500); tap(120, 414); run(300); check("swipe to the theme tab", !strcmp(theme_name(), "system"));
    tap(120, 190); swipe(100, 300, 250, 0); run(300); check("swipe back to status, still open", face_now() == FACE_STATUS);
    swipe(240, 100, 0, 250); run(500); check("swipe down closes it", face_now() == FACE_IDLE && !strcmp(theme_name(), "appy"));
    fingers = 3; run(2300); fingers = 0; run(500); check("three fingers = debug", face_now() == FACE_NONE); shot("debug");
    fingers = 3; run(2300); fingers = 0; run(700); check("again closes it", face_now() == FACE_IDLE);
    swipe(400, 240, -250, 0); run(1700); check("swipe left = trip, turning left", face_now() == FACE_TURN_L); run(1200);
    check("driving", face_now() == FACE_DRIVING); shot("trip-driving");
    tap(240, 240); run(3000); check("touch while moving = stops", face_now() == FACE_IDLE);
    tap(240, 240); run(200); check("touch again = carries on", face_now() == FACE_DRIVING);
    run(12600); check("arrives, delivery", face_now() == FACE_DELIVERY); run(4500); shot("delivery");
    tap(380, 390); run(300); check("send back", face_now() == FACE_TURN_R); run(13000); check("home, idle", face_now() == FACE_IDLE);
    screens_command("delivery"); run(30500); check("countdown runs out = heads home", face_now() == FACE_TURN_R); run(14000);
    screens_command("menu"); run(500); body = (body_t){.online = true, .state = ST_LOWBATT, .mv = 6700}; run(500);
    check("low battery closes the menu", face_now() == FACE_LOW); body = (body_t){0}; run(500);
    for (int i = 0; i < 3000; i++) {        // random fingers: must not crash
        int k = rand() % 6;
        if (k < 3) tap(rand() % 480, rand() % 480);
        else if (k < 5) swipe(rand() % 480, rand() % 480, rand() % 500 - 250, rand() % 500 - 250);
        else { fingers = 3; run(2100); fingers = 0; run(rand() % 3000); }
    }
    screens_command("auto"); run(2500); check("idle again after 3000 random touches", face_now() == FACE_IDLE);
    for (int i = 0; i < THEME_N; i++) {
        char f[40]; snprintf(f, 40, "theme %s", N[i]); screens_command(f); run(500);
        snprintf(f, 40, "arrived-%s", N[i]); screens_command("arrived"); run(1500); shot(f);
        snprintf(f, 40, "delivery-%s", N[i]); screens_command("delivery"); run(4500); shot(f);
    }
    return bad;
}
