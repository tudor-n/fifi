#include "wifi.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "secrets.h"
#include "store.h"

#define SPOT_NAME "fifi"
#define SPOT_IP "192.168.4.1"                           // ESP-IDF's own default for an access point
#define PATIENCE (5 * 1000000LL)
#define EV_CHANGE (WIFI_EVENT_MAX + 1)                  // from wake() to on_event(): look at the switch
static const char *TAG = "net";
static const struct { const char *ssid, *pass; } nets[] = WIFI_NETWORKS;
#define N_NETS (sizeof nets / sizeof nets[0])

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED; // st is written by the event task (and once by a failed wifi_hotspot()), read by all
static wifi_state_t st = {.ip = "-"};
static bool want, ready;                                // want = the switch
static bool spot(wifi_what w) { return w == W_SPOT_START || w == W_SPOT; }
static void put(wifi_what w, const char *ip)
{
    portENTER_CRITICAL(&mux);
    st.what = w;
    st.phones = 0;
    strlcpy(st.ip, ip, sizeof st.ip);
    portEXIT_CRITICAL(&mux);
}

// ---- home: keeps trying forever, all known networks in turn ----
static esp_timer_handle_t retry_t, calm_t;
static unsigned net_i, fails;
static bool sta_up;                                     // seen its start: what comes before is left over from the last time
#define APART __attribute__((noinline))                 // the event task has 2.3 KB of stack: no wifi_config_t on it while something is logged
static APART esp_err_t ask(void)
{
    wifi_config_t c = {0};
    strncpy((char *)c.sta.ssid, nets[net_i].ssid, sizeof c.sta.ssid);
    strncpy((char *)c.sta.password, nets[net_i].pass, sizeof c.sta.password);
    c.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    c.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    c.sta.pmf_cfg.capable = true;
    esp_err_t e = esp_wifi_set_config(WIFI_IF_STA, &c);
    return e == ESP_OK ? esp_wifi_connect() : e;
}
static inline __attribute__((always_inline)) void missed(int reason)      // not joined: again a little later, after three times the next network
{
    if (++fails % 3 == 0) net_i = (net_i + 1) % N_NETS;
    ESP_LOGW(TAG, "WiFi lost / not joined, reason %d, try %u", reason, fails);
    esp_timer_stop(retry_t);
    esp_timer_start_once(retry_t, (fails < 5 ? 1 : 10) * 1000000LL);
}
static void join(void *a)
{
    if (spot(st.what) || st.what == W_HOME) return;     // the timer was just going off as she left, or as she got home
    esp_err_t e = ask();
    if (e != ESP_OK) missed(e);                         // no event comes for this one
}
// power saving is the home WiFi's business: in her own network, and on the way into it, the modem is left alone
static void calm(void *a) { if (!spot(st.what)) esp_wifi_set_ps(WIFI_PS_MIN_MODEM); }
void wifi_awake(void)
{
    if (spot(st.what)) return;
    esp_wifi_set_ps(WIFI_PS_NONE);
    esp_timer_stop(calm_t);
    esp_timer_start_once(calm_t, 60 * 1000000LL);
}

