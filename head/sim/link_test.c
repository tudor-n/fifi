// The display's side of the body link on the PC: the real link.c against a fake Pico. run.sh builds and runs it.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
// ---- what link.c needs from ESP-IDF
typedef int esp_err_t, portMUX_TYPE;
typedef void *QueueHandle_t, *SemaphoreHandle_t, *i2c_master_dev_handle_t, *i2c_master_bus_handle_t;
typedef struct { int dev_addr_length, device_address, scl_speed_hz, scl_wait_us; } i2c_device_config_t;
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) (void)(x)
#define ESP_LOGI(...) (void)TAG
#define ESP_LOGW(...) (void)TAG
#define esp_log_level_set(t, l) (void)0
#define I2C_ADDR_BIT_LEN_7 0
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define portMAX_DELAY 0
#define pdTRUE 1
#define pdMS_TO_TICKS(ms) (ms)
#define xSemaphoreCreateMutex() ((void *)1)
#define xSemaphoreTake(m, t) (void)(m)
#define xSemaphoreGive(m) (void)(m)
#define bsp_i2c_get_handle() NULL
#define i2c_master_bus_add_device(b, c, d) ((void)(b), (void)(c), (void)(d), ESP_OK)

// the clock and the endless task(): it runs on a stack of its own, each vTaskDelay hands back to the test
static int64_t now = 1000000, wake = 1000000;
static ucontext_t test_ctx, task_ctx;
static bool in_task;
static void (*task_fn)(void *);
static char stack[1 << 18];
int64_t esp_timer_get_time(void) { return now; }
static void run(int ms)
{
    int64_t end = now + ms * 1000LL;
    while (wake <= end) { now = wake; in_task = true; swapcontext(&test_ctx, &task_ctx); in_task = false; }
    now = end;
}
static void vTaskDelay(int ms)
{
    if (!in_task) { run(ms); return; }          // link_enter_updater() waiting: the task goes on meanwhile
    wake = now + ms * 1000LL;
    swapcontext(&task_ctx, &test_ctx);
}
static void task_entry(void) { task_fn(NULL); }
static void xTaskCreate(void (*f)(void *), const char *n, int size, void *arg, int prio, void *h)
{
    task_fn = f;
    getcontext(&task_ctx);
    task_ctx.uc_stack.ss_sp = stack;
    task_ctx.uc_stack.ss_size = sizeof stack;
    makecontext(&task_ctx, task_entry, 0);
}
static uint8_t qd[8][2]; static int qn, qsize;
static QueueHandle_t xQueueCreate(int n, int size) { qsize = n; return qd; }
static int xQueueSend(QueueHandle_t h, const void *c, int t) { if (qn >= qsize) return 0; memcpy(qd[qn++], c, 2); return pdTRUE; }
static int xQueueReceive(QueueHandle_t h, void *c, int t) { if (!qn) return 0; memcpy(c, qd[0], 2); memmove(qd[0], qd[1], 2 * --qn); return pdTRUE; }
static int uxQueueMessagesWaiting(QueueHandle_t h) { return qn; }
static uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *d, uint32_t n) { while (n--) c = c * 31 + *d++; return c; }

