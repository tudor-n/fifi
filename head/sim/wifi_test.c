// Home WiFi or her own network on the PC: the real wifi.c with a pretend WiFi driver, event loop and timers. wifi.sh builds and runs it.
// Each test runs in a process of its own: every one starts with her just switched on.
// What it can't show: two tasks at once (here everything takes turns), ESP-IDF's own handlers for the same events, which come before
// on_event(), the event task's small stack, and what the real driver does. That has to be tried on her.
#include <stdarg.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "wifi_fake.h"
#define S 1000000LL
#define MS 1000LL
#ifdef TODAY
void wifi_start(void);
const char *ip_then(void);
esp_timer_handle_t *calm_then(void);
static void wifi_awake(void) { esp_wifi_set_ps(WIFI_PS_NONE); esp_timer_stop(*calm_then()); esp_timer_start_once(*calm_then(), 60 * S); }      // as net.c did it
#define HER_IP ip_then()
#else
#include "net.h"
#include "store.h"
#include "wifi.h"
#define HER_IP wifi_state().ip
#endif

static int bad, wrong;                          // wrong = what the real driver doesn't forgive, or the plan forbids
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static void wrongly(const char *what) { printf("     wrong: %s\n", what); wrong++; }

// ---- the trace: every call and log line, one line for each moment
static int64_t now;
static char trace[1 << 18], logs[1 << 18];
static size_t trace_n, logs_n;
static void note(const char *fmt, ...)
{
    static int64_t last = -1;
    trace_n += last == now ? sprintf(trace + trace_n, "; ") : sprintf(trace + trace_n, "%s%.3f ", trace_n ? "\n" : "", now / 1e6);
    last = now;
    va_list a;
    va_start(a, fmt);
    trace_n += vsnprintf(trace + trace_n, 300, fmt, a);
    va_end(a);
    if (trace_n > sizeof trace - 600) { printf("FAIL the trace is full\n"); exit(1); }
}
void say_log(char level, const char *tag, const char *fmt, ...)
{
    char s[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    note("%c %s", level, s);
    logs_n += snprintf(logs + logs_n, sizeof logs - logs_n, "%s: %s\n", tag, s);
}
static int count(const char *what) { int n = 0; for (const char *p = trace; (p = strstr(p, what)); p++) n++; return n; }
static void forget(void) { trace_n = 0; trace[0] = 0; }

// ---- who is calling: the WiFi may only be changed from the event task
static enum { CALLER, EVENT, TIMER } who;
static bool starting;
static void event_task_only(const char *what) { if (who != EVENT && !starting) wrongly(what); }

// ---- timers
struct fake_timer { const char *name; void (*f)(void *); int64_t at; };
static struct fake_timer timers[8];
static int timers_n, no_timer, queue_full;
int64_t esp_timer_get_time(void) { return now; }
esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *t)
{
    note("timer %s", a->name);
    if (no_timer) { no_timer--; return ESP_ERR_NO_MEM; }
    timers[timers_n] = (struct fake_timer){a->name, a->callback, -1};
    *t = &timers[timers_n++];
    return ESP_OK;
}
esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t us)
{
    note("%s in %lld ms", t->name, (long long)us / 1000);
    if (t->at >= 0) return ESP_ERR_INVALID_STATE;
    t->at = now + us;
    return ESP_OK;
}
esp_err_t esp_timer_stop(esp_timer_handle_t t)
{
    note("stop %s", t->name);
    if (t->at < 0) return ESP_ERR_INVALID_STATE;
    t->at = -1;
    return ESP_OK;
}

