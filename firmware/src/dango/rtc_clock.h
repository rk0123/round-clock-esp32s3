#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "esp_err.h"

esp_err_t rtc_clock_init(void);
bool rtc_clock_available(void);
bool rtc_clock_restore_system_time(void);
esp_err_t rtc_clock_read_epoch(time_t *epoch);
esp_err_t rtc_clock_store_epoch(time_t epoch);
esp_err_t rtc_clock_read_temperature_millicelsius(int16_t *temperature);
