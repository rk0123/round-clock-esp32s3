#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* Arduino ESP32 core 3.0.7 基于 IDF 5.1，没有 5.2 的 driver/i2c_master.h。
   上游只有 drivers 层用这个句柄，UI/APP 层从不解引用，所以这里退化成 void*。 */
#if defined(__has_include)
#if __has_include("driver/i2c_master.h")
#include "driver/i2c_master.h"
#else
typedef void *i2c_master_bus_handle_t;
#endif
#else
typedef void *i2c_master_bus_handle_t;
#endif

#if defined(DIGIPET_BOARD_DANGO_BOY)
#include "boards/dango_boy/board_config.h"
#else
#ifndef DIGIPET_BOARD_RETRO_BOY
#define DIGIPET_BOARD_RETRO_BOY 1
#endif
#include "boards/retro_boy/board_config.h"
#endif

#ifndef BOARD_HAS_CHARGE_STATUS
#define BOARD_HAS_CHARGE_STATUS 0
#endif

#if LCD_ROTATION != 0 && LCD_ROTATION != 90 && \
    LCD_ROTATION != 180 && LCD_ROTATION != 270
#error "LCD_ROTATION must be 0, 90, 180, or 270"
#endif

esp_err_t board_init(void);
esp_err_t board_early_init(void);
esp_err_t board_i2c1_init(void);
i2c_master_bus_handle_t board_i2c1_bus(void);
esp_err_t board_i2c2_init(void);
i2c_master_bus_handle_t board_i2c2_bus(void);
void board_set_backlight(bool enabled);
void board_set_backlight_level(uint8_t percent);
uint8_t board_get_backlight_level(void);
void board_prepare_deep_sleep(void);
void board_prepare_maintenance_sleep(void);
void board_release_deep_sleep_hold(void);
esp_err_t board_read_battery_mv(uint32_t *voltage_mv);
uint8_t board_battery_percent(uint32_t voltage_mv);
bool board_is_charging(void);
i2c_master_bus_handle_t board_i2c_bus(void);