// ---- event loop. The driver's events come late (80 ms) and in order; what's posted by herself may overtake them
typedef struct { int64_t at; esp_event_base_t base; int32_t id; union { wifi_event_sta_disconnected_t gone; wifi_event_ap_staconnected_t phone; ip_event_got_ip_t ip; } d; } ev_t;
static ev_t evs[64];
static int evs_n;
static esp_event_handler_t on_wifi, on_ip;
esp_event_base_t const WIFI_EVENT = "WIFI_EVENT", IP_EVENT = "IP_EVENT";
esp_err_t esp_event_loop_create_default(void) { note("event loop"); return ESP_OK; }
esp_err_t esp_event_handler_register(esp_event_base_t base, int32_t id, esp_event_handler_t f, void *arg)
{
    note("on %s %d", base, (int)id);
    *(base == WIFI_EVENT ? &on_wifi : &on_ip) = f;
    return ESP_OK;
}
static void put_ev(ev_t e) { if (evs_n == 64) { printf("FAIL too many events\n"); exit(1); } evs[evs_n++] = e; }
esp_err_t esp_event_post(esp_event_base_t base, int32_t id, const void *data, size_t n, uint32_t ticks)
{
    if (ticks) wrongly("waits for room in the event queue");
    if (queue_full) { queue_full--; return ESP_FAIL; }
    put_ev((ev_t){.at = now, .base = base, .id = id});
    return ESP_OK;
}
static int64_t driver_last, late = 80 * MS;
static void driver(ev_t e, int64_t after)
{
    e.at = now + after > driver_last ? now + after : driver_last;
    driver_last = e.at;
    put_ev(e);
}

// ---- network interfaces
struct fake_netif { bool sta, attached; };
static struct fake_netif sta_if = {.sta = true}, ap_if;
static int ap_ifs, no_netif, no_attach;
esp_err_t esp_netif_init(void) { note("netif init"); return ESP_OK; }
esp_netif_t *esp_netif_create_default_wifi_sta(void) { note("netif sta"); return &sta_if; }
esp_err_t esp_netif_set_hostname(esp_netif_t *n, const char *name) { note("hostname %s", name); return ESP_OK; }
esp_netif_t *esp_netif_new(const esp_netif_config_t *c)
{
    if (no_netif) { no_netif--; return NULL; }
    ap_ifs++;
    return &ap_if;
}
esp_err_t esp_netif_attach_wifi_ap(esp_netif_t *n) { if (no_attach) { no_attach--; return ESP_FAIL; } n->attached = true; return ESP_OK; }
esp_err_t esp_wifi_set_default_wifi_ap_handlers(void) { return ESP_OK; }
void esp_netif_destroy_default_wifi(void *n) { ap_ifs--; ((esp_netif_t *)n)->attached = false; }

