#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "sprites.h"

/* 将 8 位 RGB 分量打包为本项目 LCD 使用的 RGB565 数值。 */
#define DISPLAY_RGB565(r, g, b) \
    ((uint16_t)((((r) & 0xF8u) << 8) | (((g) & 0xFCu) << 3) | ((b) >> 3)))

/* 统一 UI 调色板；名称表示用途，调整颜色时保持各页面语义一致。 */
#define DISPLAY_BLACK       DISPLAY_RGB565(20, 24, 37)    /* 背景和深色分割 */
#define DISPLAY_WHITE       DISPLAY_RGB565(255, 255, 255) /* 高亮文字和描边 */
#define DISPLAY_NAVY        DISPLAY_RGB565(31, 45, 79)    /* 标题栏和主正文 */
#define DISPLAY_SKY         DISPLAY_RGB565(87, 205, 255)  /* 水系和清洁提示 */
#define DISPLAY_MINT        DISPLAY_RGB565(173, 245, 207) /* 恢复、成功和选中值 */
#define DISPLAY_YELLOW      DISPLAY_RGB565(255, 220, 70)  /* 焦点和奖励强调 */
#define DISPLAY_ORANGE      DISPLAY_RGB565(255, 142, 56)  /* 警告和金币信息 */
#define DISPLAY_CORAL       DISPLAY_RGB565(255, 91, 105)  /* 危险、扣血和错误 */
#define DISPLAY_PINK        DISPLAY_RGB565(255, 133, 190) /* 心情和装饰 */
#define DISPLAY_GREEN       DISPLAY_RGB565(66, 199, 111)  /* 正常状态 */
#define DISPLAY_DARK_GREEN  DISPLAY_RGB565(27, 122, 87)   /* 浅底上的可读绿色 */
#define DISPLAY_BLUE        DISPLAY_RGB565(65, 133, 255)  /* 信息和进度 */
#define DISPLAY_PURPLE      DISPLAY_RGB565(143, 102, 224) /* 性格和收藏 */
#define DISPLAY_GRAY        DISPLAY_RGB565(152, 164, 181) /* 锁定和次要内容 */
#define DISPLAY_LIGHT_GRAY  DISPLAY_RGB565(220, 226, 234) /* 空进度槽 */
#define DISPLAY_BROWN       DISPLAY_RGB565(176, 108, 72)  /* 木材和泥土 */
#define DISPLAY_CREAM       DISPLAY_RGB565(255, 246, 214) /* 说明卡片背景 */

esp_err_t display_init(void);
void display_enter_sleep(void);
void display_begin_frame(void);
void display_present(void);
void display_set_backlight(bool enabled);
void display_set_backlight_level(uint8_t percent);

void display_clear(uint16_t color);
void display_pixel(int x, int y, uint16_t color);
void display_fill_rect(int x, int y, int width, int height, uint16_t color);
void display_rect(int x, int y, int width, int height, uint16_t color);
void display_line(int x0, int y0, int x1, int y1, uint16_t color);
void display_fill_circle(int x, int y, int radius, uint16_t color);
void display_circle(int x, int y, int radius, uint16_t color);
void display_round_rect(int x, int y, int width, int height, int radius, uint16_t color);
void display_sprite(const sprite_image_t *sprite, int x, int y, uint8_t scale);
void display_sprite_squashed(const sprite_image_t *sprite, int x, int y,
                             uint8_t scale, uint8_t height_percent);
void display_sprite_sized(const sprite_image_t *sprite, int x, int y,
                          uint8_t width_percent, uint8_t height_percent);

void display_text(int x, int y, const char *text, uint16_t color, uint8_t scale);
void display_text_center(int center_x, int y, const char *text, uint16_t color, uint8_t scale);
void display_text_right(int right_x, int y, const char *text, uint16_t color, uint8_t scale);
int display_text_width(const char *text, uint8_t scale);
int display_text_height(uint8_t scale);
bool display_copy_framebuffer(uint16_t *destination, size_t pixel_capacity);

uint16_t display_blend(uint16_t background, uint16_t foreground, uint8_t alpha);
void display_overlay_blend(uint16_t color, uint8_t alpha);
uint16_t display_stat_color(uint16_t value, uint16_t maximum);
