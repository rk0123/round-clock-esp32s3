// ============================================================
//  上游 display.h -> 本机 gfx 的垫片
//
//  上游小游戏（games/*.c）是照着 240x240 一块画布写的：坐标 0..239、
//  8px 字体、调色板宏 DISPLAY_*。本机是 360 圆屏、只有 gfx.h 这一套
//  原语，所以这里把 display_* 原样实现一遍，坐标平移到 (60,60)。
//
//  为什么不平移 + 放大 1.5 倍：240 方框的半对角 = 170 < 180，
//  1:1 居中贴进去正好整个落在圆形可视区里（四角都不会被圆玻璃切掉）；
//  放大到 360 反而会把四个角切掉，而且点阵字放大后糊。
//
//  字体映射：上游 scale=1 是 8px 字，本机最小 12 号且 12 号没有中文 ——
//  含中文的串一律走 16 号（否则整行字会静默消失），纯 ASCII 才用 12 号。
// ============================================================
#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "gfx.h"

extern "C" {
#include "display.h"
}

#define DG_OX 60
#define DG_OY 60
#define DG_W  240
#define DG_H  240

// ------------------------------------------------------------ 字体选择
static bool has_cjk(const char *s) {
  for (const unsigned char *p = (const unsigned char *)s; *p; ++p)
    if (*p >= 0x80) return true;
  return false;
}

static int shim_font(const char *s, uint8_t scale) {
  if (has_cjk(s)) return 16;                 // 12 号没有汉字，硬用等于不画
  return scale >= 3 ? 24 : (scale >= 2 ? 16 : 12);
}

// ------------------------------------------------------------ 生命周期（无操作）
esp_err_t display_init(void)                 { return ESP_OK; }
void      display_enter_sleep(void)          {}
void      display_begin_frame(void)          {}
void      display_present(void)              {}
void      display_set_backlight(bool)        {}
void      display_set_backlight_level(uint8_t) {}

// ------------------------------------------------------------ 基本图元
void display_clear(uint16_t color) {
  fillRect(DG_OX, DG_OY, DG_W, DG_H, color);
}

void display_pixel(int x, int y, uint16_t color) {
  int X = x + DG_OX, Y = y + DG_OY;
  if ((unsigned)X < 360u && (unsigned)Y < 360u) setPixel(X, Y, color);
}

void display_fill_rect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  fillRect(x + DG_OX, y + DG_OY, w, h, color);
}

void display_rect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  rect(x + DG_OX, y + DG_OY, w, h, color, 1);
}

void display_line(int x0, int y0, int x1, int y1, uint16_t color) {
  line(x0 + DG_OX, y0 + DG_OY, x1 + DG_OX, y1 + DG_OY, color, 1);
}

void display_fill_circle(int x, int y, int radius, uint16_t color) {
  fillCircle(x + DG_OX, y + DG_OY, radius, color);
}

void display_circle(int x, int y, int radius, uint16_t color) {
  circle(x + DG_OX, y + DG_OY, radius, color, 1);
}

void display_round_rect(int x, int y, int w, int h, int radius, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  fillRoundRect(x + DG_OX, y + DG_OY, w, h, radius, color);
}

// 精灵图：本机没有上游那套 sprite_image_t 素材（都在 24MB 生成资源里），
// 用到精灵的游戏先不接。占位实现让它们还能编过、不至于链接失败。
void display_sprite(const sprite_image_t *sprite, int x, int y, uint8_t scale) {
  (void)sprite; (void)x; (void)y; (void)scale;
}
void display_sprite_squashed(const sprite_image_t *sprite, int x, int y,
                             uint8_t scale, uint8_t height_percent) {
  (void)sprite; (void)x; (void)y; (void)scale; (void)height_percent;
}
void display_sprite_sized(const sprite_image_t *sprite, int x, int y,
                          uint8_t width_percent, uint8_t height_percent) {
  (void)sprite; (void)x; (void)y; (void)width_percent; (void)height_percent;
}