// ---- WiFi driver
static wifi_mode_t mode = WIFI_MODE_NULL;
static bool up, joined, silent;
static int no_mode, no_config, no_start, no_sta, no_sta_config, no_connect, silent_sta;        // that many calls fail, or never answer
static int64_t result = -1;                             // when a connect is through
static char near[32] = "two", want[32];                 // the home network that's there, the one she's asking for
static wifi_config_t ap;
static wifi_ps_type_t ps = WIFI_PS_MIN_MODEM;
static uint32_t phones;
const char *esp_err_to_name(esp_err_t e) { return e == ESP_ERR_NO_MEM ? "ESP_ERR_NO_MEM" : "ESP_FAIL"; }
esp_err_t esp_wifi_init(const wifi_init_config_t *c) { note("wifi init"); return ESP_OK; }
esp_err_t esp_wifi_set_storage(int s) { note("storage %s", s == WIFI_STORAGE_RAM ? "ram" : "FLASH"); return ESP_OK; }
esp_err_t esp_wifi_set_mode(wifi_mode_t m)
{
    event_task_only("set_mode outside the event task");
    if (up) wrongly("set_mode while it's running");
    note("mode %s", m == WIFI_MODE_STA ? "sta" : m == WIFI_MODE_AP ? "ap" : "OTHER");
    if (m == WIFI_MODE_AP && no_mode) { no_mode--; return ESP_ERR_NO_MEM; }
    mode = m;
    return ESP_OK;
}
esp_err_t esp_wifi_set_config(wifi_interface_t i, wifi_config_t *c)
{
    if (i == WIFI_IF_AP) {
        event_task_only("AP config outside the event task");
        note("config ap");
        if (mode != WIFI_MODE_AP || no_config) { no_config -= no_config > 0; return ESP_FAIL; }
        ap = *c;
        return ESP_OK;
    }
    note("config %s %s scan%d sort%d pmf%d%d", c->sta.ssid, c->sta.password, c->sta.scan_method, c->sta.sort_method, c->sta.pmf_cfg.capable, c->sta.pmf_cfg.required);
    if (mode != WIFI_MODE_STA) { wrongly("home config while her own network is on"); return ESP_ERR_WIFI_MODE; }
    if (no_sta_config) { no_sta_config--; return ESP_FAIL; }
    snprintf(want, sizeof want, "%s", c->sta.ssid);
    return ESP_OK;
}
esp_err_t esp_wifi_start(void)
{
    event_task_only("start outside the event task");
    if (up) wrongly("start while it's running");
    note("start");
    if (mode == WIFI_MODE_AP) {
        if (!ap_if.attached) wrongly("start without a network interface");
        if (no_start) { no_start--; return ESP_ERR_NO_MEM; }
        if (!silent) driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_AP_START}, late + 100 * MS);
    } else {
        if (no_sta) { no_sta--; return ESP_ERR_NO_MEM; }
        if (silent_sta) silent_sta--;
        else driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_START}, late);
    }
    up = true;
    return ESP_OK;
}
esp_err_t esp_wifi_stop(void)
{
    event_task_only("stop outside the event task");
    note("stop");
    if (!up) return ESP_OK;
    if (mode == WIFI_MODE_STA) {
        if (joined || result >= 0) driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_DISCONNECTED, .d.gone.reason = 8}, late);
        driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_STOP}, late);
    } else {
        for (int i = 1; i < 32; i++) if (phones >> i & 1) driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_AP_STADISCONNECTED, .d.phone.aid = i}, late);
        driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_AP_STOP}, late);
    }
    up = joined = false;
    phones = 0;
    result = -1;
    return ESP_OK;
}
esp_err_t esp_wifi_connect(void)
{
    note("connect");
    if (mode != WIFI_MODE_STA) { wrongly("searches while her own network is on"); return ESP_ERR_WIFI_MODE; }
    if (!up) return ESP_FAIL;
    if (no_connect) { no_connect--; return ESP_ERR_NO_MEM; }
    if (joined || result >= 0) wrongly("connects twice");
    result = now + (strcmp(want, near) ? 2500 * MS : 400 * MS);
    return ESP_OK;
}
esp_err_t esp_wifi_set_ps(wifi_ps_type_t t) { note("power saving %d", t); ps = t; return ESP_OK; }
static void radio(void)                                 // the connect is through
{
    result = -1;
    if (strcmp(want, near)) { driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_DISCONNECTED, .d.gone.reason = 201}, 0); return; }
    joined = true;
    driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_CONNECTED}, 0);
    driver((ev_t){.base = IP_EVENT, .id = IP_EVENT_STA_GOT_IP, .d.ip.ip_info.ip = {{192, 168, 1, 5}}}, 300 * MS);
}
static void home_gone(void) { near[0] = 0; if (joined) { joined = false; driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_DISCONNECTED, .d.gone.reason = 200}, 0); } }

// ---- time
static void run(int64_t us)
{
    static char ip_was[16] = "-";
    for (int64_t end = now + us;;) {
        int64_t at = end + 1;
        int e = -1, t = -1;
        if (result >= 0 && result < at) { at = result; e = t = -2; }
        for (int i = 0; i < evs_n; i++) if (evs[i].at < at) { at = evs[i].at; e = i; t = -1; }
        for (int i = 0; i < timers_n; i++) if (timers[i].at >= 0 && timers[i].at < at) { at = timers[i].at; t = i; e = -1; }
        if (at > end) { now = end; return; }
        if (at > now) now = at;
        if (e == -2) radio();
        else if (t >= 0) { timers[t].at = -1; who = TIMER; timers[t].f(NULL); }
        else {
            ev_t v = evs[e];
            memmove(evs + e, evs + e + 1, (--evs_n - e) * sizeof v);
            who = EVENT;
            if (v.base == WIFI_EVENT ? on_wifi != NULL : on_ip != NULL) (v.base == WIFI_EVENT ? on_wifi : on_ip)(NULL, v.base, v.id, &v.d);
        }
        who = CALLER;
        const char *ip = HER_IP;
        if (strcmp(ip, ip_was)) note("ip %s", strcpy(ip_was, ip));
    }
}
static void boot(void) { starting = true; wifi_start(); starting = false; }

// ---- with the switch off: 21 minutes as net.c did it before wifi.c (wifi_today.txt)
static void day(void)
{
    boot();
    run(30 * S);
    wifi_awake();                               // net.c, while a phone or the PC is working with her
    run(35 * S); home_gone();
    run(19 * 60 * S); strcpy(near, "two");
    run(60 * S); home_gone(); run(2 * S); strcpy(near, "two");
    run(30 * S);
}
#ifdef TODAY
int main(void) { day(); puts(trace); return wrong; }
#else

