// What Appy may ask her, over plain HTTP: docs/APPY_LINK.md
#pragma once
#include "esp_http_server.h"
void appy_start(httpd_handle_t s);          // takes three of the server's addresses
