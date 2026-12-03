#pragma once

#define BOARD_NAME "dango_boy"
#define BOARD_COMPACT_INPUT 1
#define BOARD_HAS_EXTERNAL_SD 0
#define BOARD_HAS_MICROPHONE 0
#define BOARD_HAS_IMU 1
#define BOARD_HAS_RTC 1
#define BOARD_HAS_BAROMETER 1
#define BOARD_HAS_I2C 0
#define BOARD_HAS_I2C1 1
#define BOARD_HAS_I2C2 1
#define BOARD_HAS_SOFT_POWER_OFF 1
#define BOARD_HAS_CHARGE_STATUS 1

// Same 240x240 ST7789 panel family as retro_boy, with new pins.
#define PIN_LCD_RST             21
#define PIN_LCD_DC              14
#define PIN_LCD_CS              10
#define PIN_LCD_BACKLIGHT       47
#define PIN_LCD_SCLK            12
#define PIN_LCD_DATA            11

// MAX98357 I2S output. SD_MODE has an external pull-up and must be
// driven low by board_early_init() until audio playback is requested.
#define PIN_I2S_BCLK            16
#define PIN_I2S_LRCLK           17
#define PIN_I2S_DOUT            15
#define PIN_I2S_SD_MODE         42
#define I2S_SD_MODE_ENABLE_LEVEL 1

// Three active-low keys with internal pull-ups.
#define PIN_KEY_LEFT            3
#define PIN_KEY_RIGHT           18
#define PIN_KEY_OK              7
#define PIN_WAKE_KEY            PIN_KEY_OK

// I2C1 hosts the IMU. I2C2 is shared by the RTC and barometer.
#define PIN_I2C1_SDA            1
#define PIN_I2C1_SCL            2
#define BOARD_I2C1_PORT         0
#define BOARD_I2C1_CLOCK_HZ     100000
#define MPU6050_I2C_ADDRESS     0x68
#define PIN_IMU_INT             41
#define PIN_I2C2_SDA            39
#define PIN_I2C2_SCL            40
#define BOARD_I2C2_PORT         1
#define BOARD_I2C2_CLOCK_HZ     100000
#define DS3231_I2C_ADDRESS      0x68
#define BMP280_I2C_ADDRESS_PRIMARY   0x76
#define BMP280_I2C_ADDRESS_SECONDARY 0x77

// Battery divider: BAT--200K--ADC--200K--GND.
#define PIN_BATTERY_ADC         9
#define BATTERY_ADC_CHANNEL     8
#define BATTERY_DIVIDER_NUM     2
#define BATTERY_DIVIDER_DEN     1
#define BATTERY_MIN_MV          3300
#define BATTERY_MAX_MV          4200
// PWREN is pulled down externally and must be driven high for 6 seconds to
// request the power latch to turn the device off.
#define PIN_POWER_ENABLE        8

// Charger status: open-drain, low while charging, high when full or
// unplugged. The board has no external pull-up, so the firmware enables the
// internal pull-up.
#define PIN_CHARGE_STATUS       13

// Same panel settings as retro_boy.
#define LCD_ROTATION            90
#define LCD_PIXEL_CLOCK_HZ      (40 * 1000 * 1000)
#define LCD_GAP_X               80
#define LCD_GAP_Y               0
#define LCD_INVERT_COLOR        true
#define LCD_BACKLIGHT_PWM_HZ    20000
#define LCD_BACKLIGHT_ON_LEVEL  1