// ---- the rest of her. What's saved stays when she's switched off
static struct { char spot[16], pass[16]; int saves; } *nvs;
static bool trial, update, flash_bad;
bool net_on_trial(void) { return trial; }
bool net_updating(void) { return update; }
bool store_spot_load(char pass[11]) { if (!nvs->spot[0]) return false; strlcpy(pass, nvs->spot, 11); return true; }
bool store_spot_save(const char *pass) { nvs->saves++; if (flash_bad) return false; snprintf(nvs->spot, sizeof nvs->spot, "%s", pass); return true; }
static uint32_t dice = 1;
uint32_t esp_random(void) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return dice; }

static bool is(wifi_what w) { return wifi_state().what == w; }
static bool has_ip(const char *s) { return !strcmp(wifi_state().ip, s); }
static bool at_home(void) { return is(W_HOME) && has_ip("192.168.1.5") && joined && mode == WIFI_MODE_STA; }
static bool spot_open(void) { return is(W_SPOT) && has_ip("192.168.4.1") && up && mode == WIFI_MODE_AP; }
static void home_first(void) { boot(); run(20 * S); if (!at_home()) { printf("FAIL she never got home\n"); exit(1); } forget(); }
static void phone(int aid, bool here)
{
    phones = here ? phones | 1u << aid : phones & ~(1u << aid);
    driver((ev_t){.base = WIFI_EVENT, .id = here ? WIFI_EVENT_AP_STACONNECTED : WIFI_EVENT_AP_STADISCONNECTED, .d.phone.aid = aid}, 0);
    run(10 * MS);
}
#define CHARS "23456789abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ"
static bool easy(const char *p) { return strlen(p) == 10 && strspn(p, CHARS) == 10; }

