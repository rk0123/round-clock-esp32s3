// ============================================================
//  上游 display.h -> 本机 360 圆屏的垫片（v3.8：1.5 倍全屏）
//
//  上游（digipet_-esp32 / dango_boy 板）是 240x240 方屏、Unifont 16px 点阵字、
//  一套 pt 固定的 UI 排版。本机是 360 圆屏，所以这里让上游**原样**画在
//  一块 240x240 的画布上，present 时再按 1.5 倍最近邻放大铺满 360，
//  圆外（r>180）填底色。这样上游的每一个像素、每一个字形、每一处间距
//  都和原版一致，只是整体放大了 50% —— 没有任何"重新排版"。
//
//  为什么要有画布而不是直接放大坐标：
//    · 矩形边界 ×1.5 之后相邻矩形会出现 1px 缝；
//    · 点阵字按 1.5 倍算步进会把笔画挤成不均匀的宽窄。
//  统一画布 + 整屏放大，图形和文字用同一套映射，不会互相错位。
//
//  字体不再映射到本机的 12/16 号字库 —— 用上游自带的 g_font_cn（Unifont 16px，
//  中文 16x16、ASCII 8x16），这是"1:1 复刻"的前提。
// ============================================================
#include <Arduino.h>
#include <math.h>
#include <string.h>

extern "C" {
#include <esp_heap_caps.h>
}

#include "gfx.h"

extern "C" {
#include "display.h"
#include "font.h"
#include "input.h"
}

#define DG_W 240
#define DG_H 240
#define DG_OX 60
#define DG_OY 60
#define DG_SW 360
#define DG_FONT_CELL 16
// v3.9：上游按 8~10px 的 ASCII 字模排版（19px 行高里文字从 +5 起、卡片只留 48 高），
// 我们的中文字模是 16px 满格，照抄坐标就会出现"字整体靠下、最后一行压出白卡片"。
// 全屏统一上移 2px，等于把上游原本的行内垂直居中还原回来：
//   19px 行 +5 → +3，正好 3..18 落在框内；17px 页签 +3 → +1；
//   48 高卡片里的第三行也不再越过下边（详见 care_ui.c 的卡片加高）。
// 只动文字落点，所有容器、图标、背景一个像素没改。
#define DG_TEXT_DY (-2)
#define DG_SCALE_DEFAULT 100

// 240 方画布在 360 圆屏上怎么摆：缩放百分比 + 居中。
// 用百分比而不是固定倍数，是因为主页和子页要的比例不一样（见 dgCanvasScale100）。
// sMapX[x] = 目标 x 对应的源 x（最近邻，整数除法）。
static uint16_t sMapX[DG_SW];
static int16_t  sRowL[DG_SW], sRowR[DG_SW];   // 每行圆内的 x 起止（闭区间）
static int      sMapScale = -1;
static bool     sMapReady = false;
static uint16_t *sCanvas = nullptr;

// 圆内能放下的最大正方形是 360/√2 ≈ 254 边 —— 240 的方画布最多只能放大到 106%。
// 再往大就是靠"切掉四个角"换来的，主页的页眉和底部图标行立刻被圆边咬掉。
// 所以这里上限取 110（四角各切掉一两个像素的背景，功能元素全部保留），
// 剩下的外圈整片让给虚拟按键。
static void map_ensure(int scale100) {
  if (sMapReady && sMapScale == scale100) return;
  const int cw = (DG_W * scale100) / 100;
  const int ox = (DG_SW - cw) / 2;
  for (int x = 0; x < DG_SW; x++) {
    const int sx = ((x - ox) * 100) / scale100;
    sMapX[x] = (uint16_t)(sx < 0 ? 0 : (sx >= DG_W ? DG_W - 1 : sx));
  }
  if (!sMapReady) {
    for (int y = 0; y < DG_SW; y++) {
      const int dy = y - 180;
      const int t = 180 * 180 - dy * dy;
      if (t <= 0) { sRowL[y] = 1; sRowR[y] = 0; continue; }   // 空区间
      const int dx = (int)sqrtf((float)t);
      sRowL[y] = (int16_t)(180 - dx);
      sRowR[y] = (int16_t)(180 + dx);
    }
  }
  sMapScale = scale100;
  sMapReady = true;
}

