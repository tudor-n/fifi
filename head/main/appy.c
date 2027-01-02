#include "appy.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include "battery.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "link.h"
#include "load.h"
#include "map.h"
#include "step.h"

#define ASK_BYTES 1024
#define BODY_US 2000000             // and a read waits 1 s at most
#define OUT_MAX (LOAD_JSON_MAX + 400)
static const char *TAG = "appy";

static esp_err_t answer(httpd_req_t *r, const char *status, const char *s, int n)
{
    httpd_resp_set_status(r, status);
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_send(r, s, n);
}
static esp_err_t no(httpd_req_t *r, const char *status, const char *why)        // Appy reads "result" out. Closes the socket: nothing unread stays in it
{
    char s[120];
    ESP_LOGW(TAG, "%s: %s", r->uri, why);
    httpd_resp_set_hdr(r, "Connection", "close");
    answer(r, status, s, snprintf(s, sizeof s, "{\"ok\":false,\"result\":\"%s\"}", why));
    return ESP_FAIL;
}
// a browser says which website a request comes from, Appy doesn't: a page the owner visits can't change what's in her
static bool website(httpd_req_t *r) { return httpd_req_get_hdr_value_len(r, "Origin") > 0; }

static esp_err_t h_state(httpd_req_t *r)
{
    if (website(r)) return no(r, "403 Forbidden", "not for websites");
    char *s = heap_caps_malloc(OUT_MAX, MALLOC_CAP_SPIRAM), pc[8] = "null";
    if (!s) return no(r, "500 Internal Server Error", "no memory");
    body_t b = link_body();
    bool moves = link_moving(b), busy = moves || map_info().nav == NAV_GOING;
    if (b.online && b.mv > 3000) snprintf(pc, sizeof pc, "%d", battery_percent());
    // live false: she takes no orders from Appy yet (/appy/say)
    int n = snprintf(s, 400, "{\"live\":false,\"awake\":%s,\"limp\":%s,\"arm\":\"%s\",\"page_open\":true,\"busy\":%s,\"moving\":%s,"
                     "\"voice_mode\":null,\"appy_mode\":null,\"seq\":0,\"battery_pct\":%s,\"charging\":%s,\"docked\":%s,",
                     b.online ? "true" : "false", moves ? "false" : "true", b.online ? "up" : "lost", busy ? "true" : "false", moves ? "true" : "false",
                     pc, b.online && b.mv > 3000 && battery_charging() ? "true" : "false", b.online && b.state == ST_DOCKED ? "true" : "false");
    n += load_appy(s + n, OUT_MAX - n - 1);
    s[n++] = '}';
    esp_err_t e = answer(r, "200 OK", s, n);
    heap_caps_free(s);
    return e;
}
static esp_err_t h_load(httpd_req_t *r)
{
    if (website(r)) return no(r, "403 Forbidden", "not for websites");
    if (r->content_len > ASK_BYTES) return no(r, "413 Payload Too Large", "too much at once");
    const struct timeval t = {.tv_sec = 1};         // one server task: a phone's Stop would wait for a body that doesn't come
    setsockopt(httpd_req_to_sockfd(r), SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    char *s = heap_caps_malloc(ASK_BYTES + OUT_MAX, MALLOC_CAP_SPIRAM), *out = s + ASK_BYTES;
    if (!s) return no(r, "500 Internal Server Error", "no memory");
    int64_t till = esp_timer_get_time() + BODY_US;
    for (size_t p = 0; p < r->content_len;) {
        int k = httpd_req_recv(r, s + p, r->content_len - p);
        if (k <= 0 || esp_timer_get_time() > till) { heap_caps_free(s); return no(r, "400 Bad Request", "the message was cut off"); }
        p += k;
    }
    int n = load_apply(s, r->content_len, out, OUT_MAX);
    esp_err_t e = n ? answer(r, "200 OK", out, n) : no(r, "400 Bad Request", "it takes lists of names, in and out, up to 16 each");
    heap_caps_free(s);
    return e;
}
static esp_err_t h_stop(httpd_req_t *r)             // as the phone's Stop
{
    if (website(r)) return no(r, "403 Forbidden", "not for websites");
    map_stop();
    step_stop();
    link_drive(0, 0, 255);
    link_send(CMD_STOP, 0);
    static const char OK[] = "{\"ok\":true,\"result\":\"stopped\"}";
    return answer(r, "200 OK", OK, sizeof OK - 1);
}
void appy_start(httpd_handle_t s)
{
    static const httpd_uri_t u[] = {
        {.uri = "/appy/state", .method = HTTP_GET, .handler = h_state},
        {.uri = "/appy/load", .method = HTTP_POST, .handler = h_load},
        {.uri = "/appy/stop", .method = HTTP_POST, .handler = h_stop},
    };
    for (size_t i = 0; i < sizeof u / sizeof u[0]; i++) ESP_ERROR_CHECK(httpd_register_uri_handler(s, &u[i]));
}