unsigned uxTaskGetStackHighWaterMark(void *task) { if (who != EVENT || task) wrongly("the stack of another task"); return 484; }
static void t_today(void)
{
    day();
    FILE *f = fopen("wifi_today.txt", "r");
    char *was = calloc(1, sizeof trace);
    size_t n = f ? fread(was, 1, sizeof trace - 1, f) : 0;
    if (f) fclose(f);
    while (n && was[n - 1] == '\n') was[--n] = 0;
    bool same = n > 1000 && !strcmp(was, trace);
    check("switch off: every call as before, over 21 minutes with the network gone and back", same);
    if (!same) {
        size_t i = 0, l = 0;
        for (; was[i] && was[i] == trace[i]; i++) if (was[i] == '\n') l = i + 1;
        printf("     before: %.*s\n     now:    %.*s\n", (int)strcspn(was + l, "\n"), was + l, (int)strcspn(trace + l, "\n"), trace + l);
    }
    free(was);
}
static void t_on(void)
{
    home_first();
    check("at home: her address, no phones", at_home() && !wifi_state().phones && wifi_hotspot_ok());
    wifi_hotspot(true);
    check("on: says so at once, and the caller waits for nothing", is(W_SPOT_START) && has_ip("-") && !count("stop;") && !count("mode") && !count("start"));
    run(1 * S);
    check("  a second later her own network is there", spot_open() && !wifi_state().phones);
    check("  \"fifi\", WPA2 with AES only, channel 6, 2 phones, her password", !strcmp((char *)ap.ap.ssid, "fifi") && ap.ap.ssid_len == 4 && ap.ap.authmode == WIFI_AUTH_WPA2_PSK && ap.ap.pairwise_cipher == WIFI_CIPHER_TYPE_CCMP &&
          ap.ap.channel == 6 && ap.ap.max_connection == 2 && !ap.ap.ssid_hidden && !strcmp((char *)ap.ap.password, wifi_password()));
    forget(); run(3600 * S);
    check("  an hour: no search, nothing at all", spot_open() && !count("connect") && !count("config") && !count("join") && !count("start"));
    wifi_hotspot(true); run(1 * S);
    check("  on once more changes nothing", spot_open() && !count("mode") && !count("start"));
    phone(1, true); check("a phone joins", wifi_state().phones == 1);
    phone(1, true); check("  again, without having left: still one", wifi_state().phones == 1);
    phone(2, true); check("  a second one", wifi_state().phones == 2);
    phone(1, false); check("  one leaves", wifi_state().phones == 1);
    forget(); near[0] = 0; wifi_hotspot(false);
    check("off: says so at once", is(W_HOME_SEARCH) && has_ip("-") && !wifi_state().phones);
    run(26 * S);
    // one: 0.1 s + 2.5 s each; 1 s between the first five tries, then 10 s
    check("  home again with the first network, 1 s after each try, then 10 s", count("config one") == 3 && count("config two") >= 1 && strstr(trace, "config") == strstr(trace, "config one") &&
          count("join in 1000 ms") == 4 && count("join in 10000 ms") == 1 && is(W_HOME_SEARCH));
    strcpy(near, "two"); run(60 * S);
    check("  and home", at_home() && !wifi_state().phones);
    wifi_hotspot(true); run(1 * S); check("on again: no phones left over, one network interface", spot_open() && !wifi_state().phones && ap_ifs == 1);
    phone(1, true); check("  the first one is one", wifi_state().phones == 1);
}
static void t_back_alone(void)                         // her address comes while a try is still waiting its turn
{
    home_first();
    driver((ev_t){.base = WIFI_EVENT, .id = WIFI_EVENT_STA_DISCONNECTED, .d.gone.reason = 200}, 0);
    driver((ev_t){.base = IP_EVENT, .id = IP_EVENT_STA_GOT_IP, .d.ip.ip_info.ip = {{192, 168, 1, 5}}}, 300 * MS);
    run(500 * MS);
    bool waits = at_home() && count("join in 1000 ms") == 1;
    forget(); run(20 * S);
    check("home again by itself before the next try: that try asks for nothing", waits && at_home() && !count("config") && !count("connect"));
}
static void t_power(void)
{
    home_first();
    wifi_hotspot(true); run(1 * S);
    esp_wifi_set_ps(WIFI_PS_NONE);
    wifi_hotspot(false); run(20 * S);
    check("home again saves power, as after switching her on", at_home() && ps == WIFI_PS_MIN_MODEM);
    wifi_awake(); check("at home: awake for a minute", ps == WIFI_PS_NONE);
    wifi_hotspot(true); run(40 * MS); forget(); wifi_awake();
    check("  her network starting: wifi_awake() leaves the modem alone", is(W_SPOT_START) && !count("power saving") && !count("calm"));
    run(70 * S); check("  the minute from home runs out in the hotspot: the modem is left alone", spot_open() && !count("power saving"));
    forget(); wifi_awake(); run(70 * S); check("  her network on: wifi_awake() too", !count("power saving") && !count("calm"));
    wifi_hotspot(false); run(20 * S); check("  home: saves power", at_home() && ps == WIFI_PS_MIN_MODEM);
    wifi_awake(); bool awake = ps == WIFI_PS_NONE; run(59 * S); awake = awake && ps == WIFI_PS_NONE; run(2 * S);
    check("  and a minute of quick answers again", awake && ps == WIFI_PS_MIN_MODEM);
    wifi_awake(); run(1 * S); wifi_hotspot(true); run(1 * S); wifi_hotspot(false); run(20 * S); wifi_awake(); run(45 * S);
    check("  an older minute doesn't cut a new one short", at_home() && ps == WIFI_PS_NONE);
}
static void t_quick(void)
{
    home_first();
    wifi_hotspot(true); run(40 * MS); wifi_hotspot(false); run(40 * MS); check("on, off within 100 ms: says off", is(W_HOME_SEARCH));
    run(late + 200 * MS); check("  and closes it as soon as it's open", mode == WIFI_MODE_STA); run(20 * S); check("  home", at_home()); forget();
    wifi_hotspot(true); run(40 * MS); wifi_hotspot(false); run(40 * MS);
    wifi_hotspot(true); run(5 * S);
    check("on, off, on within 100 ms: her network, opened once", spot_open() && count("mode ap") == 1 && !count("mode sta"));
    forget(); wifi_hotspot(false); run(30 * MS); wifi_hotspot(true); run(30 * MS); wifi_hotspot(false); run(20 * S);
    check("off, on, off: home", at_home());
    forget();
    for (int i = 0; i < 101; i++) { wifi_hotspot(!(i & 1)); run((i * 37 % 300) * MS); }
    run(5 * S); check("100 flips at odd moments, then on: on", spot_open());
    for (int i = 0; i < 101; i++) { wifi_hotspot(i & 1); run((i * 53 % 300) * MS); }
    run(20 * S); check("  then off: home", at_home());
    wifi_hotspot(true); wifi_hotspot(false); run(5 * S); check("on and off in the same moment: she stays home", at_home());
}
static void t_search(void)
{
    near[0] = 0;
    for (int at = 0; at < 16000; at += 400) {       // every moment of a try: start, connecting, waiting 1 s, waiting 10 s
        wifi_hotspot(false);
        if (!at) boot();
        run(20 * S + at * MS);
        bool was = is(W_HOME_SEARCH) && has_ip("-");
        forget(); wifi_hotspot(true); run(2 * S);
        if (!was || !spot_open() || count("connect")) { check("on while she's searching", false); return; }
        forget(); run(30 * S);
        if (count("join") || count("connect")) { check("on while she's searching: the search ends", false); return; }
    }
    check("on while she's searching, at 40 moments: her network, and the search ends", true);
    wifi_hotspot(false); strcpy(near, "one"); run(3 * S);
    check("  off: home", at_home());
}
static void failing(const char *what, int *fault)
{
    char s[100];
    *fault = 1;
    forget(); wifi_hotspot(true); run(300 * MS);
    snprintf(s, sizeof s, "%s: she says so, and looks for home", what);
    check(s, is(W_SPOT_FAILED) && has_ip("-") && mode == WIFI_MODE_STA && !*fault);
    run(20 * S); check("  home, and she stays there", at_home() && count("mode ap") <= 1);
    wifi_hotspot(true); run(2 * S); check("  the next try works", spot_open() && ap_ifs == 1);
    wifi_hotspot(false); run(20 * S);
}
static void t_fails(void)
{
    home_first();
    failing("no memory for the interface", &no_netif);
    ap_ifs = 0;
}
static void t_fails2(void) { home_first(); failing("the interface can't be joined to the driver", &no_attach); }
static void t_fails3(void)
{
    home_first();
    failing("the mode is refused", &no_mode);
    failing("the settings are refused", &no_config);
    failing("the start fails", &no_start);
}
static void t_no_timer(void)
{
    home_first();
    no_timer = 1; wifi_hotspot(true); run(1 * S);
    check("no memory for the timer: she says so and stays home", is(W_SPOT_FAILED) && joined && !count("mode"));
    wifi_hotspot(false); check("  off: at home, as she is", at_home());
    home_gone(); run(3 * S); no_timer = 1; wifi_hotspot(true); wifi_hotspot(false); check("  the same while she's searching", is(W_HOME_SEARCH) && has_ip("-"));
    strcpy(near, "two"); run(60 * S); check("  and home", at_home());
    wifi_hotspot(true); run(2 * S); check("  the next try works", spot_open());
}
static void t_silent(void)
{
    home_first();
    silent = true; wifi_hotspot(true); run(4900 * MS); check("the start never answers: 5 s patience", is(W_SPOT_START));
    run(200 * MS); check("  then she says so", is(W_SPOT_FAILED) && mode == WIFI_MODE_STA);
    near[0] = 0; home_gone(); run(5 * S); check("  also while home isn't found yet", is(W_SPOT_FAILED));
    strcpy(near, "two"); run(60 * S); check("  and home", at_home());
    wifi_hotspot(true); run(1 * S); wifi_hotspot(false); run(10 * S); check("switched off while it doesn't answer: home, no \"didn't work\"", !is(W_SPOT_FAILED) && mode == WIFI_MODE_STA);
    run(20 * S); check("  and there", at_home());
    wifi_hotspot(true); run(1 * S); wifi_hotspot(false); run(100 * MS); wifi_hotspot(true); run(10 * S); check("off and on while it doesn't answer: \"didn't work\", once", mode == WIFI_MODE_STA && count("mode ap") == 3);
}
static void t_way_home(void)
{
    home_first();
    wifi_hotspot(true); run(1 * S);
    no_sta = 3; wifi_hotspot(false); run(1 * S); check("home WiFi doesn't start: she searches on", is(W_HOME_SEARCH));
    run(40 * S); check("  tries again until it does", at_home() && !no_sta);
    wifi_hotspot(true); run(1 * S); no_sta = 2; wifi_hotspot(false); run(1 * S); wifi_hotspot(true); run(2 * S);
    check("  switched on meanwhile: her network", spot_open());
    run(20 * S); check("  and it stays", spot_open());
}
static void t_silent_home(void)
{
    home_first();
    wifi_hotspot(true); run(1 * S);
    silent_sta = 2; wifi_hotspot(false); run(4900 * MS); check("home WiFi starts but never says so: 5 s patience", is(W_HOME_SEARCH) && count("mode sta") == 1);
    run(40 * S); check("  then again, until it does", at_home() && !silent_sta && count("mode sta") == 3);
    wifi_hotspot(true); run(1 * S); forget(); wifi_hotspot(false); run(20 * MS); wifi_hotspot(true); wifi_hotspot(false); run(20 * S);
    check("  flipped twice before it says so: not started again", at_home() && count("mode sta") == 1);
    forget(); run(600 * S); check("  and then it leaves her alone", at_home() && !count("stop") && !count("mode") && !count("connect"));
    wifi_hotspot(true); run(1 * S); silent_sta = 1; wifi_hotspot(false); run(1 * S); wifi_hotspot(true); run(1 * S);
    check("  switched on meanwhile: her network, at once", spot_open());
    forget(); run(60 * S); check("  and it stays", spot_open() && !count("mode"));
    silent = true; wifi_hotspot(false); run(20 * S); silent_sta = 1; wifi_hotspot(true); run(5200 * MS);
    check("her network and then home don't answer: she says so", is(W_SPOT_FAILED) && !silent_sta);
    run(40 * S); check("  and home", at_home());
}
static void t_no_connect(void)
{
    no_connect = 1; boot(); run(900 * MS); check("a connect fails: no standstill", is(W_HOME_SEARCH) && count("connect") == 1);
    run(400 * MS); check("  again after 1 s", count("connect") == 2);
    run(20 * S); check("  and home", at_home() && !no_connect);
    forget(); home_gone(); run(1 * MS); no_sta_config = 7; run(6 * S); strcpy(near, "two");
    check("the settings are refused: no connect with the old ones, 1 s, then 10 s between tries, the next network after three", !count("connect") &&
          count("join in 1000 ms") == 4 && count("join in 10000 ms") == 1 && count("config two") == 2 && count("config three") == 2);
    run(200 * S); check("  and home", at_home() && !no_sta_config);
    wifi_hotspot(true); run(1 * S); no_connect = 1; wifi_hotspot(false); run(30 * S); check("the same on the way home from her own network", at_home() && !no_connect);
}
static void t_update(void)
{
    home_first();
    update = true; check("an update is coming in: not ok", !wifi_hotspot_ok());
    wifi_hotspot(true); run(10 * S); check("  refused", at_home() && !count("mode") && !wifi_password()[0]);
    update = false; check("  it's through: ok", wifi_hotspot_ok());
    wifi_hotspot(true); run(1 * S); check("  and it opens", spot_open());
    update = true; wifi_hotspot(false); run(20 * S); check("  off always works", at_home());
}
static void t_full(void)
{
    home_first();
    queue_full = 7; wifi_hotspot(true); run(2 * S); check("no room in the event queue: a little later", spot_open() && !queue_full);
}
static void t_early(void)
{
    wifi_hotspot(true);
    check("before the WiFi runs: refused", !wifi_hotspot_ok() && is(W_HOME_SEARCH) && !timers_n);
    boot(); run(20 * S); check("  home as ever", at_home() && wifi_hotspot_ok());
}
static void t_trial(void)
{
    trial = true; home_first();
    check("new firmware on trial: not ok", !wifi_hotspot_ok());
    wifi_hotspot(true); run(10 * S); check("  refused", at_home() && !count("mode") && !wifi_password()[0]);
    trial = false; check("  confirmed: ok", wifi_hotspot_ok());
    wifi_hotspot(true); run(1 * S); check("  and it opens", spot_open());
}
static int room(const char *how)                 // log lines about the event task's stack, all of them, and those for this one
{
    char s[80];
    snprintf(s, sizeof s, "I hotspot %s: 484 bytes", how);
    return count("bytes of the event task's stack") == 1 && count(s) == 1;
}
static void t_room(void)
{
    home_first(); wifi_hotspot(true); run(20 * S); phone(1, true); check("on: once it's through, how much of the event task's stack was never used, one line", spot_open() && room("on"));
    forget(); wifi_hotspot(false); run(60 * S); check("  off: the same", at_home() && room("off"));
    forget(); home_gone(); run(60 * S); check("  the home WiFi goes: nothing of it", !count("stack"));
}
static void t_room2(void)
{
    home_first(); silent = true; wifi_hotspot(true); run(60 * S); check("on, and it fails: one line too", is(W_SPOT_FAILED) + at_home() && room("on, failed"));
    check("  no password in it", !strstr(trace, wifi_password()));
}
static void t_password(void)
{
    home_first();
    check("no password before the first time", !wifi_password()[0]);
    wifi_hotspot(true);
    snprintf(nvs->pass, sizeof nvs->pass, "%s", wifi_password());
    check("made at the first \"on\": 10 easy characters", easy(nvs->pass));
    run(5 * S); check("  her network starts without waiting for flash", spot_open() && !nvs->saves);
    flash_bad = true; wifi_tick(); wifi_tick(); run(1 * S); wifi_tick(); check("flash fails: not tried again at once", nvs->saves == 1);
    flash_bad = false; run(60 * S); wifi_tick(); check("  a minute later", nvs->saves == 2 && !strcmp(nvs->spot, nvs->pass));
    for (int i = 0; i < 20; i++) { run(60 * S); wifi_tick(); }
    wifi_hotspot(false); run(20 * S); wifi_hotspot(true); run(1 * S); wifi_tick();
    check("  saved once, and it stays the same", nvs->saves == 2 && !strcmp(wifi_password(), nvs->pass) && !strcmp((char *)ap.ap.password, nvs->pass));
    check("  in no log line", logs_n > 100 && !strstr(logs, nvs->pass) && !strstr(trace, nvs->pass));
}
static void t_restart(void)                     // after t_password: nvs is from there
{
    dice = 777; home_first();
    check("switched off and on: the hotspot is off", at_home() && !count("mode ap"));
    run(600 * S); check("  and stays off", at_home() && !count("mode"));
    wifi_hotspot(true); run(1 * S); wifi_tick();
    check("  the password is the same", easy(nvs->pass) && !strcmp(wifi_password(), nvs->pass) && nvs->saves == 2);
}
static void t_damaged(void)
{
    strcpy(nvs->spot, "abcdefghi0"); nvs->saves = 0; home_first();
    wifi_hotspot(true); run(1 * S); wifi_tick();
    check("a damaged one: a new one, saved", easy(wifi_password()) && nvs->saves == 1 && !strcmp(nvs->spot, wifi_password()));
}
static void t_dice(void)                        // one throw: main() looks at all of them
{
    nvs->spot[0] = 0; dice = getpid() * 2654435761u | 1; boot(); run(1 * S); wifi_hotspot(true);
    snprintf(nvs->pass, sizeof nvs->pass, "%s", wifi_password());
}

