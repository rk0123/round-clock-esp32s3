#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

esp_err_t bmp280_init(i2c_master_bus_handle_t bus);
bool bmp280_ready(void);
esp_err_t bmp280_read(float *pressure_pa, float *temperature_c);
