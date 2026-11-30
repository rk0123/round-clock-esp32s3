#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} ds3231_datetime_t;

esp_err_t ds3231_init(i2c_master_bus_handle_t bus);
bool ds3231_ready(void);
esp_err_t ds3231_read_datetime(ds3231_datetime_t *datetime);
esp_err_t ds3231_write_datetime(const ds3231_datetime_t *datetime);
esp_err_t ds3231_clear_osf(void);
esp_err_t ds3231_read_temperature_millicelsius(int16_t *temperature);
