// WiFi, http://fifi.local and updates over WiFi. Used by tools/fifi.py on the PC.
#pragma once
#include <stdbool.h>
void net_early(void);    // first thing in app_main: a new firmware nobody confirms goes back to the old one
void net_start(void);    // after link_start()
bool net_on_trial(void);  // a new firmware is running and nobody has confirmed it yet