static bool canvas_ensure(void) {
  if (sCanvas) return true;
  sCanvas = (uint16_t *)heap_caps_malloc((size_t)DG_W * DG_H * 2, MALLOC_CAP_SPIRAM);
  if (!sCanvas) {
    Serial.println("[DG] canvas alloc failed");
    return false;
  }
  for (int i = 0; i < DG_W * DG_H; i++) sCanvas[i] = DISPLAY_BLACK;
  map_ensure(DG_SCALE_DEFAULT);
  return true;
}

// ------------------------------------------------------------ 生命周期
esp_err_t display_init(void) { canvas_ensure(); return ESP_OK; }
void      display_enter_sleep(void) {}
void      display_begin_frame(void) {}
void      display_set_backlight(bool) {}
void      display_set_backlight_level(uint8_t) {}

// 画布怎么落到屏上：按 dgCanvasScale100 把 240 方画布居中缩放，
// 圆内、画布之外的整片区域刷机身色 —— 那片就是虚拟按键的位置。
//   100 = 其它页（选蛋/状态/商店/街机/游戏…）：1:1 居中，外圈 60px
//   110 = 主页：放大到 264，外圈 48px（再多就会切掉页眉和底部图标行）
extern "C" int dgCanvasScale100 = DG_SCALE_DEFAULT;

// 电视机外壳色：和按键层里用的机身色一致
#define DG_BODY 0x1083          // COL(16,18,26)

void display_present(void) {
  if (!sCanvas || !FB) return;
  int sc = dgCanvasScale100;
  if (sc < 100) sc = 100;
  if (sc > 150) sc = 150;
  map_ensure(sc);

  const int cw = (DG_W * sc) / 100;
  const int ch = (DG_H * sc) / 100;
  const int ox = (DG_SW - cw) / 2;
  const int oy = (DG_SW - ch) / 2;

  // ---- 四角小圆角（v3.10）
  // 主页把画布放大到 264，方形四角顶点到圆心 132√2≈186.7 > 180，本来就被圆玻璃
  // 斜切掉一两个像素，看上去像"缺角"。这里主动把落屏区域收成圆角矩形，圆角外侧
  // 填机身色 —— 四个角就变成干净的圆弧，和圆屏过渡。
  // 半径下限：(132-R)·√2 + R ≤ 180  →  R ≥ 16.1；取 18 保证整段圆角弧都落在窗内。
  // 方框模式（sc==100，240 见方在 60..300）四角本来完整落在圆内，且外圈有电视框线，
  // 不收圆角，保持直角。
  const bool round = (sc > 100);
  const int CR = 18;

  for (int y = 0; y < DG_SW; y++) {
    uint16_t *dst = FB + (size_t)y * DG_SW;
    const int l = sRowL[y], r = sRowR[y];
    // C 的整数除法向零截断：y<oy 时 (y-oy)*100/sc 会算成 0，把画布第 0 行
    // 重复画到画布上方一条（y=47 整行），圆角就在这里被一条横线截断。显式排除。
    int sy = (y < oy) ? -1 : ((y - oy) * 100) / sc;
    if (sy >= DG_H) sy = DG_H;
    int inset = 0;
    if (round) {
      int d = y - oy, db = (oy + ch - 1) - y;      // 距上边 / 下边
      int m = d < db ? d : db;
      if (m < CR && m >= 0) {
        const int t = CR - m;
        inset = CR - (int)sqrtf((float)(CR * CR - t * t));
      }
    }
    const int xl = ox + inset, xrr = ox + cw - inset;
    if (sy < 0 || sy >= DG_H) {                 // 这一行整个在画布之外
      for (int x = 0; x < DG_SW; x++) dst[x] = (x < l || x > r) ? 0 : DG_BODY;
      continue;
    }
    const uint16_t *src = sCanvas + (size_t)sy * DG_W;
    for (int x = 0; x < DG_SW; x++) {
      if (x < l || x > r)      { dst[x] = 0; continue; }       // 圆外
      if (x < xl || x >= xrr)  { dst[x] = DG_BODY; continue; } // 画布外 / 圆角外
      dst[x] = src[sMapX[x]];
    }
  }
}