// ---- home <-> her own network. All of it in the event task: wifi_hotspot() only sets want and wakes it ----
static esp_timer_handle_t step_t;                       // made with the first "on", like the password and the interface: at home nothing is different
static const char *flipped;                              // the switch that's under way, or that failed
static int64_t until;                                   // what she's starting, her network or the home WiFi, has to be there by then
static void wake(void *a)
{
    if (esp_event_post(WIFI_EVENT, EV_CHANGE, NULL, 0, 0) != ESP_OK) esp_timer_start_once(step_t, 50000);      // the queue is full
}
static void wake_in(int64_t us)
{
    esp_timer_stop(step_t);
    esp_timer_start_once(step_t, us);
}
static void home(void)
{
    sta_up = false;
    until = esp_timer_get_time() + PATIENCE;            // no start event by then, or no start at all: change() comes here again
    wake_in(PATIENCE);
    if (want) wake_in(0);                               // flipped just now: that wake-up may have been the one replaced
    esp_timer_stop(retry_t);
    esp_wifi_stop();
    net_i = fails = 0;
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_start() != ESP_OK) ESP_LOGE(TAG, "the home WiFi didn't start, again in 5 s");
    calm(NULL);
}
static void failed(const char *why)
{
    flipped = "on, failed";
    ESP_LOGE(TAG, "her own network didn't start: %s", why);
    portENTER_CRITICAL(&mux);
    st = (wifi_state_t){want ? W_SPOT_FAILED : W_HOME_SEARCH, 0, "-"};
    want = false;
    portEXIT_CRITICAL(&mux);
    home();
}
static esp_err_t spot_interface(void)                   // not esp_netif_create_default_wifi_ap(): that one restarts her when there's no memory
{
    static esp_netif_t *ap;
    if (ap) return ESP_OK;
    const esp_netif_config_t c = ESP_NETIF_DEFAULT_WIFI_AP();
    esp_netif_t *n = esp_netif_new(&c);
    if (!n) return ESP_ERR_NO_MEM;
    esp_err_t e = esp_netif_attach_wifi_ap(n);
    if (e == ESP_OK) e = esp_wifi_set_default_wifi_ap_handlers();
    if (e == ESP_OK) ap = n;
    else esp_netif_destroy_default_wifi(n);
    return e;
}
static APART esp_err_t spot_config(void)
{
    wifi_config_t c = {.ap = {.ssid = SPOT_NAME, .ssid_len = strlen(SPOT_NAME), .channel = 6, .authmode = WIFI_AUTH_WPA2_PSK, .max_connection = 2,
                              .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP}};       // left at 0 it also takes the old TKIP
    strlcpy((char *)c.ap.password, wifi_password(), sizeof c.ap.password);
    return esp_wifi_set_config(WIFI_IF_AP, &c);
}
static void open_spot(void)
{
    flipped = "on";
    ESP_LOGI(TAG, "leaving the WiFi, opening her own network");
    put(W_SPOT_START, "-");
    until = esp_timer_get_time() + PATIENCE;
    esp_timer_stop(retry_t);
    esp_wifi_stop();
    esp_err_t e = spot_interface();
    if (e == ESP_OK) e = esp_wifi_set_mode(WIFI_MODE_AP);
    if (e == ESP_OK) e = spot_config();
    if (e == ESP_OK) e = esp_wifi_start();
    if (e == ESP_OK) wake_in(PATIENCE);
    else failed(esp_err_to_name(e));
}
static APART void change(void)
{
    int64_t left = until - esp_timer_get_time();
    if (st.what == W_SPOT_START) {                      // under way: a flip waits for its end
        if (left > 0) wake_in(left);
        else failed("no answer");
    } else if (want && st.what != W_SPOT) open_spot();
    else if (!want && st.what == W_SPOT) {
        flipped = "off";
        ESP_LOGI(TAG, "closing her own network");
        put(W_HOME_SEARCH, "-");
        home();
    } else if (st.what != W_SPOT && !sta_up) {          // on the way home
        if (left > 0) wake_in(left);
        else home();
    }
}