// ---- the fake Pico: 256 bytes, 0xF1 = it's her. It takes a command only when the test says so
static uint8_t mem[256] = {0xF1};
static bool dead, hung;                 // dead = reads fail; hung = reads fine, the heartbeat stands
static int fail_next, fail_stick, tries, enters, sent_n, seq_seen, sticks_n;    // fail_stick: so many stick messages aren't taken
static void (*meanwhile)(void);         // another task, while a stick message is on the wire
static int64_t tried_at;
static uint8_t sent_cmd[64], sent_arg[64];      // every command written, once each
static char order[64]; static int order_n;      // s = a stop (255) is written, c = a command
static void wrote(char c) { if (order_n < 63) { order[order_n++] = c; order[order_n] = 0; } }
static int i2c_master_transmit(void *d, const uint8_t *w, int n, int ms)
{
    if (w[0] == 24) {
        if (meanwhile) { void (*f)(void) = meanwhile; meanwhile = NULL; f(); }
        if (fail_stick && fail_stick--) return 1;
        sticks_n++;
        if (w[4] == 255) wrote('s');
    }
    memcpy(mem + w[0], w + 1, n - 1);
    if (w[0] == 18 && mem[18] != seq_seen) { seq_seen = mem[18]; sent_cmd[sent_n % 64] = mem[16]; sent_arg[sent_n++ % 64] = mem[17]; wrote('c'); }
    if (w[0] == 20) enters++;
    return ESP_OK;
}
static int i2c_master_transmit_receive(void *d, const uint8_t *w, int wn, uint8_t *r, int n, int ms)
{
    if (w[0] == 0) { tries++; tried_at = now; }
    if (dead || (fail_next && fail_next--)) return 1;
    if (w[0] == 0 && !hung) mem[2]++;
    memcpy(r, mem + w[0], n);
    return ESP_OK;
}
#include "../main/link.c"
static bool batt_still;
void battery_feed(int mv, bool still, int64_t ms) { batt_still = still; }
void map_feed(const body_t *b) {}
static int fed_new, fed_old, fed_x; static int64_t fed_at, fed_gap;     // step_feed(): with a heartbeat, with NULL, the longest time between two
static void (*fed)(void);                       // what the step does as it's told
void step_feed(const body_t *b)
{
    if (b) { fed_new++; fed_x = b->x; } else fed_old++;
    if (now - fed_at > fed_gap) fed_gap = now - fed_at;
    fed_at = now;
    if (fed) { void (*f)(void) = fed; fed = NULL; f(); }
}

// ---- the tests
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static bool moving(void) { return link_moving(link_body()); }
static bool moving_all(int ms) { bool ok = moving(); for (; ms > 0; ms -= 5) { run(5); ok = ok && moving(); } return ok; }
static void next_read(void) { int n = tries; while (tries == n) run(1); }
static void take(void) { mem[8] = mem[18]; }
static void settle(void) { dead = hung = false; fail_next = fail_stick = 0; mem[1] = 1; mem[3] = ST_IDLE; for (int i = 0; i < 50; i++) { take(); run(100); } }
static bool stick(int thr, int st, int mode) { return (int8_t)mem[25] == thr && (int8_t)mem[26] == st && mem[27] == mode && (mem[24] ^ mem[25] ^ mem[26] ^ mem[27] ^ 0x5A) == mem[28]; }
static void drive_on(void) { link_drive(70, 0, 1); }
static void stop_now(void) { link_drive(0, 0, 255); }
static const int16_t XY[2][2] = {{0, 0}, {300, 0}};
static void start_of(int c) { if (c == CMD_PATH) link_path(XY, 2, 1); else link_send(c, 1); }