// ------------------------------------------------------------ 基本图元
void display_clear(uint16_t color) {
  if (!canvas_ensure()) return;
  for (int i = 0; i < DG_W * DG_H; i++) sCanvas[i] = color;
}

void display_pixel(int x, int y, uint16_t color) {
  if ((unsigned)x >= DG_W || (unsigned)y >= DG_H || !canvas_ensure()) return;
  sCanvas[(size_t)y * DG_W + x] = color;
}

void display_fill_rect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0 || !canvas_ensure()) return;
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w; if (x1 > DG_W) x1 = DG_W;
  int y1 = y + h; if (y1 > DG_H) y1 = DG_H;
  for (int yy = y0; yy < y1; yy++) {
    uint16_t *row = sCanvas + (size_t)yy * DG_W;
    for (int xx = x0; xx < x1; xx++) row[xx] = color;
  }
}

void display_rect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  display_fill_rect(x, y, w, 1, color);
  display_fill_rect(x, y + h - 1, w, 1, color);
  display_fill_rect(x, y, 1, h, color);
  display_fill_rect(x + w - 1, y, 1, h, color);
}

void display_line(int x0, int y0, int x1, int y1, uint16_t color) {
  if (!canvas_ensure()) return;
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    display_pixel(x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void display_fill_circle(int x, int y, int radius, uint16_t color) {
  if (radius <= 0 || !canvas_ensure()) return;
  const int r2 = radius * radius;
  int y0 = y - radius, y1 = y + radius;
  if (y0 < 0) y0 = 0;
  if (y1 >= DG_H) y1 = DG_H - 1;
  for (int yy = y0; yy <= y1; yy++) {
    const int dy = yy - y;
    const int t = r2 - dy * dy;
    if (t < 0) continue;
    const int dx = (int)sqrtf((float)t);
    int xa = x - dx, xb = x + dx;
    if (xa < 0) xa = 0;
    if (xb >= DG_W) xb = DG_W - 1;
    uint16_t *row = sCanvas + (size_t)yy * DG_W;
    for (int xx = xa; xx <= xb; xx++) row[xx] = color;
  }
}

void display_circle(int x, int y, int radius, uint16_t color) {
  if (radius <= 0 || !canvas_ensure()) return;
  int px = radius, py = 0, err = 1 - radius;
  while (px >= py) {
    display_pixel(x + px, y + py, color); display_pixel(x + py, y + px, color);
    display_pixel(x - py, y + px, color); display_pixel(x - px, y + py, color);
    display_pixel(x - px, y - py, color); display_pixel(x - py, y - px, color);
    display_pixel(x + py, y - px, color); display_pixel(x + px, y - py, color);
    py++;
    if (err < 0) err += 2 * py + 1;
    else { px--; err += 2 * (py - px) + 1; }
  }
}

// 上游算法原样搬过来（圆角矩形由三段直边 + 上下两条弧扫描线拼成）
void display_round_rect(int x, int y, int width, int height, int radius, uint16_t color) {
  if (width <= 0 || height <= 0 || radius < 0) return;
  if (radius * 2 > width) radius = width / 2;
  if (radius * 2 > height) radius = height / 2;
  if (radius <= 0) { display_fill_rect(x, y, width, height, color); return; }
  display_fill_rect(x + radius, y, width - radius * 2, height, color);
  display_fill_rect(x, y + radius, width, height - radius * 2, color);
  const int radius_sq = radius * radius;
  for (int yy = 0; yy < radius; ++yy) {
    const int dy = radius - yy;
    const int dx = (int)sqrtf((float)(radius_sq - dy * dy));
    const int inset = radius - dx;
    display_fill_rect(x + inset, y + yy, width - inset * 2, 1, color);
    display_fill_rect(x + inset, y + height - 1 - yy, width - inset * 2, 1, color);
  }
}

// ------------------------------------------------------------ 精灵
// 像素数据由 sprites_init() 解压到 PSRAM，0xF81F 是透明色键。
void display_sprite(const sprite_image_t *sprite, int x, int y, uint8_t scale) {
  if (!sprite || !sprite->pixels || scale == 0 || !canvas_ensure()) return;
  for (int sy = 0; sy < sprite->height; ++sy) {
    for (int sx = 0; sx < sprite->width; ++sx) {
      uint16_t c = sprite->pixels[(size_t)sy * sprite->width + sx];
      if (c == 0xF81F) continue;
      if (scale == 1) display_pixel(x + sx, y + sy, c);
      else display_fill_rect(x + sx * scale, y + sy * scale, scale, scale, c);
    }
  }
}

void display_sprite_squashed(const sprite_image_t *sprite, int x, int y,
                             uint8_t scale, uint8_t height_percent) {
  if (!sprite || !sprite->pixels || scale == 0 || height_percent == 0) return;
  if (height_percent > 100) height_percent = 100;
  int dh = (int)sprite->height * height_percent / 100;
  if (dh < 1) dh = 1;
  for (int dy = 0; dy < dh; ++dy) {
    int sy = dy * sprite->height / dh;
    for (int sx = 0; sx < sprite->width; ++sx) {
      uint16_t c = sprite->pixels[(size_t)sy * sprite->width + sx];
      if (c == 0xF81F) continue;
      if (scale == 1) display_pixel(x + sx, y + dy, c);
      else display_fill_rect(x + sx * scale, y + dy * scale, scale, scale, c);
    }
  }
}

void display_sprite_sized(const sprite_image_t *sprite, int x, int y,
                          uint8_t width_percent, uint8_t height_percent) {
  if (!sprite || !sprite->pixels || width_percent == 0 || height_percent == 0) return;
  if (width_percent > 100) width_percent = 100;
  if (height_percent > 100) height_percent = 100;
  int dw = (int)sprite->width * width_percent / 100;
  int dh = (int)sprite->height * height_percent / 100;
  if (dw < 1) dw = 1;
  if (dh < 1) dh = 1;
  for (int dy = 0; dy < dh; ++dy) {
    int sy = dy * sprite->height / dh;
    for (int dx = 0; dx < dw; ++dx) {
      uint16_t c = sprite->pixels[(size_t)sy * sprite->width + dx * sprite->width / dw];
      if (c != 0xF81F) display_pixel(x + dx, y + dy, c);
    }
  }
}

// ------------------------------------------------------------ 文字（上游 Unifont 16px）
static uint32_t utf8_next(const char **cursor) {
  const uint8_t *s = (const uint8_t *)*cursor;
  if (*s == 0) return 0;
  uint32_t cp;
  if (s[0] < 0x80) { cp = s[0]; *cursor += 1; }
  else if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
    cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F); *cursor += 2;
  } else if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
    cp = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    *cursor += 3;
  } else if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 &&
             (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
    cp = ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) |
         ((uint32_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3F);
    *cursor += 4;
  } else { cp = '?'; *cursor += 1; }
  return cp;
}

