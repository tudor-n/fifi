// Her WiFi: the one at home, or her own network "fifi" where there's none (the hotspot). One or the other, never both.
#pragma once
#include <stdbool.h>
// W_SPOT_FAILED: it didn't start. She's back to looking for home, and it says so until she's there or the switch is flipped again
typedef enum { W_HOME_SEARCH, W_HOME, W_SPOT_START, W_SPOT, W_SPOT_FAILED } wifi_what;
typedef struct { wifi_what what; int phones; char ip[16]; } wifi_state_t;       // ip = her address on the network she's on, "-" = none
void wifi_start(void);                      // from net_start(), after nvs_flash_init()
void wifi_hotspot(bool on);                 // returns at once. Never saved: off after a switch-on. "On" is refused while wifi_hotspot_ok() says no
bool wifi_hotspot_ok(void);                 // false = a new firmware is on trial or an update is coming in (or the WiFi isn't started yet, the first moments)
wifi_state_t wifi_state(void);
const char *wifi_password(void);            // for her own screen ONLY: never into a log or an answer. 10 characters, "" before the first wifi_hotspot(true)
void wifi_awake(void);                      // quick answers for a minute, then back to saving power
void wifi_tick(void);                       // map_task, while she stands: saves a new password (flash)