int main(void)
{
    link_start();
    run(200); check("online, standing", link_body().online && !moving() && !link_body().starting);
    // one failed read is not "offline"
    mem[3] = ST_ROUTE; run(200); check("on a route: moving", moving());
    fail_next = 1; next_read(); int64_t t = tried_at; run(1);
    check("one bad read: still online and moving", link_body().online && moving() && !link_body().answers);
    next_read(); check("  read again 50 ms later", tried_at - t == 50000);
    dead = true; run(900); check("bad for 0.9 s: still online and moving", link_body().online && moving());
    run(300); check("bad for more than 1 s: offline", !link_body().online && !moving());
    next_read(); t = tried_at; next_read(); check("  then read every 500 ms", tried_at - t == 500000);
    dead = false; next_read(); run(1); check("back again: online at once", link_body().online && moving() && link_body().answers);
    hung = true; run(5000); fail_next = 1; next_read(); run(1); check("loading a route, a bad read 5 s after her last beat: online", link_body().online);
    hung = false; settle();
    // a start on its way counts as moving
    start_of(CMD_PATH); check("PATH queued: moving at once", moving() && link_body().starting);
    bool ok = moving_all(200); check("  the battery % waits for it", !batt_still);
    take(); mem[3] = ST_ROUTE; ok = ok && moving_all(2000); check("  taken, ROUTE 200 ms later: moving all the way", ok);
    mem[3] = ST_IDLE; run(100); check("  back to IDLE: not moving", !moving() && !link_body().starting);
    static const struct { int c; const char *n; } S[] = {{CMD_GO, "GO"}, {CMD_TAP, "TAP"}, {CMD_PATH, "PATH"}};
    for (int i = 0; i < 3; i++) {
        char f[80];
        settle(); start_of(S[i].c); ok = moving(); run(100); take(); ok = ok && moving_all(550); run(150);
        snprintf(f, 80, "%s taken but refused: over 600 ms later", S[i].n); check(f, ok && !moving() && !link_body().starting);
        settle(); start_of(S[i].c); ok = moving_all(1900); run(300);
        snprintf(f, 80, "%s never taken: over after the 2 s", S[i].n); check(f, ok && !moving() && !link_body().starting);
        settle(); start_of(S[i].c); run(100); take(); mem[3] = ST_GESTURE; run(100); mem[3] = ST_IDLE; run(100);
        snprintf(f, 80, "%s: a short move within the 600 ms, then over", S[i].n); check(f, !moving());
    }
    settle(); start_of(CMD_PATH); start_of(CMD_TAP); run(100); take(); ok = moving_all(900);
    check("two starts: moving until the second is through", ok); take(); ok = moving_all(550); run(150); check("  and then over", ok && !moving());
    settle(); sent_n = 0; start_of(CMD_PATH); link_send(CMD_PAUSE, 0); run(300);
    check("PAUSE while starting waits for the PATH", sent_n == 1 && sent_cmd[0] == CMD_PATH && moving());
    take(); run(100); check("  then it's written", sent_n == 2 && sent_cmd[1] == CMD_PAUSE);
    settle(); link_send(CMD_TOUCH, 0); link_send(CMD_STOP, 0); check("TOUCH and STOP are no start", !moving() && !link_body().starting);
    settle(); sent_n = 0; link_send(CMD_STOP, 0); link_touch(); run(100); take(); run(100); check("link_touch() behind a command: nothing sent", sent_n == 1);
    settle(); for (int i = 0; i < 7; i++) link_send(CMD_TOUCH, 0);
    link_send(CMD_TAP, 0); check("seven waiting: an eighth fits", moving() && link_body().starting);
    settle(); for (int i = 0; i < 8; i++) link_send(CMD_TOUCH, 0);
    link_send(CMD_TAP, 0); check("queue full: no start", !moving() && !link_body().starting);
    settle(); start_of(CMD_TAP); run(100); dead = true; run(1200); check("offline: a start is over", !moving() && !link_body().starting);
    // a dropped start may not wait in her memory and set her off later
    for (int i = 0; i < 3; i++) {
        char f[80];
        settle(); start_of(S[i].c); run(2500); snprintf(f, 80, "%s unread for 2.5 s: nothing left to start", S[i].n); check(f, mem[16] == CMD_NONE);
    }
    settle(); start_of(CMD_TAP); run(100); dead = true; run(2500); dead = false; run(200); check("  also when the link was gone as it was dropped", mem[16] == CMD_NONE);
    settle(); start_of(CMD_TAP); run(100); dead = true; run(2500); link_send(CMD_STOP, 0); dead = false; run(200); check("  and never over the command after it", mem[16] == CMD_STOP);
    // what a PAUSE means is said as it's pressed: 1 = carry on, only when she's seen waiting and nothing is about to start her
    settle(); mem[3] = ST_ROUTE; run(200); sent_n = 0; link_pause(1e9); run(100); take(); run(100); check("not waiting: PAUSE says stop", sent_n == 1 && sent_arg[0] == 0 && !link_body().waiting);
    mem[1] = 129; run(100); check("her \"waiting\" is read", link_body().waiting);
    sent_n = 0; link_pause(1e9); run(100); take(); run(100); check("  PAUSE says carry on", sent_n == 1 && sent_cmd[0] == CMD_PAUSE && sent_arg[0] == 1);
    int64_t asked = link_body().asked;
    sent_n = 0; link_pause(asked); run(100); take(); run(100); link_pause(asked + 1); run(100); take(); run(100); check("  by a finger that landed before it was seen: stop. After: carry on", sent_n == 2 && !sent_arg[0] && sent_arg[1] == 1 && asked > 0 && asked <= now / 1000);
    dead = true; run(200); sent_n = 0; link_pause(1e9); dead = false; run(100); check("  also after a bad read: the last good one counts", sent_n == 1 && sent_arg[0] == 1);
    for (int i = 0; i < 3; i++) {
        char f[80];
        settle(); sent_n = 0; link_pause(1e9); run(100); start_of(S[i].c); mem[1] = 129; run(100); link_pause(1e9); run(100);
        take(); run(100); take(); run(100); take(); run(100);
        snprintf(f, 80, "a PAUSE unread, %s behind it, a PAUSE: all three go, both \"stop\"", S[i].n);
        check(f, sent_n == 3 && sent_cmd[0] == CMD_PAUSE && sent_cmd[1] == S[i].c && sent_cmd[2] == CMD_PAUSE && !sent_arg[0] && !sent_arg[2]);
        settle(); mem[1] = 129; run(100); start_of(S[i].c); run(100); take(); run(100); sent_n = 0; link_pause(1e9); run(100);
        snprintf(f, 80, "  waiting seen, but %s was just taken: stop", S[i].n); check(f, sent_n == 1 && !sent_arg[0]);
    }
    settle(); mem[3] = ST_ROUTE; mem[1] = 129; run(200); sent_n = 0; link_pause(1e9); run(100); take(); dead = true; run(100); mem[1] = 1; link_pause(1e9); run(100); dead = false; run(200); take(); run(100);
    check("taken but the ack unread: the next press still goes", sent_n == 2 && sent_cmd[1] == CMD_PAUSE);
    // the sticks: an old one is never passed on, a stop (255) waits until it's written
    settle(); link_drive(60, -20, 1); run(60); check("a stick is passed on", stick(60, -20, 1));
    sticks_n = 0; run(500); check("  once", sticks_n == 0);
    fail_next = 1; link_drive(50, 0, 1); next_read(); run(200); check("  not after a bad read", stick(60, -20, 1) && !sticks_n);
    fail_stick = 1; link_drive(50, 0, 1); run(200); check("  nor after a failed write", stick(60, -20, 1) && !sticks_n);
    settle(); link_drive(100, 0, 1); run(60); sticks_n = 0; fail_next = 1; stop_now(); next_read(); run(1); check("a stop in a round with a bad read: not through yet", stick(100, 0, 1));
    next_read(); run(1); check("  the next round has it", stick(0, 0, 255)); run(1000); check("  once", sticks_n == 1);
    settle(); link_drive(100, 0, 1); run(60); sticks_n = 0; dead = true; stop_now(); run(900); dead = false; run(60); check("a stop, nothing read for 0.9 s: written as she's back", stick(0, 0, 255)); run(1000); check("  once", sticks_n == 1);
    settle(); link_drive(100, 0, 1); run(60); sticks_n = 0; fail_stick = 3; stop_now(); run(60); ok = stick(100, 0, 1); run(200); check("a stop, three writes fail: the fourth counts", ok && stick(0, 0, 255) && sticks_n == 1);
    settle(); link_drive(100, 0, 1); run(60); sticks_n = 0; dead = true; stop_now(); run(100); link_drive(40, 0, 1); dead = false; run(60); ok = stick(40, 0, 1); run(1000); check("a newer stick replaces a waiting stop", ok && stick(40, 0, 1) && sticks_n == 1);
    settle(); sticks_n = 0; meanwhile = drive_on; stop_now(); run(200); check("a stick pushed while the stop is written: both, in order", stick(70, 0, 1) && sticks_n == 2);
    settle(); sticks_n = 0; meanwhile = stop_now; link_drive(60, 0, 1); run(200); check("a stop while a stick is written: both, in order", stick(0, 0, 255) && sticks_n == 2);
    settle(); sticks_n = 0; fail_stick = 1; meanwhile = stop_now; link_drive(60, 0, 1); run(200); check("  the stick's write fails: the stop is written", stick(0, 0, 255) && sticks_n == 1);
    settle(); link_drive(100, 0, 1); run(60); sent_n = 0; fail_next = 1; stop_now(); link_send(CMD_STOP, 0); run(200); check("a phone's Stop (255 + STOP), a bad read: both arrive", stick(0, 0, 255) && sent_n == 1 && sent_cmd[0] == CMD_STOP);
    // a stop that isn't written yet: nothing may start before it, it would end the new trip
    for (int i = 0; i < 3; i++) {
        char f[80];
        settle(); order_n = 0; fail_stick = 3; stop_now(); start_of(S[i].c); run(400);
        snprintf(f, 80, "a stop, three writes fail, %s behind it: first the stop", S[i].n); check(f, !strcmp(order, "sc") && mem[16] == S[i].c && moving());
        settle(); order_n = 0; fed = stop_now; start_of(S[i].c); run(400);
        snprintf(f, 80, "  a step ends in the round that has %s: the same", S[i].n); check(f, !strcmp(order, "sc"));
    }
    settle(); order_n = 0; fail_stick = 3; stop_now(); link_send(CMD_STOP, 0); run(400); check("  a STOP doesn't wait for it", !strcmp(order, "cs"));
    settle(); order_n = 0; fail_stick = 1000; stop_now(); start_of(CMD_GO); ok = moving(); run(2500); check("  never written: the start is given up after the 2 s", ok && !order_n && !moving() && mem[16] != CMD_GO);
    fail_stick = 0; run(200); check("    and the stop still goes", !strcmp(order, "s"));
    // her own screen's step (step.c) hears every new heartbeat once, and of every 50 ms without one
    settle(); mem[10] = 77; run(100); fed_new = fed_old = 0; int beats = mem[2]; run(1000);
    check("step_feed(): every heartbeat, once", fed_x == 77 && fed_new == (uint8_t)(mem[2] - beats) && fed_new >= 19 && !fed_old);
    hung = true; run(60); fed_new = fed_old = 0; fed_gap = 0; run(1000); check("  no heartbeat: NULL every 50 ms, never the old one again", !fed_new && fed_old >= 19 && fed_old <= 21 && fed_gap <= 60000);
    hung = false; link_drive(50, 0, 1); dead = true; run(60); fed_new = fed_old = 0; fed_gap = 0; for (int i = 0; i < 10; i++) { link_drive(50, 0, 1); run(50); } check("  no good read: the same", !fed_new && fed_old >= 9 && fed_gap <= 60000);
    settle(); fed_new = 0; mem[3] = ST_UPDATE; run(500); check("  her updater's heartbeats too: that step is over", fed_new >= 9); settle();
    // volume and the updater
    settle(); link_volume(40, false); run(100); check("a volume change is written", mem[254] == 40 && mem[255] == (40 ^ 0x5A));
    mem[3] = ST_UPDATE; run(100); link_volume(20, false); run(1500); check("  not to the updater", mem[254] == 40);
    enters = 0; check("already in the updater: nothing to send", link_enter_updater() && !enters);
    dead = true; run(100); check("no answer just now: her last state doesn't count", !link_enter_updater() && enters == 3);
    return bad;
}
