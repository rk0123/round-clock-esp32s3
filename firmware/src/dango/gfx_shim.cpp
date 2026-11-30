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
#include "input.h"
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

// ------------------------------------------------------------ 精灵
// sprite_image_t 就是 {w, h, pixels}，像素是 RGB565、0xF81F 为透明色键
// （和上游 display_sprite() 的约定一致）。数据来自 sprites_min.c —— 只抽了
// g_sprites_dino[3][4]（主角 12 帧）和 g_sprites_scene_bg[10]（探索背景），
// 原文件 24 MB 里其余 90 多个精灵本机用不到，不编进来。
//
// 直接写 FB 而不是调 setPixel：一帧 64x64 就是 4096 次，函数调用开销太大。
static inline void shim_put(int X, int Y, uint16_t c) {
  if ((unsigned)X < 360u && (unsigned)Y < 360u) FB[Y * 360 + X] = c;
}

void display_sprite(const sprite_image_t *sprite, int x, int y, uint8_t scale) {
  if (!sprite || !sprite->pixels || scale == 0) return;
  int X0 = x + DG_OX, Y0 = y + DG_OY;
  for (int row = 0; row < sprite->height; row++) {
    const uint16_t *src = sprite->pixels + (size_t)row * sprite->width;
    for (int col = 0; col < sprite->width; col++) {
      uint16_t c = src[col];
      if (c == 0xF81Fu) continue;                  // 色键透明
      if (scale == 1) {
        shim_put(X0 + col, Y0 + row, c);
      } else {
        for (int dy = 0; dy < scale; dy++) {
          int Y = Y0 + row * scale + dy;
          for (int dx = 0; dx < scale; dx++) shim_put(X0 + col * scale + dx, Y, c);
        }
      }
    }
  }
}

// 按百分比缩放（最近邻）。上游用它把 64x64 的主角塞进 20~40px 的位置。
void display_sprite_sized(const sprite_image_t *sprite, int x, int y,
                          uint8_t width_percent, uint8_t height_percent) {
  if (!sprite || !sprite->pixels) return;
  if (width_percent == 0) width_percent = 100;
  if (height_percent == 0) height_percent = 100;
  int dw = (int)sprite->width * width_percent / 100;
  int dh = (int)sprite->height * height_percent / 100;
  if (dw <= 0 || dh <= 0) return;
  for (int dy = 0; dy < dh; dy++) {
    int sy = dy * sprite->height / dh;
    const uint16_t *src = sprite->pixels + (size_t)sy * sprite->width;
    for (int dx = 0; dx < dw; dx++) {
      uint16_t c = src[dx * sprite->width / dw];
      if (c == 0xF81Fu) continue;
      shim_put(x + DG_OX + dx, y + DG_OY + dy, c);
    }
  }
}

// 压扁：宽度按 scale 放大，高度再乘 height_percent（死亡/蹲下时用）
void display_sprite_squashed(const sprite_image_t *sprite, int x, int y,
                             uint8_t scale, uint8_t height_percent) {
  if (!sprite || !sprite->pixels || scale == 0) return;
  if (height_percent == 0) height_percent = 100;
  int dw = (int)sprite->width * scale;
  int dh = (int)sprite->height * scale * height_percent / 100;
  if (dh <= 0) return;
  for (int dy = 0; dy < dh; dy++) {
    int sy = dy * sprite->height / dh;
    const uint16_t *src = sprite->pixels + (size_t)sy * sprite->width;
    for (int dx = 0; dx < dw; dx++) {
      uint16_t c = src[dx * sprite->width / dw];
      if (c == 0xF81Fu) continue;
      shim_put(x + DG_OX + dx, y + DG_OY + dy, c);
    }
  }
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

// ------------------------------------------------------------ input 垫片
// 本机只有一个 BOOT 键，而且它是亮屏/息屏用的，不进游戏。所有按键都由
// pet_ui.h 在触摸事件里合成后直接喂给 *_handle_key()，所以轮询接口是空的。
//
// 但「按住」这一路不能空着：上游有 6 款游戏用 input_is_down() 而不是
// handle_key() 取输入（探索/幸存者/RPG 走位、弹珠台拨板、拍翅膀加速、
// 接零食左右）。触摸一次点击只产生一条 press、没有 release，这些键原本
// 形同虚设 —— 按下后按 DG_HOLD_MS 保持为真，等于「点一下走一步」。
#define DG_HOLD_MS 180
static uint16_t sHoldMask  = 0;
static uint32_t sHoldUntil = 0;

// 由 dgGameKey() 在合成按键时调用（pet_ui.h 里按 extern "C" 声明）
extern "C" void dgInputPulse(input_key_t key, uint16_t ms) {
  if (key >= INPUT_KEY_COUNT) return;
  sHoldMask  = (uint16_t)(1u << (int)key);   // 触摸不会同时按两个，后按覆盖先按
  sHoldUntil = millis() + ms;
}

esp_err_t input_init(void) { return ESP_OK; }
size_t    input_poll(input_event_t *events, size_t max_events) {
  (void)events; (void)max_events; return 0;
}
bool input_is_down(input_key_t key) {
  if (key >= INPUT_KEY_COUNT || sHoldMask == 0) return false;
  if ((int32_t)(millis() - sHoldUntil) >= 0) { sHoldMask = 0; return false; }
  return ((sHoldMask >> (int)key) & 1u) != 0;
}
bool input_any_down(void) {
  if (sHoldMask == 0) return false;
  if ((int32_t)(millis() - sHoldUntil) >= 0) { sHoldMask = 0; return false; }
  return true;
}
const char *input_key_name(input_key_t key) {
  static const char *n[INPUT_KEY_COUNT] = { "UP", "DOWN", "LEFT", "RIGHT", "A", "B",
                                            "SELECT", "START", "MENU", "OPTION" };
  return (key < INPUT_KEY_COUNT) ? n[key] : "?";
}

bool display_copy_framebuffer(uint16_t *destination, size_t pixel_capacity) {
  if (destination == NULL || pixel_capacity < (size_t)DG_W * DG_H) return false;
  for (int y = 0; y < DG_H; y++)
    memcpy(destination + y * DG_W, &FB[(y + DG_OY) * 360 + DG_OX], DG_W * 2);
  return true;
}