static void room(void)                                  // it's over: how near this task came to the end of its 2.3 KB so far
{
    if (flipped) ESP_LOGI(TAG, "hotspot %s: %u bytes of the event task's stack never used", flipped, (unsigned)uxTaskGetStackHighWaterMark(NULL));
    flipped = NULL;
}
static void on_event(void *a, esp_event_base_t base, int32_t id, void *data)
{
    static uint32_t here;                               // a bit for each phone
    bool at_home = !spot(st.what);
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START && at_home) { sta_up = true; join(NULL); room(); }
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED && at_home && sta_up) {
        put(st.what == W_SPOT_FAILED ? W_SPOT_FAILED : W_HOME_SEARCH, "-");
        missed(((wifi_event_sta_disconnected_t *)data)->reason);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP && at_home && sta_up) {
        char ip[16];
        fails = 0;
        snprintf(ip, sizeof ip, IPSTR, IP2STR(&((ip_event_got_ip_t *)data)->ip_info.ip));
        put(W_HOME, ip);
        ESP_LOGI(TAG, "WiFi up, %s = http://fifi.local", ip);
    } else if (base == WIFI_EVENT && id == EV_CHANGE) change();
    else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START && st.what == W_SPOT_START) {
        here = 0;
        put(W_SPOT, SPOT_IP);
        ESP_LOGI(TAG, "her own network is up, http://" SPOT_IP);
        room();
        if (!want) wake_in(0);                          // flipped meanwhile. Not from in here: mDNS's handler for this event comes after this one
    } else if (base == WIFI_EVENT && (id == WIFI_EVENT_AP_STACONNECTED || id == WIFI_EVENT_AP_STADISCONNECTED) && st.what == W_SPOT) {
        if (id == WIFI_EVENT_AP_STACONNECTED) here |= 1u << (((wifi_event_ap_staconnected_t *)data)->aid & 31);
        else here &= ~(1u << (((wifi_event_ap_stadisconnected_t *)data)->aid & 31));
        portENTER_CRITICAL(&mux);
        st.phones = __builtin_popcount(here);
        portEXIT_CRITICAL(&mux);
        ESP_LOGI(TAG, "phones on her own network: %d", st.phones);
    }
}

// ---- her password: made once, from the chip's random numbers ----
static const char EASY[] = "23456789abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ";      // no 0 O o, 1 l I
static char pass[11];
static bool unsaved;
static bool easy(const char *p) { return strlen(p) == 10 && strspn(p, EASY) == 10; }
const char *wifi_password(void) { return pass; }
void wifi_tick(void)
{
    static int64_t again;
    if (!unsaved || esp_timer_get_time() < again) return;
    if (store_spot_save(pass)) unsaved = false;
    else again = esp_timer_get_time() + 60 * 1000000LL;
}

// ---- the switch ----
bool wifi_hotspot_ok(void) { return ready && !net_on_trial() && !net_updating(); }       // on trial: nobody could confirm it from the PC, she'd fall back to the old one
void wifi_hotspot(bool on)
{
    if (on && !wifi_hotspot_ok()) { ESP_LOGW(TAG, "her own network: not now"); return; }
    if (!step_t) {
        const esp_timer_create_args_t a = {.callback = wake, .name = "hotspot"};
        if (!on) {                                      // never was on. If that had failed (below), that's over now
            portENTER_CRITICAL(&mux);
            if (st.what == W_SPOT_FAILED) st.what = st.ip[0] == '-' ? W_HOME_SEARCH : W_HOME;
            portEXIT_CRITICAL(&mux);
            return;
        }
        if (esp_timer_create(&a, &step_t) != ESP_OK) {
            ESP_LOGE(TAG, "her own network: no memory");
            portENTER_CRITICAL(&mux);
            st.what = W_SPOT_FAILED;
            portEXIT_CRITICAL(&mux);
            return;
        }
    }
    if (on && !pass[0]) {
        for (int i = 0; i < 10; i++) pass[i] = EASY[esp_random() % (sizeof EASY - 1)];
        unsaved = true;
    }
    portENTER_CRITICAL(&mux);
    want = on;
    portEXIT_CRITICAL(&mux);
    wake_in(0);
}
wifi_state_t wifi_state(void)
{
    portENTER_CRITICAL(&mux);
    wifi_state_t s = st;
    bool w = want;
    portEXIT_CRITICAL(&mux);
    if (w != spot(s.what)) s = (wifi_state_t){w ? W_SPOT_START : W_HOME_SEARCH, 0, "-"};       // just flipped: what she's about to do
    return s;
}

void wifi_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_set_hostname(esp_netif_create_default_wifi_sta(), "fifi");
    const esp_timer_create_args_t a = {.callback = join, .name = "join"}, c = {.callback = calm, .name = "calm"};
    ESP_ERROR_CHECK(esp_timer_create(&a, &retry_t));
    ESP_ERROR_CHECK(esp_timer_create(&c, &calm_t));
    wifi_init_config_t w = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&w));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    if (!store_spot_load(pass) || !easy(pass)) pass[0] = 0;
    until = esp_timer_get_time() + PATIENCE;
    ready = true;
}