// ------------------------------------------------------------ 文字
// FONT16 的 ASCII 步进 10px、画布 16px：数字紧跟汉字时墨迹会咬进汉字 6px。
// 上游大量「配对 3/6 步数 12」这种中英混排，所以这里统一按段绘制：
// 连续 ASCII 一段（步进 10 + 段末补 6）、连续汉字一段（16/字）。
static int seg_width16(const char *s) {
  int total = 0;
  const char *p = s;
  while (*p) {
    bool ascii = ((unsigned char)*p < 0x80);
    int n = 0;
    while (*p) {
      if (ascii) { p++; n++; }
      else { p++; while (*p && ((unsigned char)*p & 0xC0) == 0x80) p++; n += 3; }
      if (!*p || (((unsigned char)*p < 0x80) != ascii)) break;
    }
    total += ascii ? n * 10 + 6 : (n / 3) * 16;
  }
  return total;
}

static void seg_draw16(int x, int y, const char *s, uint16_t c) {
  const char *p = s;
  while (*p) {
    bool ascii = ((unsigned char)*p < 0x80);
    char buf[72]; int n = 0;
    while (*p && n < 68) {
      buf[n++] = *p++;
      if (!ascii) { while (*p && ((unsigned char)*p & 0xC0) == 0x80 && n < 68) buf[n++] = *p++; }
      if (!*p || (((unsigned char)*p < 0x80) != ascii)) break;
    }
    buf[n] = 0;
    drawText(x, y, buf, c, 16, 1, 0);
    x += ascii ? n * 10 + 6 : (n / 3) * 16;
  }
}

void display_text(int x, int y, const char *text, uint16_t color, uint8_t scale) {
  int f = shim_font(text, scale);
  if (f == 16) { seg_draw16(x + DG_OX, y + DG_OY, text, color); return; }
  drawText(x + DG_OX, y + DG_OY, text, color, f, 1, 0);
}

void display_text_center(int center_x, int y, const char *text,
                         uint16_t color, uint8_t scale) {
  int f = shim_font(text, scale);
  if (f == 16) {
    seg_draw16(center_x + DG_OX - seg_width16(text) / 2, y + DG_OY, text, color);
    return;
  }
  drawText(center_x + DG_OX, y + DG_OY, text, color, f, 1, 1);
}

void display_text_right(int right_x, int y, const char *text,
                        uint16_t color, uint8_t scale) {
  int f = shim_font(text, scale);
  if (f == 16) {
    seg_draw16(right_x + DG_OX - seg_width16(text), y + DG_OY, text, color);
    return;
  }
  drawText(right_x + DG_OX, y + DG_OY, text, color, f, 1, 2);
}

int display_text_width(const char *text, uint8_t scale) {
  int f = shim_font(text, scale);
  return (f == 16) ? seg_width16(text) : textWidth(text, f, 1);
}

int display_text_height(uint8_t scale) {
  return scale >= 3 ? 24 : (scale >= 2 ? 16 : 12);
}

// ------------------------------------------------------------ 颜色工具
uint16_t display_blend(uint16_t bg, uint16_t fg, uint8_t alpha) {
  uint32_t br = bg >> 11, bgc = (bg >> 5) & 63, bb = bg & 31;
  uint32_t fr = fg >> 11, fgc = (fg >> 5) & 63, fb = fg & 31;
  uint32_t r = (br * (255 - alpha) + fr * alpha) / 255;
  uint32_t g = (bgc * (255 - alpha) + fgc * alpha) / 255;
  uint32_t b = (bb * (255 - alpha) + fb * alpha) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void display_overlay_blend(uint16_t color, uint8_t alpha) {
  for (int y = 0; y < DG_H; y++) {
    uint16_t *row = &FB[(y + DG_OY) * 360 + DG_OX];
    for (int x = 0; x < DG_W; x++) row[x] = display_blend(row[x], color, alpha);
  }
}

uint16_t display_stat_color(uint16_t value, uint16_t maximum) {
  if (maximum == 0) return DISPLAY_GREEN;
  uint32_t pct = (uint32_t)value * 100u / maximum;
  if (pct < 25) return DISPLAY_CORAL;
  if (pct < 55) return DISPLAY_ORANGE;
  if (pct < 85) return DISPLAY_YELLOW;
  return DISPLAY_GREEN;
}

bool display_copy_framebuffer(uint16_t *destination, size_t pixel_capacity) {
  if (destination == NULL || pixel_capacity < (size_t)DG_W * DG_H) return false;
  for (int y = 0; y < DG_H; y++)
    memcpy(destination + y * DG_W, &FB[(y + DG_OY) * 360 + DG_OX], DG_W * 2);
  return true;
}