static const pixel_glyph16_t *glyph_for(uint32_t codepoint) {
  const pixel_glyph16_t *g = font_cn_find(codepoint);
  return g ? g : font_cn_find('?');
}

static int glyph_render_width(const pixel_glyph16_t *glyph, uint8_t scale) {
  return glyph->width * scale;
}

void display_text(int x, int y, const char *text, uint16_t color, uint8_t scale) {
  if (!text || scale == 0 || !canvas_ensure()) return;
  y += DG_TEXT_DY;                       // 全局垂直校正，见 DG_TEXT_DY 的注释
  const char *cursor = text;
  int cursor_x = x;
  const int cell_height = DG_FONT_CELL * scale;
  while (*cursor) {
    uint32_t cp = utf8_next(&cursor);
    if (cp == '\n') { cursor_x = x; y += cell_height; continue; }
    const pixel_glyph16_t *g = glyph_for(cp);
    if (!g) continue;
    const int gh = 16 * scale;
    const int rw = glyph_render_width(g, scale);
    const int sw = g->width * scale;
    for (int row = 0; row < gh; ++row) {
      uint16_t bits = g->rows[row / scale];
      for (int col = 0; col < rw; ++col) {
        int source_col = col * sw / rw;
        if (bits & (1u << (g->width - 1 - source_col / scale))) {
          display_pixel(cursor_x + col, y + row, color);
        }
      }
    }
    cursor_x += rw + scale;
  }
}

