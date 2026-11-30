#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

esp_err_t file_server_start(void);
void file_server_stop(void);
bool file_server_active(void);
bool file_server_url(char *url, size_t size);
const char *file_server_hotspot_ssid(void);