// the driver's events at once, or very late: nothing old may be taken for new
static void t_now(void) { late = 0; t_quick(); }
static void t_late(void) { late = 800 * MS; t_quick(); }
static void t_late2(void) { late = 800 * MS; t_fails3(); }
static void t_late3(void) { late = 0; t_way_home(); }

static void alone(void (*f)(void))
{
    fflush(stdout);
    int st = 0;
    if (!fork()) { bad = 0; f(); if (wrong) { printf("FAIL %d things the driver doesn't forgive\n", wrong); bad++; } fflush(stdout); _exit(bad > 100 ? 100 : bad); }
    wait(&st);
    if (!WIFEXITED(st)) printf("FAIL crashed\n");
    bad += WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}
int main(void)
{
    nvs = mmap(NULL, sizeof *nvs, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    void (*const all[])(void) = {t_today, t_on, t_back_alone, t_power, t_quick, t_search, t_fails, t_fails2, t_fails3, t_no_timer, t_silent, t_way_home, t_silent_home, t_no_connect, t_update, t_full, t_early, t_trial, t_now, t_late, t_late2, t_late3, t_room, t_room2, t_password, t_restart, t_damaged};
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) alone(all[i]);
    bool ok = true;
    char seen[256] = "", last[16] = "";
    int kinds = 0, twice = 0;
    for (int i = 0; i < 200; i++) {
        alone(t_dice);
        ok = ok && easy(nvs->pass);
        twice += !strcmp(last, nvs->pass);
        strcpy(last, nvs->pass);
        for (const char *p = last; *p; p++) if (!seen[(uint8_t)*p]++) kinds++;
    }
    check("200 passwords: all easy, all 56 characters come up, no two alike in a row", ok && kinds == (int)strlen(CHARS) && !twice);
    return bad > 100 ? 100 : bad;
}
#endif
