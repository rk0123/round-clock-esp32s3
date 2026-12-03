#pragma once

#define BOARD_NAME "retro_boy"
#define BOARD_COMPACT_INPUT 0
#define BOARD_HAS_EXTERNAL_SD 1
#define BOARD_HAS_MICROPHONE 0
#define BOARD_HAS_IMU 0
#define BOARD_HAS_RTC 0
#define BOARD_HAS_BAROMETER 0
#define BOARD_HAS_I2C 1
#define BOARD_HAS_I2C1 0
#define BOARD_HAS_I2C2 0
#define BOARD_HAS_SOFT_POWER_OFF 0

// ST7789 four-wire SPI display.
#define PIN_LCD_RST             3
#define PIN_LCD_DC              47
#define PIN_LCD_CS              14
#define PIN_LCD_BACKLIGHT       39
#define PIN_LCD_SCLK            48
#define PIN_LCD_DATA            12

// External microSD SPI bus.
#define PIN_SD_MISO             9
#define PIN_SD_MOSI             11
#define PIN_SD_CLK              13
#define PIN_SD_CS               10

// MAX98357 I2S output.
#define PIN_I2S_BCLK            41
#define PIN_I2S_LRCLK           42
#define PIN_I2S_DOUT            40
#define PIN_I2S_SD_MODE         21
#define I2S_SD_MODE_ENABLE_LEVEL 1

// Active-low keys with internal pull-ups.
#define PIN_KEY_UP              7
#define PIN_KEY_DOWN            46
#define PIN_KEY_LEFT            45
#define PIN_KEY_RIGHT           6
#define PIN_KEY_A               15
#define PIN_KEY_B               5
#define PIN_KEY_SELECT          16
#define PIN_KEY_START           17
#define PIN_KEY_MENU            8
#define PIN_KEY_OPTION          18
#define PIN_WAKE_KEY            PIN_KEY_OPTION

// Retained I2C expansion bus.
#define PIN_I2C_SCL             1
#define PIN_I2C_SDA             2

// Battery divider: BAT--100K--ADC--100K--GND.
#define PIN_BATTERY_ADC         4
#define BATTERY_ADC_CHANNEL     3
#define BATTERY_DIVIDER_NUM     2
#define BATTERY_DIVIDER_DEN     1
#define BATTERY_MIN_MV          3300
#define BATTERY_MAX_MV          4200

// ST7789 panel configuration.
#define LCD_ROTATION            90
#define LCD_PIXEL_CLOCK_HZ      (40 * 1000 * 1000)
#define LCD_GAP_X               80
#define LCD_GAP_Y               0
#define LCD_INVERT_COLOR        true
#define LCD_BACKLIGHT_PWM_HZ    20000
#define LCD_BACKLIGHT_ON_LEVEL  1