void display_text_center(int center_x, int y, const char *text, uint16_t color, uint8_t scale) {
  display_text(center_x - display_text_width(text, scale) / 2, y, text, color, scale);
}

void display_text_right(int right_x, int y, const char *text, uint16_t color, uint8_t scale) {
  display_text(right_x - display_text_width(text, scale), y, text, color, scale);
}

int display_text_width(const char *text, uint8_t scale) {
  if (!text || scale == 0) return 0;
  int width = 0, line_width = 0;
  const char *cursor = text;
  while (*cursor) {
    uint32_t cp = utf8_next(&cursor);
    if (cp == '\n') { if (line_width > width) width = line_width; line_width = 0; continue; }
    const pixel_glyph16_t *g = glyph_for(cp);
    if (g) line_width += glyph_render_width(g, scale) + scale;
  }
  return line_width > width ? line_width : width;
}

int display_text_height(uint8_t scale) { return DG_FONT_CELL * scale; }

// ------------------------------------------------------------ 颜色工具
uint16_t display_blend(uint16_t bg, uint16_t fg, uint8_t alpha) {
  uint32_t br = (bg >> 11) & 0x1F, bgc = (bg >> 5) & 0x3F, bb = bg & 0x1F;
  uint32_t fr = (fg >> 11) & 0x1F, fgc = (fg >> 5) & 0x3F, fb = fg & 0x1F;
  uint32_t r = (br * (255 - alpha) + fr * alpha) / 255;
  uint32_t g = (bgc * (255 - alpha) + fgc * alpha) / 255;
  uint32_t b = (bb * (255 - alpha) + fb * alpha) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void display_overlay_blend(uint16_t color, uint8_t alpha) {
  if (!canvas_ensure() || alpha == 0) return;
  if (alpha == 255) { display_clear(color); return; }
  for (int i = 0; i < DG_W * DG_H; ++i) sCanvas[i] = display_blend(sCanvas[i], color, alpha);
}

uint16_t display_stat_color(uint16_t value, uint16_t maximum) {
  if (maximum == 0) return DISPLAY_GRAY;
  uint32_t percent = (uint32_t)value * 100u / maximum;
  if (percent >= 60) return DISPLAY_GREEN;
  if (percent >= 30) return DISPLAY_YELLOW;
  return DISPLAY_CORAL;
}

bool display_copy_framebuffer(uint16_t *destination, size_t pixel_capacity) {
  if (!destination || !sCanvas || pixel_capacity < (size_t)DG_W * DG_H) return false;
  memcpy(destination, sCanvas, (size_t)DG_W * DG_H * 2);
  return true;
}

// ------------------------------------------------------------ input 垫片
// 本机触摸只有 press 没有 release，上游 6 款游戏用 input_is_down() 取输入
// （走位 / 拨板 / 加速）。触摸按下后按 DG_HOLD_MS 保持为真 = "点一下走一步"。
#define DG_HOLD_MS 180
static uint16_t sHoldMask  = 0;
static uint32_t sHoldUntil = 0;

extern "C" void dgInputPulse(int key, uint16_t ms) {
  if (key < 0 || key >= INPUT_KEY_COUNT) return;
  sHoldMask  = (uint16_t)(1u << key);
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
