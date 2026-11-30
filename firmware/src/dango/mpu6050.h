#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

esp_err_t mpu6050_init(i2c_master_bus_handle_t bus);
bool mpu6050_ready(void);
esp_err_t mpu6050_read_motion(float *accel_x, float *accel_y, float *accel_z,
                              float *gyro_x, float *gyro_y, float *gyro_z);
esp_err_t mpu6050_sleep(void);
