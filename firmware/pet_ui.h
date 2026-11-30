#pragma once
// ============================================================
//  坨坨（Dango）· 360 圆屏主页
//
//  上游 digipet_-esp32 是 240x240 方屏 + 左/右/A 三实体键。
//  这块屏是 360 圆屏、只有触摸，所以**整屏按圆重排**，不是把方框贴进去：
//
//    · 房间 room_bg 等比 1.5x -> 360x204，圆顶补墙面、圆底补地板，
//      画面铺满整个圆形可视区，没有"方框 + 黑边"的模拟器感。
//    · 上游那条深蓝 HUD（标题/年龄/电池）整条去掉 —— 表盘已经有电量和时间，
//      宠物页再挂一遍只是占地方。只留 4 条状态压在圆顶弧内的空白墙上，
//      条下用 12 号字标 FOOD/JOY/ENE/HYS（12 号只有 ASCII，中文会静默不显示）。
//    · 宠物居中放大 2x（整数倍最近邻，像素边界仍落在整数坐标）。
//    · 底部一排 5 个圆形动作按钮（背包/清洗/游戏/状态/睡觉），坐落在圆底弧内
//      的一条米色底板上；不再需要"左右选 + A 确认"的焦点流程。
//    · 点宠物 = 摸头（所以底栏不再占一颗"摸头"键），点状态条 = 状态页。
//    · 状态页是二级中心：商店/职业/农场/工作/旅行/占卜 六颗圆键。
//
//  像素素材取自上游 assets/sprites 与 assets/scenes，RGB565 + 色键 0xF81F
//  （与上游 display_sprite 一致）。
// ============================================================
#include "pet_sprites.h"

// 上游 display.h 配色，逐条照抄（COL 宏在 main.cpp，语义一致）
#define D_BLACK   COL(20, 24, 37)
#define D_WHITE   COL(255, 255, 255)
#define D_NAVY    COL(31, 45, 79)
#define D_SKY     COL(87, 205, 255)
#define D_MINT    COL(173, 245, 207)
#define D_YELLOW  COL(255, 220, 70)
#define D_ORANGE  COL(255, 142, 56)
#define D_CORAL   COL(255, 91, 105)
#define D_PINK    COL(255, 133, 190)
#define D_GREEN   COL(66, 199, 111)
#define D_BLUE    COL(65, 133, 255)
#define D_PURPLE  COL(143, 102, 224)
#define D_BROWN   COL(176, 108, 72)
#define D_CREAM   COL(255, 246, 214)
#define D_LGRAY   COL(220, 226, 234)

// room_bg 实测取色：墙 (137,236,220) / 地板 (238,165,105)
#define DG_WALL   COL(137, 236, 220)
#define DG_FLOOR  COL(238, 165, 105)
#define DG_SLOT   COL(96, 186, 176)      // 状态条底槽：墙色的暗版
#define DG_PLATE  COL(255, 239, 211)     // 按钮底板：上游底部栏同色

static uint8_t dgPage  = 0;          // 0 主页 / 1 状态页 / 2 商店
static uint8_t dgShopTab = SHOP_TAB_MEAL;
static uint8_t dgShopTop = 0;

// ------------------------------------------------------------ 贴图（屏幕绝对坐标）
// 圆屏可视区是 r=180 的圆，方图四角画上去在屏上根本不显示，只是白费 SPI 带宽，
// 也让「圆外有没有像素」这个越界判据失效。所以这里逐行按圆裁剪。
#define DG_R2  32400   // 180²

static void dgBlitScaled(const uint16_t *px, int sw, int sh, int sx0, int sy0,
                         int dx, int dy, int dw, int dh) {
  for (int j = 0; j < dh; j++) {
    int y = dy + j;
    if ((unsigned)y >= 360u) continue;
    int dyc = y - 180;
    int h2 = DG_R2 - dyc * dyc;
    if (h2 <= 0) continue;                     // 该行完全在圆外
    int half = (int)sqrtf((float)h2);
    int xlo = 180 - half, xhi = 180 + half;
    int sy = sy0 + j * sh / dh;
    for (int i = 0; i < dw; i++) {
      int x = dx + i;
      if (x < xlo || x > xhi) continue;
      int sx = sx0 + i * sw / dw;
      uint16_t c = px[sy * sw + sx];
      if (c == 0xF81F) continue;       // 上游色键
      setPixel(x, y, c);
    }
  }
}

// ------------------------------------------------------------ 坨坨精灵
// 上游 12 帧：行 = 路线（平衡/温柔/战斗），列 = 阶段（白团/软团/星团/团子王）。
// 蛋单独在 eggs.png 里，每颗 34x44。
static const uint16_t *dgSpriteFor(uint8_t stage, uint8_t path) {
  if (stage == DG_STAGE_EGG || stage == 0) return nullptr;
  int col = (int)stage - 1;                 // BABY..ADULT -> 0..3
  if (col > 3) col = 3;
  int row = (int)path; if (row > 2) row = 0;
  static const uint16_t *tab[3][4] = {
    { DGS_dango_0_0, DGS_dango_0_1, DGS_dango_0_2, DGS_dango_0_3 },
    { DGS_dango_1_0, DGS_dango_1_1, DGS_dango_1_2, DGS_dango_1_3 },
    { DGS_dango_2_0, DGS_dango_2_1, DGS_dango_2_2, DGS_dango_2_3 },
  };
  return tab[row][col];
}

// ------------------------------------------------------------ 宠物页：240 方屏，上游原样
// 上游主界面是 240×240 紧凑排版：头部 28、房间 28..164、图标行 205、状态槽 34。
// 早先把它放大 1.5 倍铺满 360 圆屏，精灵/状态条/按钮全被拉歪，圆顶圆底还得补色块糊住，
// 比例怎么调都不顺。现在原样 1:1 落在 (60,60) 的方框里，比例就是上游的，不用适配。
#define DGP_X 60
#define DGP_Y 60
#define DGP_W 240
#define DGP_H 240

// 方框外那圈 60px 边角料刷机身色，再描两层框线，看起来就是一台小电视
static void dgScreenFrame() {
  uint16_t bg = COL(16, 18, 26);
  fillRect(0,   0,  60, 360, bg);
  fillRect(300, 0,  60, 360, bg);
  fillRect(60,  0, 240, 60,  bg);
  fillRect(60, 300, 240, 60, bg);
  rect(58, 58, 244, 244, COL(42, 48, 62), 2);
  rect(56, 56, 248, 248, COL(26, 30, 40), 1);
}

static void dgBg() {
  dgScreenFrame();
  if (dg.disease_phase == DG_PHASE_HOSPITAL) {
    dgBlitScaled(DGS_ward, 240, 240, 0, 0, DGP_X, DGP_Y, DGP_W, DGP_H); return;
  }
  if (dg.sick) {
    dgBlitScaled(DGS_clinic, 240, 240, 0, 0, DGP_X, DGP_Y, DGP_W, DGP_H); return;
  }
  // room_bg 上游就是 240×136，头部 28 让给状态条，1:1 贴进来
  dgBlitScaled(DGS_room, 240, 136, 0, 0, DGP_X, DGP_Y + 28, DGP_W, 136);
  // 上游 164..240 是图标区，本来就铺地板色；这里补上，别让房间在半腰断掉
  fillRect(DGP_X, DGP_Y + 164, DGP_W, DGP_H - 164, DG_FLOOR);
}

// ------------------------------------------------------------ 坨坨本体
// 上游精灵 64x64 原样落地，脚踩地板基线 158（房间 28..164 的地板区）
static void dgPetSprite(uint32_t t) {
  // 出门旅行时屋里是空的：画个空房间 + 一行字，别让用户以为卡住了
  if (dgTravel.active) {
    uint32_t rem = dgTravel.remaining_seconds;
    char b[32];
    snprintf(b, sizeof(b), "%s 剩%d:%02d", DG_DEST_CN[dgTravel.destination],
             (int)(rem / 60), (int)(rem % 60));
    int w = textWidth(b, 16, 1) + 20;
    fillRoundRect(DGP_X + DGP_W / 2 - w / 2, DGP_Y + 96, w, 24, 12, COL(255, 251, 238));
    drawText(DGP_X + DGP_W / 2, DGP_Y + 98, b, D_NAVY, 16, 1, 1);
    return;
  }
  bool sleeping = dg.asleep;
  int bob = sleeping ? 0 : (int)(sinf((float)t / 900.0f) * 1.5f);
  const int cx = DGP_X + DGP_W / 2;      // 180
  const int foot = DGP_Y + 158;          // 218

  if (dg.stage == DG_STAGE_EGG) {
    int row = dg.path > 2 ? 0 : dg.path;
    dgBlitScaled(DGS_eggs, 102, 44, row * 34, 0, cx - 17, foot - 44 + bob, 34, 44);
  } else {
    const uint16_t *sp = dgSpriteFor(dg.stage, dg.path);
    if (sp) dgBlitScaled(sp, 64, 64, 0, 0, cx - 32, foot - 64 + bob, 64, 64);
  }

  if (sleeping) {
    for (int i = 0; i < 3; i++) {
      int ph = (int)((t / 700 + i) % 3);
      drawText(cx + 24 + i * 6, foot - 70 - ph * 8, "z", D_MINT, 16, 1, 0);
    }
  }
  if (dg.sick && !sleeping) {
    int dy = (int)((t / 400) % 3);
    fillCircle(cx + 26, foot - 74 + dy, 3, D_SKY);
  }
}

// ------------------------------------------------------------ 4 条微状态（上游 y=34 那一行）
// 上游是「小图标 + 34×9 深色槽」四条排开。照抄这个结构，但整条移到 header 正下方
// 的米色搁板上 —— 直接压在墙上会和房间装饰块糊在一起，四种颜色全看不清。
static void dgStats() {
  const uint16_t bar[4] = { D_ORANGE, D_PINK, D_YELLOW, D_SKY };
  const int v[4] = { dg.hunger, dg.happiness, dg.energy, dg.hygiene };
  fillRect(DGP_X, DGP_Y + 28, DGP_W, 20, DG_PLATE);
  for (int i = 0; i < 4; i++) {
    int x  = DGP_X + 14 + i * 58;
    int cy = DGP_Y + 38;
    switch (i) {                       // 饱=橙圈 乐=粉心 力=黄闪 洁=蓝滴
      case 0:
        fillCircle(x + 3, cy, 4, bar[i]);
        break;
      case 1:
        fillCircle(x, cy - 1, 3, bar[i]);
        fillCircle(x + 5, cy - 1, 3, bar[i]);
        fillTri(x - 3, cy, x + 8, cy, x + 2, cy + 6, bar[i]);
        break;
      case 2:
        fillTri(x + 5, cy - 5, x + 5, cy + 1, x, cy, bar[i]);
        fillTri(x + 1, cy - 1, x + 1, cy + 5, x + 6, cy + 4, bar[i]);
        break;
      default:
        fillCircle(x + 2, cy + 1, 4, bar[i]);
        fillTri(x - 2, cy, x + 7, cy, x + 2, cy - 6, bar[i]);
        break;
    }
    fillRoundRect(x + 11, cy - 4, 30, 9, 4, COL(70, 96, 106));
    int w = v[i] * 28 / DG_STAT_MAX;
    if (w > 0) {
      uint16_t c = (v[i] < 250) ? D_CORAL : bar[i];
      fillRoundRect(x + 12, cy - 3, w, 7, 3, c);
    }
  }
}

// ------------------------------------------------------------ 顶部信息条（上游 header 0..28）
// 上游这条蓝带上放年龄/金币/电量。本机把它当"状态播报"：饿/困/病/住院/开心，
// 一句话说清坨坨现在什么情况；没状况就报金币，免得留一条空蓝带。
static void dgMood() {
  const char *s;
  char buf[32];
  if (dg.disease_phase == DG_PHASE_HOSPITAL) {
    snprintf(buf, sizeof(buf), "住院 %d分", (int)((DG_HOSPITAL_SECONDS - dg.treatment_seconds) / 60));
    s = buf;
  } else if (dg.sick)      s = DG_DIS_CN[dg.disease_type];
  else if (dg.asleep)      s = "睡着了";
  else if (dg.hunger < 250) s = "肚子饿了";
  else if (dg.hygiene < 250) s = "该洗洗了";
  else if (dg.energy < 250)  s = "想睡觉";
  else if (dg.happiness > 800) s = "很开心";
  else                      s = "";
  if (!s[0]) { snprintf(buf, sizeof(buf), "金币 %d", dg.coins); s = buf; }
  fillRect(DGP_X, DGP_Y, DGP_W, 28, D_NAVY);
  drawText(DGP_X + DGP_W / 2, DGP_Y + 6, s, D_WHITE, 16, 1, 1);
}

// ------------------------------------------------------------ 底部 5 个圆形动作键
// 对齐上游图标行 ICON_Y=205：5 颗等距，局部 x = 30/75/120/165/210，r16
#define DG_BTN_Y    (DGP_Y + 205)
#define DG_BTN_R    16
#define DG_BTN_X0   (DGP_X + 30)
#define DG_BTN_DX   45

static const uint16_t dgBtnColor[5] = { D_ORANGE, D_PINK, D_GREEN, D_YELLOW, D_PURPLE };

// 按键里的白色符号（上游彩色图标缩到 16px 在彩色圆底上会糊，改画线性符号）
static void dgBtnGlyph(int i, int cx, int cy) {
  switch (i) {
    case 0:  // 苹果
      fillCircle(cx, cy + 2, 7, D_WHITE);
      fillRect(cx - 1, cy - 9, 2, 5, D_WHITE);
      fillCircle(cx + 4, cy - 7, 3, D_WHITE);
      break;
    case 1:  // 水滴 + 气泡
      fillCircle(cx, cy + 3, 6, D_WHITE);
      fillTri(cx - 6, cy + 2, cx + 6, cy + 2, cx, cy - 10, D_WHITE);
      fillCircle(cx - 9, cy - 4, 2, D_WHITE);
      break;
    case 2:  // 骰子（小游戏）
      fillRoundRect(cx - 8, cy - 8, 16, 16, 4, D_WHITE);
      fillCircle(cx - 4, cy - 4, 2, dgBtnColor[2]);
      fillCircle(cx, cy, 2, dgBtnColor[2]);
      fillCircle(cx + 4, cy + 4, 2, dgBtnColor[2]);
      break;
    case 3:  // 三条横线（状态）
      fillRect(cx - 8, cy - 7, 16, 3, D_WHITE);
      fillRect(cx - 8, cy - 1, 16, 3, D_WHITE);
      fillRect(cx - 8, cy + 5, 10, 3, D_WHITE);
      break;
    default: // 月牙
      fillCircle(cx, cy, 8, D_WHITE);
      fillCircle(cx + 5, cy - 3, 7, dgBtnColor[4]);
      break;
  }
}

static void dgButtons() {
  fillRoundRect(DGP_X + 2, DGP_Y + 181, DGP_W - 4, 42, 21, DG_PLATE);
  for (int i = 0; i < 5; i++) {
    int cx = DG_BTN_X0 + i * DG_BTN_DX;
    fillCircle(cx, DG_BTN_Y, DG_BTN_R, dgBtnColor[i]);
    dgBtnGlyph(i, cx, DG_BTN_Y);
  }
}

// ------------------------------------------------------------ 状态页（圆形面板）
// 7 行数值 62..182，两行摘要 202/222，底部 2x3 六个圆键 246/296。
// 键中心 (104/180/256, 246/296) r=26，最远点 (282,322) 距圆心 140 < 158。
#define DG_HUB_X0  104
#define DG_HUB_DX  76
#define DG_HUB_Y1  246
#define DG_HUB_Y2  296
#define DG_HUB_R   26

static void dgHubKey(int i, const char *label, uint16_t col) {
  int cx = DG_HUB_X0 + (i % 3) * DG_HUB_DX;
  int cy = (i < 3) ? DG_HUB_Y1 : DG_HUB_Y2;
  fillCircle(cx, cy, DG_HUB_R, col);
  drawText(cx, cy - 8, label, D_WHITE, 16, 1, 1);
}

static void dgStatusPanel() {
  fillCircle(180, 180, 180, D_NAVY);
  // 这一页底部两排圆键一直排到 y=314，没有 298 那条空带放 toast ——
  // 有 toast 时就用标题那行显示（宽度也够），别让字压在键上。
  bool toastOn = dgToast[0] && millis() < dgToastUntil;
  if (!toastOn) drawText(180, 30, "坨坨状态", D_YELLOW, 16, 1, 1);
  const char *nm[7] = { "饥饿", "开心", "精力", "清洁", "健康", "管教", "力量" };
  const uint16_t *pv[7] = { &dg.hunger, &dg.happiness, &dg.energy, &dg.hygiene,
                            &dg.health, &dg.discipline, &dg.strength };
  for (int i = 0; i < 7; i++) {
    int cy = 52 + i * 18;
    drawText(74, cy, nm[i], D_LGRAY, 16, 1, 0);
    int slotW = 112;
    fillRoundRect(120, cy + 4, slotW, 9, 4, D_BLACK);
    int w = (int)((long)(*pv[i]) * slotW / DG_STAT_MAX);
    if (w > 0) fillRect(120, cy + 4, w, 9,
                        *pv[i] < 250 ? D_CORAL : (*pv[i] < 500 ? D_YELLOW : D_GREEN));
    char b[8]; snprintf(b, sizeof(b), "%d", *pv[i]);
    drawText(240, cy, b, D_WHITE, 12, 1, 0);
  }
  char buf[48];
  snprintf(buf, sizeof(buf), "%s 体重%d", DG_STAGE_CN[dg.stage], dg.weight);
  wbDrawMix(180, 182, buf, D_MINT);
  wbDrawMix(180, 202, dg.sick ? DG_DIS_CN[dg.disease_type] : "健康",
            dg.sick ? D_CORAL : D_GREEN);

  dgHubKey(0, "商店", D_ORANGE);
  dgHubKey(1, "职业", D_PURPLE);
  dgHubKey(2, "农场", D_GREEN);
  dgHubKey(3, "工作", D_BLUE);
  dgHubKey(4, "旅行", D_SKY);
  dgHubKey(5, "占卜", D_PINK);
}


// ------------------------------------------------------------ 商店
static uint16_t dgCatColor(uint8_t cat) {
  static const uint16_t c[6] = { D_ORANGE, D_PINK, D_SKY, D_GREEN, D_PURPLE, D_YELLOW };
  return c[cat % 6];
}

#define DG_SHOP_ROWY   76
#define DG_SHOP_ROWH   40
#define DG_SHOP_ROWS   4

static int dgShopCount() { return shop_tab_item_count((shop_tab_t)dgShopTab); }

static void dgShop() {
  fillCircle(180, 180, 180, COL(255, 244, 219));
  drawText(52, 52, "商店", D_NAVY, 16, 1, 0);
  char buf[28];
  snprintf(buf, sizeof(buf), "金币 %d", dg.coins);
  drawText(308, 52, buf, D_ORANGE, 16, 1, 2);

  int n = dgShopCount();
  for (int i = 0; i < DG_SHOP_ROWS; i++) {
    int idx = dgShopTop + i;
    if (idx >= n) break;
    pet_shop_item_t item = shop_tab_item_at((shop_tab_t)dgShopTab, (uint8_t)idx);
    int y = DG_SHOP_ROWY + i * DG_SHOP_ROWH;

    uint16_t ic = D_PURPLE;
    int hunger = 0, happy = 0, price = pet_shop_price(item);
    if ((int)item < (int)PET_SHOP_PROTEIN) {
      const pet_food_info_t *fi = pet_food_info((pet_food_t)item);
      if (fi) {
        ic = dgCatColor(fi->category);
        hunger = fi->hunger; happy = fi->happiness; price = fi->price;
      }
    }
    bool afford = dg.coins >= price;
    fillRoundRect(38, y, 284, 38, 11, afford ? COL(255, 251, 238) : COL(228, 223, 214));
    fillCircle(64, y + 19, 13, ic);
    fillCircle(64, y + 19, 8, COL(255, 255, 255));

    const char *nm;
    if ((int)item < (int)PET_SHOP_PROTEIN) nm = DG_FOOD_CN[(int)item];
    else if (item == PET_SHOP_PROTEIN)     nm = "蛋白粉";
    else if (item == PET_SHOP_SOAP)        nm = "香皂";
    else                                   nm = "装扮";
    drawText(86, y + 1, nm, D_NAVY, 16, 1, 0);
    if (hunger || happy) {
      snprintf(buf, sizeof(buf), "饱%d 心%d", hunger, happy);
      drawText(86, y + 20, buf, COL(126, 106, 80), 16, 1, 0);
    }
    snprintf(buf, sizeof(buf), "%d", price);
    drawText(306, y + 2, buf, afford ? D_ORANGE : COL(190, 180, 165), 16, 1, 2);
    if ((int)item < (int)PET_SHOP_PROTEIN) {
      int st = pet_food_stock(&dgFood, (pet_food_t)item);
      if (st > 0) {
        snprintf(buf, sizeof(buf), "x%d", st);
        drawText(306, y + 20, buf, COL(120, 150, 120), 16, 1, 2);
      }
    }
  }

  // 5 个分类圆点
  for (int i = 0; i < SHOP_TAB_COUNT; i++) {
    int cx = 94 + i * 43;
    fillCircle(cx, 252, 15, (i == dgShopTab) ? D_NAVY : COL(214, 202, 182));
    drawText(cx, 245, (i == 0) ? "食" : (i == 1) ? "零" : (i == 2) ? "饮" :
                   (i == 3) ? "护" : "饰", (i == dgShopTab) ? D_YELLOW : D_WHITE, 16, 1, 1);
  }
  // 翻页
  if (dgShopTop > 0) drawText(36, 150, "<", D_NAVY, 16, 1, 1);
  if (dgShopTop + DG_SHOP_ROWS < n) drawText(324, 150, ">", D_NAVY, 16, 1, 1);
  drawText(180, 278, "点商品购买 点分类切换", COL(120, 92, 66), 16, 1, 1);
}

static void dgShopTap(int x, int y) {
  // 分类
  if (y >= 236 && y <= 268) {
    for (int i = 0; i < SHOP_TAB_COUNT; i++) {
      if (hit(x, y, 94 + i * 43, 252, 26)) {
        dgShopTab = (uint8_t)i; dgShopTop = 0; render(); return;
      }
    }
    return;
  }
  // 商品行
  if (y >= DG_SHOP_ROWY && y < DG_SHOP_ROWY + DG_SHOP_ROWS * DG_SHOP_ROWH) {
    int i = (y - DG_SHOP_ROWY) / DG_SHOP_ROWH;
    int idx = dgShopTop + i;
    if (idx < dgShopCount()) {
      pet_shop_item_t item = shop_tab_item_at((shop_tab_t)dgShopTab, (uint8_t)idx);
      if ((int)item < (int)PET_SHOP_PROTEIN) {
        // 食物走库存系统（上游 pet_shop_buy 明确拒绝食物）
        pet_food_result_t fr = pet_food_buy(&dg, &dgFood, (pet_food_t)item);
        if (fr == PET_FOOD_RESULT_OK)            dgSay("买到 已放包里");
        else if (fr == PET_FOOD_RESULT_NOT_ENOUGH) dgSay("金币不够");
        else if (fr == PET_FOOD_RESULT_STOCK_FULL) dgSay("这种已经囤满了");
        else                               dgSay("买不了");
      } else {
        pet_shop_result_t r = pet_shop_buy(&dg, item);
        if (r == PET_SHOP_OK)            dgSay("买到了");
        else if (r == PET_SHOP_NOT_ENOUGH) dgSay("金币不够");
        else if (r == PET_SHOP_OWNED)     dgSay("已经有了");
        else                              dgSay("买不了");
      }
      dgSave(); render(); return;
    }
    return;
  }
  // 左右翻页
  if (y > 100 && y < 210) {
    if (x < 60 && dgShopTop > 0) { dgShopTop -= DG_SHOP_ROWS; render(); return; }
    if (x > 300) {
      int n = dgShopCount();
      if (dgShopTop + DG_SHOP_ROWS < n) { dgShopTop += DG_SHOP_ROWS; render(); return; }
    }
  }
  dgPage = 1; render();        // 空白处返回状态页（商店是从那儿进的）
}

// ------------------------------------------------------------ 背包（库存食物）
// 上游把「免费基础喂食」和「库存食物」分成两套：pet_feed() 只加饱腹，
// pet_food_feed() 带偏好判定（爱吃的额外加开心，不爱吃的会拒）。
// 这里把有库存的食物排成一页 4 行，点行喂，底部另给「基本喂食」。
#define DG_BAG_ROWS  4
#define DG_BAG_ROWY  76
#define DG_BAG_ROWH  40

static uint8_t dgBagTop  = 0;
static uint8_t dgBagList[PET_FOOD_COUNT];
static int     dgBagN    = 0;

static void dgBagBuild() {
  dgBagN = 0;
  for (int i = 0; i < PET_FOOD_COUNT; i++)
    if (dgFood.stock[i] > 0) dgBagList[dgBagN++] = (uint8_t)i;
  if (dgBagTop >= dgBagN) dgBagTop = dgBagN > DG_BAG_ROWS ? dgBagN - DG_BAG_ROWS : 0;
}

static void dgBag() {
  fillCircle(180, 180, 180, COL(255, 244, 219));
  drawText(52, 52, "背包", D_NAVY, 16, 1, 0);
  char buf[28];
  snprintf(buf, sizeof(buf), "金币 %d", dg.coins);
  drawText(308, 52, buf, D_ORANGE, 16, 1, 2);

  dgBagBuild();
  if (dgBagN == 0) {
    drawText(180, 132, "背包是空的", COL(168, 132, 96), 16, 1, 1);
    drawText(180, 158, "可以去商店买", COL(168, 132, 96), 16, 1, 1);
  }
  for (int i = 0; i < DG_BAG_ROWS; i++) {
    int idx = dgBagTop + i;
    if (idx >= dgBagN) break;
    pet_food_t f = (pet_food_t)dgBagList[idx];
    const pet_food_info_t *fi = pet_food_info(f);
    int y = DG_BAG_ROWY + i * DG_BAG_ROWH;
    fillRoundRect(38, y, 284, 38, 11, COL(255, 251, 238));
    fillCircle(64, y + 19, 13, fi ? dgCatColor(fi->category) : D_PURPLE);
    fillCircle(64, y + 19, 8, D_WHITE);
    drawText(86, y + 1, DG_FOOD_CN[f], D_NAVY, 16, 1, 0);
    if (fi) {
      snprintf(buf, sizeof(buf), "饱%d 心%d", fi->hunger, fi->happiness);
      drawText(86, y + 20, buf, COL(126, 106, 80), 16, 1, 0);
    }
    snprintf(buf, sizeof(buf), "x%d", dgFood.stock[f]);
    drawText(302, y + 11, buf, D_GREEN, 16, 1, 2);
  }
  if (dgBagTop > 0) drawText(28, 150, "<", D_NAVY, 16, 1, 1);
  if (dgBagTop + DG_BAG_ROWS < dgBagN) drawText(332, 150, ">", D_NAVY, 16, 1, 1);

  fillRoundRect(84, 252, 88, 26, 13, D_ORANGE);
  drawText(128, 257, "基本喂食", D_WHITE, 16, 1, 1);
  fillRoundRect(188, 252, 88, 26, 13, D_BLUE);
  drawText(232, 257, "返回", D_WHITE, 16, 1, 1);
}

static void dgBagTap(int x, int y) {
  if (hit(x, y, 128, 265, 28)) { dgFeed();  dgSave(); render(); return; }
  if (hit(x, y, 232, 265, 28)) { dgPage = 0; render(); return; }
  if (y >= DG_BAG_ROWY && y < DG_BAG_ROWY + DG_BAG_ROWS * DG_BAG_ROWH) {
    int i = (y - DG_BAG_ROWY) / DG_BAG_ROWH;
    int idx = dgBagTop + i;
    if (idx < dgBagN) {
      dgFeedFood((pet_food_t)dgBagList[idx]);
      dgSave(); render(); return;
    }
    return;
  }
  if (y > 100 && y < 240) {
    if (x < 60 && dgBagTop > 0) { dgBagTop = dgBagTop > DG_BAG_ROWS ? dgBagTop - DG_BAG_ROWS : 0; render(); return; }
    if (x > 300 && dgBagTop + DG_BAG_ROWS < dgBagN) { dgBagTop += DG_BAG_ROWS; render(); return; }
  }
  dgPage = 0; render();
}

// ------------------------------------------------------------ 职业页
// 上游 pet_career_* 把职业和熟练度打包进 pet->accessories 的高位，
// 需要软团及以上才能选（pet_career_available 只判 stage >= CHILD）。
#define DG_CR_Y1  104
#define DG_CR_Y2  166
#define DG_CR_X   90
#define DG_CR_DX  90
#define DG_CR_R   32

static void dgCareer() {
  fillCircle(180, 180, 180, COL(240, 246, 255));
  drawText(180, 24, "职业", D_NAVY, 16, 1, 1);

  pet_career_t cur = pet_career_get(&dg);
  char buf[58];
  if (cur == PET_CAREER_NONE) {
    snprintf(buf, sizeof(buf), "还没选职业");
  } else {
    snprintf(buf, sizeof(buf), "%s %d级", DG_CAREER_CN[cur], pet_career_level(&dg));
  }
  drawText(180, 48, buf, COL(70, 90, 130), 16, 1, 1);

  for (int i = 1; i < PET_CAREER_COUNT; i++) {
    int k = i - 1;
    int cx = DG_CR_X + (k % 3) * DG_CR_DX;
    int cy = (k < 3) ? DG_CR_Y1 : DG_CR_Y2;
    bool on = (cur == (pet_career_t)i);
    fillCircle(cx, cy, DG_CR_R, on ? D_ORANGE : COL(255, 255, 255));
    if (!on) circle(cx, cy, DG_CR_R - 1, COL(196, 208, 226), 2);
    drawText(cx, cy - 8, DG_CAREER_CN[i], on ? D_WHITE : D_NAVY, 16, 1, 1);
  }

  if (cur != PET_CAREER_NONE) {
    snprintf(buf, sizeof(buf), "熟练%d 加成+%d%%",
             pet_career_mastery(&dg), pet_career_bonus_percent(&dg));
    drawText(180, 210, buf, COL(70, 90, 130), 16, 1, 1);
  } else if (!pet_career_available(&dg)) {
    drawText(180, 210, "软团以上才能选", COL(150, 160, 180), 16, 1, 1);
  }

  fillRoundRect(140, 258, 80, 26, 13, D_BLUE);
  drawText(180, 263, "返回", D_WHITE, 16, 1, 1);
}

static void dgCareerTap(int x, int y) {
  if (hit(x, y, 180, 271, 30)) { dgPage = 1; render(); return; }
  for (int i = 1; i < PET_CAREER_COUNT; i++) {
    int k = i - 1;
    int cx = DG_CR_X + (k % 3) * DG_CR_DX;
    int cy = (k < 3) ? DG_CR_Y1 : DG_CR_Y2;
    if (hit(x, y, cx, cy, DG_CR_R + 6)) {
      dgCareerAssign((pet_career_t)i);
      dgSave(); render(); return;
    }
  }
}

// ------------------------------------------------------------ 小菜园
// 8 块地 2x4：格 92x36，中心 x=96/204、y=96/136/176/216。
// 最远角 (50,234) 距圆心 141 < 158。底部两键 128/232 @ y=265。
static uint8_t dgSeedPlot = 0;
static uint8_t dgSeedTop  = 0;
static uint8_t dgSeedList[FARM_CROP_COUNT];
static int     dgSeedN    = 0;

#define DG_FARM_CX 46      // 半宽
#define DG_FARM_CY 18      // 半高

static void dgFarmCell(int i, int *cx, int *cy) {
  *cx = 96 + (i & 1) * 108;
  *cy = 96 + (i >> 1) * 40;
}

static void dgFarmPage() {
  fillCircle(180, 180, 180, COL(240, 248, 232));
  drawText(72, 56, "小菜园", D_NAVY, 16, 1, 0);
  char buf[28];
  snprintf(buf, sizeof(buf), "金币 %d", dg.coins);
  drawText(288, 56, buf, D_ORANGE, 16, 1, 2);

  int lim = (int)farm_plot_limit((pet_stage_t)dg.stage);
  for (int i = 0; i < FARM_PLOT_COUNT; i++) {
    int cx, cy; dgFarmCell(i, &cx, &cy);
    int x = cx - DG_FARM_CX, y = cy - DG_FARM_CY;
    if (i >= lim) {
      fillRoundRect(x, y, DG_FARM_CX * 2, DG_FARM_CY * 2, 8, COL(226, 222, 210));
      drawText(cx, y + 10, "未解锁", COL(168, 160, 148), 16, 1, 1);
      continue;
    }
    farm_plot_t *p = &dgFarm.plots[i];
    bool ready = farm_plot_ready(p);
    uint16_t bg = (p->crop == FARM_CROP_NONE) ? COL(255, 251, 238)
                : ready ? COL(200, 240, 192) : COL(255, 246, 224);
    fillRoundRect(x, y, DG_FARM_CX * 2, DG_FARM_CY * 2, 8, bg);
    if (p->crop == FARM_CROP_NONE) {
      drawText(cx, y + 10, "空地", COL(154, 144, 128), 16, 1, 1);
      continue;
    }
    drawText(cx, y + 2, DG_CROP_CN[p->crop], ready ? D_GREEN : D_NAVY, 16, 1, 1);
    int gw = 84;
    fillRoundRect(x + 4, y + 24, gw, 6, 3, COL(230, 224, 210));
    int fw = (int)farm_plot_progress(p) * gw / 100;
    if (fw > 0) fillRoundRect(x + 4, y + 24, fw, 6, 3, ready ? D_GREEN : D_ORANGE);
    if (p->flags & (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS))
      fillCircle(x + DG_FARM_CX * 2 - 8, y + 8, 5, D_CORAL);
  }

  fillRoundRect(84,  252, 88, 26, 13, D_GREEN);
  drawText(128, 257, "全部收", D_WHITE, 16, 1, 1);
  fillRoundRect(188, 252, 88, 26, 13, D_BLUE);
  drawText(232, 257, "返回", D_WHITE, 16, 1, 1);
}

static void dgFarmTap(int x, int y) {
  if (hit(x, y, 128, 265, 28)) { dgFarmHarvestAll(); dgSave(); render(); return; }
  if (hit(x, y, 232, 265, 28)) { dgPage = 1; render(); return; }
  for (int i = 0; i < FARM_PLOT_COUNT; i++) {
    int cx, cy; dgFarmCell(i, &cx, &cy);
    if (abs(x - cx) <= DG_FARM_CX && abs(y - cy) <= DG_FARM_CY) {
      if (i >= (int)farm_plot_limit((pet_stage_t)dg.stage)) { dgSay("长大一点才解锁"); return; }
      if (dgFarm.plots[i].crop == FARM_CROP_NONE) {
        dgSeedPlot = (uint8_t)i; dgSeedTop = 0; dgPage = 6; render(); return;
      }
      dgFarmTapPlot((uint8_t)i); dgSave(); render(); return;
    }
  }
  dgPage = 1; render();
}

// ------------------------------------------------------------ 选种子
static void dgSeedBuild() {
  dgSeedN = 0;
  uint8_t cnt = 0;
  const farm_crop_t *order = farm_crop_order(&cnt);
  for (int i = 0; i < cnt; i++)
    if (farm_crop_unlocked(order[i], (pet_stage_t)dg.stage))
      dgSeedList[dgSeedN++] = (uint8_t)order[i];
  if (dgSeedTop >= dgSeedN) dgSeedTop = dgSeedN > 4 ? dgSeedN - 4 : 0;
}

static void dgSeedPage() {
  fillCircle(180, 180, 180, COL(246, 250, 236));
  drawText(72, 52, "选种子", D_NAVY, 16, 1, 0);
  char buf[28];
  snprintf(buf, sizeof(buf), "金币 %d", dg.coins);
  drawText(288, 52, buf, D_ORANGE, 16, 1, 2);

  dgSeedBuild();
  for (int i = 0; i < 4; i++) {
    int idx = dgSeedTop + i;
    if (idx >= dgSeedN) break;
    farm_crop_t c = (farm_crop_t)dgSeedList[idx];
    const farm_crop_info_t *ci = farm_crop_get(c);
    int y = 76 + i * 40;
    bool ok = ci && dg.coins >= ci->seed_cost;
    fillRoundRect(38, y, 284, 38, 11, ok ? COL(255, 251, 238) : COL(228, 223, 214));
    drawText(86, y + 2, DG_CROP_CN[c], D_NAVY, 16, 1, 0);
    if (ci) {
      snprintf(buf, sizeof(buf), "%d币 收%d", ci->seed_cost, ci->harvest_coins);
      drawText(86, y + 21, buf, COL(126, 106, 80), 16, 1, 0);
    }
  }
  if (dgSeedN == 0) drawText(180, 150, "还没有能种的", COL(168, 154, 132), 16, 1, 1);
  if (dgSeedTop > 0) drawText(36, 150, "<", D_NAVY, 16, 1, 1);
  if (dgSeedTop + 4 < dgSeedN) drawText(324, 150, ">", D_NAVY, 16, 1, 1);

  fillRoundRect(188, 252, 88, 26, 13, D_BLUE);
  drawText(232, 257, "返回", D_WHITE, 16, 1, 1);
}

static void dgSeedTap(int x, int y) {
  if (hit(x, y, 232, 265, 28)) { dgPage = 5; render(); return; }
  if (y >= 76 && y < 76 + 4 * 40) {
    int i = (y - 76) / 40;
    int idx = dgSeedTop + i;
    if (idx < dgSeedN) {
      dgFarmPlant(dgSeedPlot, (farm_crop_t)dgSeedList[idx]);
      dgSave(); dgPage = 5; render(); return;
    }
    return;
  }
  if (y > 100 && y < 240) {
    if (x < 60 && dgSeedTop > 0) { dgSeedTop = dgSeedTop > 4 ? dgSeedTop - 4 : 0; render(); return; }
    if (x > 300 && dgSeedTop + 4 < dgSeedN) { dgSeedTop += 4; render(); return; }
  }
  dgPage = 5; render();
}

// ------------------------------------------------------------ 混排 / 折行
// FONT16 的 ASCII 步进 10px、画布 16px：数字紧跟汉字时墨迹会咬进汉字 6px。
// pet.h 的 wbDrawMix 是居中版；这里补一个左对齐版，右对齐的地方直接拆成
// 「汉字串」+「纯数字」两次 drawText，避免再踩一次。
static void dgMixL(int x, int y, const char *s, uint16_t col) {
  const char *p = s;
  while (*p) {
    bool ascii = ((unsigned char)*p < 0x80);
    char buf[64]; int n = 0;
    while (*p && n < 60) {
      buf[n++] = *p++;
      if (!ascii) { while (*p && ((unsigned char)*p & 0xC0) == 0x80) buf[n++] = *p++; }
      if (!*p || (((unsigned char)*p < 0x80) != ascii)) break;
    }
    buf[n] = 0;
    drawText(x, y, buf, col, 16, 1, 0);
    x += ascii ? n * 10 + 6 : (n / 3) * 16;
  }
}

// 2 倍大字：**逐字画、字间补 6px**。FONT16 的点阵墨水几乎顶满 16px 画布，
// 直接 scale=2 时相邻两字会连成一坨（「森林」看着像三棵树），必须人为留缝。
static void dgBig2(int cx, int y, const char *s, uint16_t col) {
  int n = 0;
  for (const char *p = s; *p; ) { p++; while (*p && ((unsigned char)*p & 0xC0) == 0x80) p++; n++; }
  if (n == 0) return;
  const int gap = 6, cell = 32 + gap;
  int x = cx - (n * cell - gap) / 2;
  const char *p = s;
  while (*p) {
    char b[8]; int len = 0;
    b[len++] = *p++;
    while (*p && ((unsigned char)*p & 0xC0) == 0x80 && len < 7) b[len++] = *p++;
    b[len] = 0;
    drawText(x, y, b, col, 16, 2, 0);
    x += cell;
  }
}

// 中文长句折行：按 UTF-8 逐字量宽（汉字 16 / ASCII 10），超宽换行。
// 只画 maxLines 行，多出来的截断 —— 圆屏塞不下就是塞不下，别画半截字。
static int dgWrapC(int cx, int y0, const char *s, uint16_t col,
                   int maxW, int lineH, int maxLines) {
  char buf[120];
  int n = 0, w = 0, line = 0;
  const char *p = s;
  while (*p && line < maxLines) {
    unsigned char c = (unsigned char)*p;
    int cw = (c < 0x80) ? 10 : 16;
    int len = (c < 0x80) ? 1 : ((c & 0xF0) == 0xE0 ? 3 : 2);
    if (w + cw > maxW && n > 0) {
      buf[n] = 0;
      wbDrawMix(cx, y0 + line * lineH, buf, col);
      line++; n = 0; w = 0;
      continue;
    }
    if (n + len >= (int)sizeof(buf) - 1) break;
    for (int k = 0; k < len && *p; k++) buf[n++] = *p++;
    w += cw;
  }
  if (n > 0 && line < maxLines) {
    buf[n] = 0;
    wbDrawMix(cx, y0 + line * lineH, buf, col);
    line++;
  }
  return line;
}

// ------------------------------------------------------------ 工作中心（第 7 页）
// 上游 work.c 的规则一条没改：成年 + 职业 5 级 + 开关打开 + 工作日 + 开工后 2 小时内。
// 结算时工资直接进 pet->coins，这里只负责排班信息、倒计时和领工资那颗按钮。
static const char *dgWorkBtnText(uint16_t *col) {
  if (dgWork.status == WORK_STATUS_REPORT) { *col = D_ORANGE; return "领工资"; }
  if (!dgWork.auto_work)                   { *col = D_GREEN;  return "开工"; }
  *col = D_BLUE; return "上班";
}

static void dgWorkPage() {
  fillCircle(180, 180, 180, COL(245, 249, 255));
  drawText(180, 20, "工作中心", D_NAVY, 16, 1, 1);

  pet_career_t c = dgWorkCareer();
  const work_schedule_t *sc = work_schedule(c);
  char b[64];
  if (c == PET_CAREER_NONE || sc == nullptr || sc->duration_minutes == 0) {
    drawText(180, 58, "还没有职业", COL(130, 142, 160), 16, 1, 1);
    drawText(180, 82, "先去职业页选一个", COL(158, 168, 186), 16, 1, 1);
    drawText(180, 106, "职业满5级才能上班", COL(158, 168, 186), 16, 1, 1);
  } else {
    snprintf(b, sizeof(b), "%s %d级", DG_CAREER_CN[c], pet_career_level(&dg));
    wbDrawMix(180, 54, b, D_NAVY);
    snprintf(b, sizeof(b), "上%d天休%d天 %d点开工", sc->work_days, sc->rest_days,
             sc->start_hour);
    wbDrawMix(180, 76, b, COL(96, 112, 136));
    snprintf(b, sizeof(b), "每次%d分 底薪%d", sc->duration_minutes, sc->base_salary);
    wbDrawMix(180, 98, b, COL(96, 112, 136));
  }

  if (dgWork.status == WORK_STATUS_WORKING) {
    fillRoundRect(64, 116, 232, 86, 20, COL(226, 238, 255));
    drawText(180, 124, "上班中", D_BLUE, 16, 1, 1);
    snprintf(b, sizeof(b), "剩 %d:%02d", (int)(dgWork.remaining_seconds / 60),
             (int)(dgWork.remaining_seconds % 60));
    wbDrawMix(180, 146, b, D_NAVY);
    const work_schedule_t *w2 = work_schedule((pet_career_t)dgWork.career);
    int total = w2 ? (int)(w2->duration_minutes * 60u) : 1;
    int done = total - (int)dgWork.remaining_seconds;
    if (done < 0) done = 0;
    fillRoundRect(96, 174, 168, 8, 4, COL(198, 214, 236));
    if (done > 0) fillRoundRect(96, 174, 168 * done / total, 8, 4, D_BLUE);
  } else if (dgWork.status == WORK_STATUS_REPORT) {
    fillRoundRect(58, 116, 244, 88, 20, COL(255, 248, 226));
    drawText(180, 124, "今天做完了", D_ORANGE, 16, 1, 1);
    snprintf(b, sizeof(b), "底%d 职业+%d", dgWork.last_base_salary,
             dgWork.last_career_bonus);
    wbDrawMix(180, 148, b, COL(120, 104, 80));
    snprintf(b, sizeof(b), "表现+%d 共%d金币", dgWork.last_performance_bonus,
             dgWork.last_salary);
    wbDrawMix(180, 170, b, D_CORAL);
  } else {
    int ready = dgWorkReady();
    fillRoundRect(52, 116, 256, 84, 20, COL(238, 244, 252));
    dgWrapC(180, 126, DG_WORK_READY_CN(ready), D_NAVY, 224, 22, 2);
    struct tm lt;
    if ((ready == WORK_READY_NOT_SCHEDULED || ready == WORK_READY_OUTSIDE_WINDOW) &&
        dgNowTm(&lt)) {
      int off = work_next_scheduled_day_offset(&dgWork, dgWorkCareer(),
                                               (time_t)dgEpoch(), &lt);
      if (off > 0) { snprintf(b, sizeof(b), "下次还有%d天", off); wbDrawMix(180, 172, b, COL(120, 136, 158)); }
      else if (off == 0) drawText(180, 172, "今天还有一班", COL(120, 136, 158), 16, 1, 1);
    }
  }

  uint16_t bc; const char *bt = dgWorkBtnText(&bc);
  if (dgWork.status == WORK_STATUS_WORKING) { bc = COL(214, 220, 230); bt = "上班中"; }
  fillCircle(180, 242, 40, bc);
  drawText(180, 234, bt, D_WHITE, 16, 1, 1);
  // 返回键放左上（圆内 152+16=168 < 180），底部整条留给 toast
  fillCircle(72, 72, 16, COL(224, 232, 242));
  drawText(72, 64, "<", D_NAVY, 16, 1, 1);
}

static void dgWorkTap(int x, int y) {
  if (hit(x, y, 72, 72, 24)) { dgPage = 1; render(); return; }
  if (hit(x, y, 180, 242, 44)) {
    if (dgWork.status == WORK_STATUS_REPORT)   dgWorkClaim();
    else if (dgWork.status == WORK_STATUS_WORKING) dgSay("还在上班呢");
    else if (!dgWork.auto_work) { dgWork.auto_work = 1; dgSay("开工开关打开了"); }
    else dgWorkStart();
    dgSave(); render(); return;
  }
  dgPage = 1; render();
}

// ------------------------------------------------------------ 旅行（第 8 页）
// 上游 travel.c：16 个目的地按阶段解锁（6/11/16），三档便当影响时长与回报。
// 本机没有那 16 张目的地照片，所以列表用两字地名 + 纯数字花费（不加中文单位，
// 避开 FONT16 混排的 6px 咬字问题）。
static uint8_t dgTrvTop    = 0;
static uint8_t dgTrvSupply = TRAVEL_SUPPLY_BENTO;

#define DG_TRV_ROWS 4
#define DG_TRV_Y0   76      // 从 76 起：第一行卡片顶角的半径 147 < 158，不会被圆切掉
#define DG_TRV_H    40

static void dgTravelRow(int i, int idx) {
  int y = DG_TRV_Y0 + i * DG_TRV_H;
  bool unlocked = dg.stage >= (uint8_t)travel_destination_min_stage((uint8_t)idx);
  uint16_t cost = travel_start_cost((uint8_t)idx, dgTrvSupply);
  bool afford = dg.coins >= (int)cost;
  fillRoundRect(42, y, 276, 38, 12,
                (unlocked && afford) ? COL(255, 251, 238) : COL(228, 224, 214));
  // 目的地色块：按序号在三个主色里轮转，列表不靠文字也能分块
  static const uint16_t dot[3] = { D_GREEN, D_SKY, D_ORANGE };
  fillCircle(64, y + 19, 12, dot[idx % 3]);
  drawText(86, y + 1, DG_DEST_CN[idx], unlocked ? D_NAVY : COL(160, 154, 144), 16, 1, 0);

  char b[28];
  uint32_t dur = travel_duration_seconds((uint8_t)idx, dgTrvSupply);
  snprintf(b, sizeof(b), "约%d分", (int)((dur + 59) / 60));
  dgMixL(86, y + 20, b, unlocked ? COL(126, 106, 80) : COL(168, 160, 148));

  // 右侧：金币图标 + 花费数字（纯 ASCII，右对齐）
  fillCircle(284, y + 12, 7, afford ? D_YELLOW : COL(200, 192, 180));
  snprintf(b, sizeof(b), "%d", (int)cost);
  drawText(312, y + 2, b, afford ? D_ORANGE : COL(190, 180, 165), 16, 1, 2);
  if (!unlocked)
    drawText(300, y + 22, "未解锁", COL(178, 170, 158), 16, 1, 2);
}

static void dgTravelPage() {
  fillCircle(180, 180, 180, COL(236, 248, 252));
  drawText(180, 10, "旅行", D_NAVY, 16, 1, 1);
  char b[40];

  if (dgTravel.active) {
    // ---- 出发中 ----
    // 圆环 r=80（100..260），标题压在上面 34..66，倒计时/便当都在环内，
    // 「叫回」放到环下方 266..318 —— 环、字、键三者互不压。
    uint8_t d = dgTravel.destination;
    dgBig2(180, 34, DG_DEST_CN[d], D_NAVY);
    uint32_t rem = dgTravel.remaining_seconds;
    snprintf(b, sizeof(b), "剩 %d:%02d", (int)(rem / 60), (int)(rem % 60));
    wbDrawMix(180, 140, b, D_BLUE);

    uint32_t total = travel_duration_seconds(d, dgTravel.supply);
    if (total == 0) total = 1;
    int done = (int)(total - rem); if (done < 0) done = 0;
    arcRing(180, 180, 80, 0, 360, 4, COL(206, 224, 232));      // 轨道
    int sweep = done * 360 / (int)total;
    if (sweep > 0) arcRing(180, 180, 80, 0, sweep, 8, D_SKY);  // 进度弧
    drawText(180, 200, DG_SUPPLY_CN[dgTravel.supply], COL(96, 120, 132), 16, 1, 1);

    fillCircle(180, 292, 26, COL(255, 176, 160));
    drawText(180, 284, "叫回", D_WHITE, 16, 1, 1);
    return;
  }

  if (dgTravel.report_ready != TRAVEL_REPORT_NONE) {
    // ---- 回来了 ----
    uint8_t d = dgTravel.report_photo;
    drawText(180, 44, "回来了", D_ORANGE, 16, 1, 1);
    dgBig2(180, 70, DG_DEST_CN[d], D_NAVY);
    snprintf(b, sizeof(b), "带回%d金币", (int)travel_reward_coins(&dgTravel));
    wbDrawMix(180, 116, b, D_CORAL);
    dgMixL(96, 146, dgTravel.new_photo ? "照片 新的" : "照片 重复",
           dgTravel.new_photo ? D_GREEN : COL(120, 130, 140));
    dgMixL(96, 170, dgTravel.new_souvenir ? "纪念 新的" : "纪念 重复",
           dgTravel.new_souvenir ? D_GREEN : COL(120, 130, 140));
    drawText(180, 200, "收下它带回来的东西", COL(110, 124, 134), 16, 1, 1);

    fillCircle(180, 262, 30, D_GREEN);
    drawText(180, 254, "收下", D_WHITE, 16, 1, 1);
    return;
  }

  // ---- 选目的地 ----
  for (int i = 0; i < DG_TRV_ROWS; i++) {
    int idx = dgTrvTop + i;
    if (idx >= TRAVEL_DESTINATION_COUNT) break;
    dgTravelRow(i, idx);
  }
  // 翻页键：放在标题两侧的安全区里（(104,36) 距圆心 163，加半径正好贴内弧）
  // 第一页再按「<」等于返回 —— 和浏览器一个习惯，省掉一颗返回键。
  // 第一页的「<」= 返回，所以永远可点（不用 canPrev）
  bool canNext = dgTrvTop + DG_TRV_ROWS < TRAVEL_DESTINATION_COUNT;
  fillCircle(104, 36, 15, COL(255, 255, 255));
  drawText(104, 28, "<", D_NAVY, 16, 1, 1);
  fillCircle(256, 36, 15, canNext ? COL(255, 255, 255) : COL(214, 222, 228));
  drawText(256, 28, ">", canNext ? D_NAVY : COL(160, 170, 178), 16, 1, 1);

  // 便当选择：三颗圆键，圆内只放一个字（圆屏上最省地方且不会压线）
  const char *sn[3] = { "便", "莓", "能" };
  static const uint16_t sc[3] = { D_ORANGE, D_PINK, D_YELLOW };
  for (int i = 0; i < TRAVEL_SUPPLY_COUNT; i++) {
    int cx = 110 + i * 70;
    bool on = (dgTrvSupply == (uint8_t)i);
    fillCircle(cx, 256, 20, on ? sc[i] : COL(226, 232, 236));
    drawText(cx, 248, sn[i], on ? D_WHITE : COL(140, 150, 158), 16, 1, 1);
  }
}

static void dgTravelTap(int x, int y) {
  if (dgTravel.active) {
    if (hit(x, y, 180, 292, 32)) { dgTravelRecall(); dgSave(); render(); return; }
    dgPage = 1; render(); return;
  }
  if (dgTravel.report_ready != TRAVEL_REPORT_NONE) {
    if (hit(x, y, 180, 262, 36)) { dgTravelCollect(); dgSave(); render(); return; }
    dgPage = 1; render(); return;
  }
  if (hit(x, y, 104, 36, 26)) {
    if (dgTrvTop >= DG_TRV_ROWS) { dgTrvTop -= DG_TRV_ROWS; render(); }
    else { dgPage = 1; render(); }          // 第一页的「<」= 返回
    return;
  }
  if (hit(x, y, 256, 36, 26)) {
    if (dgTrvTop + DG_TRV_ROWS < TRAVEL_DESTINATION_COUNT) {
      dgTrvTop += DG_TRV_ROWS; render();
    }
    return;
  }
  for (int i = 0; i < TRAVEL_SUPPLY_COUNT; i++) {
    if (hit(x, y, 110 + i * 70, 256, 25)) {
      dgTrvSupply = (uint8_t)i;
      char b[36]; snprintf(b, sizeof(b), "%s 已选", DG_SUPPLY_CN[i]); dgSay(b);
      render(); return;
    }
  }
  if (y >= DG_TRV_Y0 && y < DG_TRV_Y0 + DG_TRV_ROWS * DG_TRV_H) {
    int i = (y - DG_TRV_Y0) / DG_TRV_H;
    int idx = dgTrvTop + i;
    if (idx < TRAVEL_DESTINATION_COUNT) {
      dgTravelStart((uint8_t)idx, dgTrvSupply);
      dgSave(); render(); return;
    }
    return;
  }
  dgPage = 1; render();
}

// ------------------------------------------------------------ 占卜（第 9 页）
// 求签/起卦/掷骰三件事全部走上游 divination.c 的每日配额（一天一次 / 三次免费骰）。
// 签文是 draw_signs.c 里 36 首原创五言，四句 × 五字，正好铺满圆屏。
static uint8_t dgDivView = 0;   // 0 菜单 1 签文 2 解签 3 卦象 4 骰子

static const uint16_t dgFortuneColor[7] = {
  D_CORAL, D_ORANGE, D_ORANGE, D_YELLOW, D_SKY, COL(150, 150, 160), COL(110, 120, 140)
};

static void dgDivMenu() {
  fillCircle(180, 180, 180, COL(250, 244, 232));
  drawText(180, 30, "占卜", D_NAVY, 16, 1, 1);
  uint32_t day = dgDivDay();
  bool canDraw = day && divination_draw_available(&dgDiv, dgEpoch(), day);
  bool canHex  = day && divination_hex_available(&dgDiv, dgEpoch(), day);

  fillCircle(180, 112, 44, canDraw ? D_CORAL : COL(220, 210, 200));
  drawText(180, 104, "求签", D_WHITE, 16, 1, 1);
  fillCircle(112, 226, 38, canHex ? D_PURPLE : COL(220, 210, 200));
  drawText(112, 218, "起卦", D_WHITE, 16, 1, 1);
  fillCircle(248, 226, 38, D_BLUE);
  drawText(248, 218, "掷骰", D_WHITE, 16, 1, 1);

  drawText(180, 292, canDraw ? "每天一次" : "今天求过了", COL(150, 138, 120), 16, 1, 1);
}

// 签文页：大吉/吉… + 签号 + 四句 + 关注点 + 幸运数
static void dgDivSign() {
  fillCircle(180, 180, 180, COL(252, 246, 232));
  uint8_t f = dgDiv.draw_fortune;
  uint8_t sn = draw_sign_pick(f, dgDiv.draw_focus, dgDiv.draw_lucky_number);
  const draw_sign_t *sign = draw_sign_get(sn);

  fillRoundRect(112, 26, 136, 30, 15, dgFortuneColor[f % 7]);
  drawText(180, 30, divination_fortune_name(f), D_WHITE, 16, 1, 1);

  if (sign) {
    dgBig2(180, 66, sign->name, D_NAVY);
    for (int i = 0; i < DIVINATION_SIGN_LINES; i++)
      drawText(180, 106 + i * 26, sign->lines[i], COL(64, 74, 92), 16, 1, 1);
  }
  drawText(180, 214, divination_focus_name(dgDiv.draw_focus), D_PURPLE, 16, 1, 1);
  char b[24]; snprintf(b, sizeof(b), "幸运数 %d", dgDiv.draw_lucky_number);
  wbDrawMix(180, 238, b, COL(150, 120, 70));
  drawText(180, 272, "点一下看解签", COL(160, 146, 124), 16, 1, 1);
}

static void dgDivReading() {
  fillCircle(180, 180, 180, COL(246, 248, 252));
  uint8_t f = dgDiv.draw_fortune;
  uint8_t sn = draw_sign_pick(f, dgDiv.draw_focus, dgDiv.draw_lucky_number);
  const draw_sign_t *sign = draw_sign_get(sn);
  drawText(180, 28, sign ? sign->name : "签", D_NAVY, 16, 1, 1);
  drawText(180, 52, divination_fortune_name(f), dgFortuneColor[f % 7], 16, 1, 1);

  int y = dgWrapC(180, 82, divination_fortune_guidance(f), COL(60, 70, 88), 240, 22, 3);
  y = 82 + y * 22 + 6;
  y = dgWrapC(180, y, divination_life_advice(dgDiv.draw_focus), D_PURPLE, 240, 22, 3);
  y = y + 6;
  dgWrapC(180, y, divination_pet_message(dgDiv.draw_focus), D_GREEN, 240, 22, 2);
}

// 卦象：初爻画在下面，阳爻一整条、阴爻断成两截（和传统画法一致）
static void dgDivHex() {
  fillCircle(180, 180, 180, COL(243, 246, 250));
  uint8_t n = dgDiv.hex_number;
  if (n < 1) n = 1;
  dgBig2(180, 34, divination_hexagram_name(n), D_NAVY);
  for (int i = 0; i < DIVINATION_HEX_LINES; i++) {
    int v = dgDiv.hex_values[i];                 // 6/8 阴，7/9 阳
    bool yang = (v == 7 || v == 9);
    bool moving = (v == 6 || v == 9);            // 老阴/老阳 = 动爻
    int y = 176 - i * 20;                        // i=0 初爻在最下
    uint16_t c = moving ? D_CORAL : COL(48, 58, 76);
    if (yang) {
      fillRoundRect(128, y, 104, 9, 4, c);
    } else {
      fillRoundRect(128, y, 44, 9, 4, c);
      fillRoundRect(188, y, 44, 9, 4, c);
    }
  }
  int ch = divination_hexagram_changed_number(dgDiv.hex_values);
  if (ch >= 1 && divination_changing_line_count(dgDiv.hex_values) > 0) {
    char b[40]; snprintf(b, sizeof(b), "变卦 %s", divination_hexagram_name(ch));
    dgMixL(112, 196, b, D_PURPLE);
  }
  dgWrapC(180, 218, divination_hexagram_advice(n), COL(70, 80, 96), 236, 22, 3);
}

// 骰子：三颗骰面画点，总和决定大小
static void dgDieFace(int cx, int cy, int size, uint8_t v) {
  fillRoundRect(cx - size / 2, cy - size / 2, size, size, 8, D_WHITE);
  rect(cx - size / 2, cy - size / 2, size, size, COL(190, 196, 206), 2);
  static const int8_t pos[7][7] = {
    {-1},                                        // 0 不用
    {4, -1},                                     // 1 中
    {0, 8, -1},                                  // 2 左上 右下
    {0, 4, 8, -1},                               // 3 左上 中 右下
    {0, 2, 6, 8, -1},                            // 4 四角
    {0, 2, 4, 6, 8, -1},                         // 5
    {0, 2, 3, 5, 6, 8, -1},                      // 6 两列各三点
  };
  if (v < 1 || v > 6) v = 1;
  int step = size / 3;
  for (int i = 0; i < 6 && pos[v][i] >= 0; i++) {
    int gx = pos[v][i] % 3, gy = pos[v][i] / 3;
    fillCircle(cx - step + gx * step, cy - step + gy * step, 4, COL(40, 48, 62));
  }
}

static void dgDivDice() {
  fillCircle(180, 180, 180, COL(238, 246, 250));
  drawText(180, 26, "掷骰", D_NAVY, 16, 1, 1);
  uint8_t sum = 0;
  for (int i = 0; i < DIVINATION_DICE_COUNT; i++) {
    uint8_t v = dgDiv.dice_values[i];
    sum += v;
    dgDieFace(112 + i * 68, 108, 60, v);
  }
  char b[32];
  snprintf(b, sizeof(b), "合计 %d", sum);
  wbDrawMix(180, 158, b, D_NAVY);
  divination_dice_outcome_t oc = divination_dice_outcome(sum);
  const char *on = (oc == DIVINATION_DICE_OUTCOME_SMALL) ? "小" :
                   (oc == DIVINATION_DICE_OUTCOME_BIG) ? "大" : "免费重掷";
  fillRoundRect(140, 182, 80, 28, 14,
                oc == DIVINATION_DICE_OUTCOME_REROLL ? D_PURPLE : D_ORANGE);
  drawText(180, 186, on, D_WHITE, 16, 1, 1);
  dgWrapC(180, 224, divination_dice_advice(sum), COL(70, 86, 100), 236, 22, 3);
}

static void dgDivPage() {
  if (dgDivView == 1)      dgDivSign();
  else if (dgDivView == 2) dgDivReading();
  else if (dgDivView == 3) dgDivHex();
  else if (dgDivView == 4) dgDivDice();
  else                     dgDivMenu();
  // 统一的返回键：左上角小圆（距圆心 153 + 16 = 169，贴内弧不裁边）
  fillCircle(64, 64, 16, COL(232, 226, 214));
  drawText(64, 56, "<", D_NAVY, 16, 1, 1);
}

static void dgDivTap(int x, int y) {
  dgDivSyncDay();
  if (hit(x, y, 64, 64, 24)) {                 // 返回：结果页 -> 菜单 -> 状态中心
    if (dgDivView == 0) dgPage = 1;
    else dgDivView = 0;
    render(); return;
  }
  if (dgDivView == 1) { dgDivView = 2; render(); return; }
  if (dgDivView == 2) { dgDivView = 1; render(); return; }
  if (dgDivView == 3 || dgDivView == 4) { dgDivView = 0; render(); return; }
  if (hit(x, y, 180, 112, 50)) {
    if (dgDivDraw(0)) { dgDivView = 1; dgSave(); }
    render(); return;
  }
  if (hit(x, y, 112, 226, 44)) {
    dgDivCast(); dgDivView = 3; dgSave(); render(); return;
  }
  if (hit(x, y, 248, 226, 44)) {
    dgDivRoll(); dgDivView = 4; dgSave(); render(); return;
  }
  dgPage = 1; render();
}

// ------------------------------------------------------------ 小游戏（第 10 页 = 目录，第 11 页 = 游戏中）
// 上游 19 款小游戏全部编进来。它们都是照 240x240 画布写的，本机用
// src/dango/gfx_shim.cpp 把 display_* 原语贴到圆屏正中（不缩放）。
//
// 视觉：240 方屏当作一台**电视机**——顶部两根天线，屏幕外面一圈机身描边，
// 底部一条控制条上放 5 个虚拟键。这样"方屏被圆玻璃裁角"看着像电视被挡住，
// 而不是布局没适配。
//
// 上游那套 A / B / MENU / START / 方向键在触摸上的对应：
//   屏幕里点一下        -> A（跳/抓/确认）
//   点格子（翻牌/挖宝/五子棋） -> 光标移到该格 + A
//   底部按键条         -> 暂（START）/ <（LEFT）/ A / >（RIGHT）/ 退（B·MENU）
//   屏幕里滑动          -> 方向键（探索/幸存者/跑酷要走位）
// 接零食是唯一用 input_is_down()「按住」的，触摸拿不到按住态，改成点哪去哪。
extern "C" {
#include "src/dango/game.h"
#include "src/dango/game_memory.h"
#include "src/dango/game_simon.h"
#include "src/dango/game_dig.h"
#include "src/dango/game_snack.h"
#include "src/dango/game_dino.h"
#include "src/dango/game_fish.h"
#include "src/dango/game_train.h"
#include "src/dango/game_gomoku.h"
#include "src/dango/game_flappy.h"
#include "src/dango/game_jump.h"
#include "src/dango/game_parkour.h"
#include "src/dango/game_pinball.h"
#include "src/dango/game_rhythm.h"
#include "src/dango/game_explore.h"
#include "src/dango/game_survivor.h"
#include "src/dango/game_battle.h"
#include "src/dango/game_boss.h"
#include "src/dango/game_coop_breakout.h"
#include "src/dango/game_rpg.h"
}

// gfx_shim.cpp：触摸只有 press 没有 release，「按住」类游戏靠它把键保持一小会儿
extern "C" void dgInputPulse(input_key_t key, uint16_t ms);

static memory_game_t      dgMem;
static simon_game_t       dgSim;
static dig_game_t         dgDig;
static snack_catch_game_t dgSnk;
static dino_game_t        dgDno;
static fish_game_t        dgFsh;
static train_game_t       dgTrn;
static gomoku_game_t      dgGmk;
static flappy_game_t      dgFlp;
static jump_game_t        dgJmp;
static parkour_game_t     dgPrk;
static pinball_game_t     dgPin;
static rhythm_game_t      dgRhy;
static explore_game_t     dgExp;
static survivor_game_t    dgSrv;
static battle_game_t      dgBtl;
static world_boss_game_t  dgBos;
static coop_breakout_game_t dgCop;
static rpg_game_t         dgRpg;
static uint32_t           dgExpMask[EXPLORE_MASK_WORDS];   // 探索地图的"已发现"位图，先不落盘

#define DG_GAME_N   19
#define DG_GC_ROWS  4

static uint8_t  dgGameId   = 0;
static uint8_t  dgGamePage = 0;      // 目录分页（4 个/页，共 5 页）
static bool     dgGameOver = false;
static bool     dgBestLoaded = false;
static uint32_t dgGameBest[DG_GAME_N] = { 0 };
static uint32_t dgGameLastMs = 0;

static const char *DG_GAME_KEY[DG_GAME_N] = {
  "gm.best", "gs.best", "gd.best", "gk.best", "gn.best",
  "gf.best", "gt.best", "gg.best", "gp.best", "gj.best",
  "gr.best", "gb.best", "gh.best", "ge.best", "gv.best",
  "gw.best", "gz.best", "gc.best", "gy.best",
};

static void dgBestLoad() {
  if (dgBestLoaded) return;
  dgPrefs.begin("rcfg", true);
  for (int i = 0; i < DG_GAME_N; i++) dgGameBest[i] = dgPrefs.getUInt(DG_GAME_KEY[i], 0);
  dgPrefs.end();
  dgBestLoaded = true;
}

static void dgBestSave(uint8_t id, uint32_t v) {
  if (id >= DG_GAME_N) return;
  dgPrefs.begin("rcfg", false);
  dgPrefs.putUInt(DG_GAME_KEY[id], v);
  dgPrefs.end();
}

// ---- 19 个结构体字段名并不统一（dino/jump/parkour/pinball 用 game_over、
//      coop/survivor/parkour/pinball 没有 best、rpg 用 phase），统一在这层抹平。
static bool dgGComplete() {
  switch (dgGameId) {
    case 0:  return dgMem.complete;
    case 1:  return dgSim.complete;
    case 2:  return dgDig.complete;
    case 3:  return dgSnk.complete;
    case 4:  return dgDno.game_over;
    case 5:  return dgFsh.complete;
    case 6:  return dgTrn.complete;
    case 7:  return dgGmk.phase == GOMOKU_PHASE_COMPLETE;
    case 8:  return dgFlp.complete;
    case 9:  return dgJmp.game_over;
    case 10: return dgPrk.game_over;
    case 11: return dgPin.game_over;
    case 12: return dgRhy.complete;
    case 13: return dgExp.complete;
    case 14: return dgSrv.complete;
    case 15: return dgBtl.complete;
    case 16: return dgBos.complete;
    case 17: return dgCop.complete;
    default: return dgRpg.phase == RPG_PHASE_RESULT;
  }
}

static bool dgGPaused() {
  switch (dgGameId) {
    case 0: case 2: case 6: case 15: case 17: return false;  // 上游本来就没有暂停
    case 1:  return dgSim.paused;
    case 3:  return dgSnk.paused;
    case 4:  return dgDno.paused;
    case 5:  return dgFsh.paused;
    case 7:  return dgGmk.paused;
    case 8:  return dgFlp.paused;
    case 9:  return dgJmp.paused;
    case 10: return dgPrk.paused;
    case 11: return dgPin.paused;
    case 12: return dgRhy.paused;
    case 16: return dgBos.paused;
    default: return false;
  }
}

static bool dgGExitReq() {
  switch (dgGameId) {
    case 0:  return dgMem.exit_requested;
    case 1:  return dgSim.exit_requested;
    case 2:  return dgDig.exit_requested;
    case 3:  return dgSnk.exit_requested;
    case 4:  return dgDno.exit_requested;
    case 5:  return dgFsh.exit_requested;
    case 6:  return dgTrn.exit_requested;
    case 7:  return dgGmk.exit_requested;
    case 8:  return dgFlp.exit_requested;
    case 9:  return dgJmp.exit_requested;
    case 10: return dgPrk.exit_requested;
    case 11: return dgPin.exit_requested;
    case 12: return dgRhy.exit_requested;
    case 13: return dgExp.exit_requested;
    case 14: return dgSrv.exit_requested;
    case 15: return dgBtl.exit_requested;
    case 16: return dgBos.exit_requested;
    case 17: return dgCop.exit_requested;
    default: return rpg_game_exit_requested(&dgRpg);
  }
}

static uint32_t dgGBest() {
  switch (dgGameId) {
    case 0:  return dgMem.best;
    case 1:  return dgSim.best;
    case 2:  return dgDig.best;
    case 3:  return dgSnk.best;
    case 4:  return dgDno.best;
    case 5:  return dgFsh.best;
    case 6:  return dgTrn.best;
    case 8:  return dgFlp.best;
    case 9:  return dgJmp.best;
    case 12: return dgRhy.best;
    case 13: return dgExp.best;
    case 15: return dgBtl.best;
    case 16: return dgBos.best;
    default: return dgGameBest[dgGameId];     // 其余结构里不存 best，直接用缓存
  }
}

// 宠物形象：3 条进化路径 x 4 个阶段。本机只养一只，路径固定 0，阶段跟 dg.stage 走。
static uint8_t dgAvPath()  { return 0; }
static uint8_t dgAvStage() { return dg.stage > 3 ? 3 : (uint8_t)dg.stage; }

static void dgGameStart(uint8_t id) {
  dgBestLoad();
  dgGameId = id;
  dgGameOver = false;
  dgGameLastMs = millis();
  dgToast[0] = 0;              // 别把上一页的提示带进游戏画面
  const uint8_t stage = dgAvStage();
  const uint32_t seed = (uint32_t)millis();
  switch (id) {
    case 0:  memory_game_start(&dgMem, dgGameBest[0]); break;
    case 1:  simon_game_start(&dgSim, dgGameBest[1]); break;
    case 2:  dig_game_start(&dgDig, dgGameBest[2]); break;
    case 3:  snack_catch_start(&dgSnk, dgGameBest[3]); break;
    case 4:  dino_game_start(&dgDno, dgGameBest[4]); break;
    case 5:  fish_game_start(&dgFsh, dgGameBest[5]); break;
    case 6:  train_game_start(&dgTrn, dgGameBest[6]); break;
    case 7:  gomoku_game_start(&dgGmk, &dg, seed); break;
    case 8:  flappy_game_start(&dgFlp, dgAvPath(), stage, dgGameBest[8]); break;
    case 9:  jump_game_start(&dgJmp, dgGameBest[9], dgAvPath(), stage); break;
    case 10: parkour_game_start(&dgPrk, dgAvPath(), stage); break;
    case 11: pinball_game_start(&dgPin); break;
    case 12: rhythm_game_start(&dgRhy, dgGameBest[12]); break;
    case 13: explore_game_start(&dgExp, dgGameBest[13], dgExpMask); break;
    case 14: survivor_game_start(&dgSrv, seed, 1, 0, dgAvPath(), stage); break;
    case 15: battle_game_start(&dgBtl, dg.strength, dgWeapon.equipped,
                               weapon_attack_bonus((pet_weapon_t)dgWeapon.equipped),
                               dgGameBest[15]); break;
    case 16: world_boss_game_start(&dgBos, (uint16_t)dg.stage, dg.strength,
                                   dgWeapon.equipped,
                                   weapon_attack_bonus((pet_weapon_t)dgWeapon.equipped),
                                   dgGameBest[16]); break;
    case 17: coop_breakout_game_start(&dgCop, seed, 0, true); break;
    default: rpg_game_start(&dgRpg, &dg.rpg, &dg, &dgWeapon, seed); break;
  }
  dgPage = 11;
}

// 结算：分数换金币/心情，最高分落 NVS。只结一次（dgGameOver 挡重复）。
static void dgGameFinish() {
  game_result_t r;
  switch (dgGameId) {
    case 0:  r = memory_game_result(&dgMem); break;
    case 1:  r = simon_game_result(&dgSim); break;
    case 2:  r = dig_game_result(&dgDig); break;
    case 3:  r = snack_catch_result(&dgSnk); break;
    case 4:  r = dino_game_result(&dgDno); break;
    case 5:  r = fish_game_result(&dgFsh); break;
    case 6:  r = train_game_result(&dgTrn); break;
    case 7:  r = gomoku_game_result(&dgGmk); break;
    case 8:  r = flappy_game_result(&dgFlp); break;
    case 9:  r = jump_game_result(&dgJmp); break;
    case 10: r = parkour_game_result(&dgPrk); break;
    case 11: r = pinball_game_result(&dgPin); break;
    case 12: r = rhythm_game_result(&dgRhy); break;
    case 13: r = explore_game_result(&dgExp); break;
    case 14: r = survivor_game_result(&dgSrv); break;
    case 15: r = battle_game_result(&dgBtl); break;
    case 16: r = world_boss_game_result(&dgBos); break;
    case 17: r = coop_breakout_game_result(&dgCop); break;
    default:                                   // 迷宫冒险：经验/金币 rpg 内部已加到 pet 上
      memset(&r, 0, sizeof(r));
      break;
  }
  pet_game_reward_t rw;
  memset(&rw, 0, sizeof(rw));
  rw.score = r.score; rw.coins = r.coins; rw.happiness = r.happiness;
  rw.energy = r.energy; rw.strength = r.strength; rw.health = r.health;
  rw.victory = r.victory;
  pet_apply_game_reward(&dg, &rw);
  uint32_t best = dgGBest();
  if (best > dgGameBest[dgGameId]) {
    dgGameBest[dgGameId] = best;
    dgBestSave(dgGameId, best);
  }
  char b[44];
  if (r.score || r.coins) snprintf(b, sizeof(b), "%d分 得%d金币", r.score, r.coins);
  else                    snprintf(b, sizeof(b), "玩完了");
  dgSay(b);
  dgSave();
}

// ------------------------------------------------------------ 目录（5 页 x 4 行）
// 行高 42、间距 46（84/130/176/222，最低点 y=264）；卡片宽 240（60..300），
// 角点 (300,264) 到圆心 146 < 158，不会被圆切掉。
#define DG_GC_Y0   84
#define DG_GC_H    42
#define DG_GC_DY   46
#define DG_GC_X    60
#define DG_GC_W    240
#define DG_GC_PAGES ((DG_GAME_N + DG_GC_ROWS - 1) / DG_GC_ROWS)

static const char *DG_GAME_NM[DG_GAME_N] = {
  "翻牌记忆", "亮灯记序", "挖宝",     "接零食", "跳恐龙",
  "钓鱼",     "举重",     "五子棋",   "像素鸟", "跳跳乐",
  "跑酷",     "弹珠台",   "节拍",     "探索",   "幸存者",
  "对战",     "打首领",   "打砖块",   "迷宫冒险",
};
static const char *DG_GAME_DS[DG_GAME_N] = {
  "6对 点开配对", "亮灯 记顺序", "4x4 挖3宝",  "点屏 挪篮子", "点屏 跳过刺",
  "点屏 抓时机",  "点屏 对时机", "11路 对坨坨", "点屏 拍翅膀", "点屏 往上跳",
  "点屏 蹦障碍",  "左右 挡弹珠", "左右 踩节拍", "滑 走 点 挖", "滑 走 点 打",
  "点屏 攻击",    "点屏 攻击",   "左右 挡球",   "滑 走 点 打",
};
static const char *DG_GAME_IC[DG_GAME_N] = {
  "记", "序", "挖", "接", "跳", "鱼", "举", "棋", "鸟", "蹦",
  "跑", "弹", "拍", "探", "存", "战", "王", "砖", "险",
};
static const uint16_t DG_GAME_CC[DG_GAME_N] = {
  D_PURPLE, D_BLUE,   D_BROWN,  D_ORANGE, D_GREEN,
  D_SKY,    D_CORAL,  D_NAVY,   D_ORANGE, D_GREEN,
  D_PURPLE, D_BLUE,   D_CORAL,  D_GREEN,  D_NAVY,
  D_CORAL,  D_PURPLE, D_ORANGE, D_SKY,
};

static void dgGameList() {
  fillCircle(180, 180, 180, COL(250, 246, 238));
  drawText(180, 22, "小游戏", D_NAVY, 16, 1, 1);
  dgBestLoad();

  for (int i = 0; i < DG_GC_ROWS; i++) {
    int id = dgGamePage * DG_GC_ROWS + i;
    if (id >= DG_GAME_N) break;
    int y = DG_GC_Y0 + i * DG_GC_DY;
    fillRoundRect(DG_GC_X, y, DG_GC_W, DG_GC_H, 14, COL(255, 251, 240));
    fillCircle(DG_GC_X + 22, y + DG_GC_H / 2, 14, DG_GAME_CC[id]);
    drawText(DG_GC_X + 22, y + DG_GC_H / 2 - 8, DG_GAME_IC[id], D_WHITE, 16, 1, 1);
    drawText(DG_GC_X + 44, y + 2, DG_GAME_NM[id], D_NAVY, 16, 1, 0);
    drawText(DG_GC_X + 44, y + 22, DG_GAME_DS[id], COL(140, 126, 106), 16, 1, 0);
    char b[16];
    if (dgGameBest[id]) snprintf(b, sizeof(b), "%u", (unsigned)dgGameBest[id]);
    else                snprintf(b, sizeof(b), "-");
    drawText(DG_GC_X + DG_GC_W - 8, y + 2, b, D_ORANGE, 16, 1, 2);
  }

  // 翻页：底部两个小圆 + 页码（y=306 处 r=132 < 143，在圆内）
  bool canPrev = dgGamePage > 0;
  bool canNext = dgGamePage + 1 < DG_GC_PAGES;
  fillCircle(132, 306, 15, canPrev ? COL(232, 226, 214) : COL(240, 236, 228));
  drawText(132, 298, "<", canPrev ? D_NAVY : COL(196, 190, 180), 16, 1, 1);
  fillCircle(228, 306, 15, canNext ? COL(232, 226, 214) : COL(240, 236, 228));
  drawText(228, 298, ">", canNext ? D_NAVY : COL(196, 190, 180), 16, 1, 1);
  char pg[12];
  snprintf(pg, sizeof(pg), "%d/%d", dgGamePage + 1, DG_GC_PAGES);
  drawText(180, 298, pg, COL(150, 138, 120), 16, 1, 1);

  fillCircle(64, 64, 16, COL(232, 226, 214));
  drawText(64, 56, "<", D_NAVY, 16, 1, 1);
}

static void dgGameListTap(int x, int y) {
  if (hit(x, y, 64, 64, 24)) { dgPage = 1; render(); return; }
  if (hit(x, y, 132, 306, 22)) {
    if (dgGamePage > 0) { dgGamePage--; render(); }
    return;
  }
  if (hit(x, y, 228, 306, 22)) {
    if (dgGamePage + 1 < DG_GC_PAGES) { dgGamePage++; render(); }
    return;
  }
  for (int i = 0; i < DG_GC_ROWS; i++) {
    int id = dgGamePage * DG_GC_ROWS + i;
    if (id >= DG_GAME_N) break;
    // 矩形判定：行距 46、用 hit(r=46) 的圆会盖到上下两行
    if (x >= DG_GC_X && x <= DG_GC_X + DG_GC_W &&
        y >= DG_GC_Y0 + i * DG_GC_DY &&
        y <= DG_GC_Y0 + i * DG_GC_DY + DG_GC_H) {
      dgGameStart((uint8_t)id); render(); return;
    }
  }
  dgPage = 1; render();
}

// ------------------------------------------------------------ 电视机
// 240 屏占住 60..300，外面只剩一圈 60px 宽的"边角料"。这圈不是矩形，上窄下宽、
// 四角还被圆玻璃切掉 —— 所以按键不再画成圆球（球放边上既浪费面积又脱离弧线），
// 而是让每颗键**外缘贴圆玻璃、内缘贴方框直线**，形状由逐行/逐列求交得到：
//   顶部 y 4..56    「暂」60..170   「退」190..300  （中间 20px 留给天线）
//   左右 x 6..58 / 302..354，y 66..294  两条贴弧的竖月牙
//   底部 y 304..358  整条横月牙 = 「确」
// 五块加起来正好铺满圆与方框之间的全部空间，一像素不出圆。
// 屏幕外框线在按键**之后**画，压在键的内边缘上，层次才分明。
#define DG_EV_T_Y0    4
#define DG_EV_T_Y1   53
#define DG_EV_T_LX1 170
#define DG_EV_T_RX0 190
#define DG_EV_S_X0    6
#define DG_EV_S_X1   54
#define DG_EV_S_Y0   66
#define DG_EV_S_Y1  294
#define DG_EV_B_Y0  305
#define DG_EV_B_Y1  358

// 按键语义（dgTvPadHit 的返回值）
#define DG_TV_PAD_START 0
#define DG_TV_PAD_MENU  1
#define DG_TV_PAD_OK    2
#define DG_TV_PAD_LEFT  3
#define DG_TV_PAD_RIGHT 4

static void dgTvMask() {
  uint16_t bg = COL(16, 18, 26);
  fillRect(0,   0,  60, 360, bg);      // 左
  fillRect(300, 0,  60, 360, bg);      // 右
  fillRect(60,  0, 240, 60,  bg);      // 上
  fillRect(60, 300, 240, 60, bg);      // 下
}

// 横跨块：逐行填 [x0,x1] ∩ 圆内（顶/底两块梯形）
static void dgEdgeRows(int x0, int x1, int y0, int y1, uint16_t col) {
  for (int y = y0; y <= y1; y++) {
    int dy = y - 180;
    int sq = 32400 - dy * dy;
    if (sq <= 4) continue;
    int hw = (int)sqrtf((float)sq) - 2;          // 外缘内缩 2px，别贴死玻璃边
    int a = x0 > 180 - hw ? x0 : 180 - hw;
    int b = x1 < 180 + hw ? x1 : 180 + hw;
    if (b >= a) fillRect(a, y, b - a + 1, 1, col);
  }
}

// 竖跨块：逐列填 [y0,y1] ∩ 圆内（左右两条月牙）
static void dgEdgeCols(int x0, int x1, int y0, int y1, uint16_t col) {
  for (int x = x0; x <= x1; x++) {
    int dx = x - 180;
    int sq = 32400 - dx * dx;
    if (sq <= 4) continue;
    int hh = (int)sqrtf((float)sq) - 2;
    int a = y0 > 180 - hh ? y0 : 180 - hh;
    int b = y1 < 180 + hh ? y1 : 180 + hh;
    if (b >= a) fillRect(x, a, 1, b - a + 1, col);
  }
}

static void dgTvPad() {
  // 配色：机身(16,18,26) → 外框(26,30,40) → 内框(42,48,62) → 键面，四级台阶拉开层次。
  // 四颗键四个色相，摸黑也知道按的是哪颗：
  //   暂停=青绿（功能性开关）  左右=蓝灰（方向，用得最多，故意压得最暗最不抢眼）
  //   退出=砖红（破坏性）      确定=暖橙（主操作，全屏最亮）
  const uint16_t kPause = COL(52, 146, 132);   // 暂停：青绿，和左右蓝灰分开
  const uint16_t kLR    = COL(104, 116, 142);  // 左右：中性蓝灰
  const uint16_t kQuit  = COL(178, 76, 70);    // 退出：砖红
  const uint16_t kOk    = COL(238, 148, 60);   // 确定：暖橙（最亮，唯一的"积极"色）

  dgEdgeRows(60, DG_EV_T_LX1, DG_EV_T_Y0, DG_EV_T_Y1, kPause);           // 暂停
  dgEdgeRows(DG_EV_T_RX0, 300, DG_EV_T_Y0, DG_EV_T_Y1, kQuit);           // 退出
  dgEdgeCols(DG_EV_S_X0, DG_EV_S_X1, DG_EV_S_Y0, DG_EV_S_Y1, kLR);       // ◀
  dgEdgeCols(360 - DG_EV_S_X1, 360 - DG_EV_S_X0,
             DG_EV_S_Y0, DG_EV_S_Y1, kLR);                               // ▶
  dgEdgeRows(60, 300, DG_EV_B_Y0, DG_EV_B_Y1, kOk);                      // 确定

  // 字按"该行圆内可见宽度"居中，不是按块的名义边界：
  // y=32 那一行左块实际可见 78..170（中心 124），右块 190..282（中心 236）。
  drawText(124, 32, "暂停", D_WHITE, 16, 1, 1);
  drawText(236, 32, "退出", D_WHITE, 16, 1, 1);
  // 左右用实心三角：16 号字的 "<" ">" 只有 8px 宽，在月牙上细得看不见
  const uint16_t kArrow = COL(232, 238, 250);
  fillTri(34, 171, 34, 189, 22, 180, kArrow);      // ◀ 尖端朝左
  fillTri(326, 171, 326, 189, 338, 180, kArrow);   // ▶ 尖端朝右
  drawText(180, 322, "确定", D_WHITE, 16, 1, 1);
}

static void dgTvBezel() {
  // 天线走在顶部两键之间的 20px 缝里
  line(180, 56, 180, 16, COL(86, 92, 108), 2);
  fillCircle(180, 14, 5, COL(146, 152, 168));
  // 屏幕外框两层：内层(42,48,62) 把四颗键和画面隔开，外层(26,30,40)融进机身。
  // 画在按键之后压住内边缘 —— 键和画面之间才有条明确的分界。
  rect(58, 58, 244, 244, COL(42, 48, 62), 2);
  rect(56, 56, 248, 248, COL(26, 30, 40), 1);
}

// 按键命中：整圈边角料按象限分给五颗键，返回 DG_TV_PAD_*，否则 -1
static int dgTvPadHit(int x, int y) {
  int dx = x - 180, dy = y - 180;
  if (dx * dx + dy * dy > 174 * 174) return -1;      // 圆玻璃之外，本来也摸不到
  if (y <= DG_EV_T_Y1) return (x < 180) ? DG_TV_PAD_START : DG_TV_PAD_MENU;
  if (y >= DG_EV_B_Y0) return DG_TV_PAD_OK;
  if (x <= DG_EV_S_X1) return DG_TV_PAD_LEFT;
  if (x >= 360 - DG_EV_S_X1) return DG_TV_PAD_RIGHT;
  return -1;
}

// 游戏画面：先铺一层深色底当"机身"，再让上游把 240 方框画在中间。
static void dgGamePlay() {
  fillCircle(180, 180, 180, COL(16, 18, 26));
  uint32_t now = millis();
  uint32_t dt = now - dgGameLastMs;
  dgGameLastMs = now;
  if (dt > 250) dt = 250;

  switch (dgGameId) {
    case 0:  memory_game_update(&dgMem, dt);      memory_game_draw(&dgMem, now); break;
    case 1:  simon_game_update(&dgSim, dt);       simon_game_draw(&dgSim, now); break;
    case 2:  dig_game_update(&dgDig, dt);         dig_game_draw(&dgDig, now); break;
    case 3:  snack_catch_update(&dgSnk, dt);      snack_catch_draw(&dgSnk, now); break;
    case 4:  dino_game_update(&dgDno, dt);        dino_game_draw(&dgDno, now); break;
    case 5:  fish_game_update(&dgFsh, dt);        fish_game_draw(&dgFsh, now); break;
    case 6:  train_game_update(&dgTrn, dt);       train_game_draw(&dgTrn, now); break;
    case 7:  gomoku_game_update(&dgGmk, dt);      gomoku_game_draw(&dgGmk, now); break;
    case 8:  flappy_game_update(&dgFlp, dt);      flappy_game_draw(&dgFlp, now); break;
    case 9:  jump_game_update(&dgJmp, dt);        jump_game_draw(&dgJmp, now); break;
    case 10: parkour_game_update(&dgPrk, dt);     parkour_game_draw(&dgPrk, now); break;
    case 11: pinball_game_update(&dgPin, dt);     pinball_game_draw(&dgPin, now); break;
    case 12: rhythm_game_update(&dgRhy, dt);      rhythm_game_draw(&dgRhy, now); break;
    case 13: explore_game_update(&dgExp, dt);     explore_game_draw(&dgExp, now); break;
    case 14: survivor_game_update(&dgSrv, dt);    survivor_game_draw(&dgSrv, now); break;
    case 15: battle_game_update(&dgBtl, dt);      battle_game_draw(&dgBtl, now); break;
    case 16: world_boss_game_update(&dgBos, dt);  world_boss_game_draw(&dgBos, now); break;
    case 17: {
      // 上游是双人协作打砖块：update 要一个"当前按住什么"的位掩码。
      // 单机就给 0，左右靠 set_remote_input 那套走键盘事件，不重复计数。
      coop_breakout_game_update(&dgCop, dt, 0);
      coop_breakout_game_draw(&dgCop, now);
      break;
    }
    default: rpg_game_update(&dgRpg, dt);         rpg_game_draw(&dgRpg, now); break;
  }
  if (dgGComplete() && !dgGameOver) { dgGameOver = true; dgGameFinish(); }

  // 上游 19 款都是按 240x240 / 8px 字排版写的，本机中文只能 16px，
  // 某些界面（RPG 地图、BOSS 状态）会画到 240 之外。这里把方框外的四条
  // 直接刷成机身色——溢出的部分被"电视外壳"挡住，不会脏到圆屏边缘。
  dgTvMask();
  dgTvPad();      // 先按键（铺满方框外那圈），框线再压上去
  dgTvBezel();

  // 游戏页没有独立的 toast 带（画面被上游占满），压在方框下部 246..268，
  // 只在有提示时出现两秒。「有一半游戏上游没做暂停」，按了没反应要靠它说话。
  if (dgToast[0] && millis() < dgToastUntil) {
    int w = textWidth(dgToast, 16, 1) + 24;
    if (w > 220) w = 220;
    fillRoundRect(180 - w / 2, 246, w, 22, 11, COL(16, 22, 30));
    drawText(180, 248, dgToast, C_WHITE, 16, 1, 1);
  }

  // 暂停遮罩：上游只把 paused 置位、自己画一句 PAUSED，这里补一层
  if (dgGPaused()) {
    fillRoundRect(96, 152, 168, 56, 16, COL(28, 34, 46));
    drawText(180, 166, "暂停", COL(255, 226, 140), 16, 2, 1);
  }
}

#define DG_LX (x - 60)
#define DG_LY (y - 60)

// 屏幕里的点击：能点格子的直接算格子，其余一律当 A
static void dgGameCanvasTap(int x, int y) {
  switch (dgGameId) {
    case 0: {                                   // 4x3 卡片：12 / 43 / 54
      int col = (DG_LX - 12) / 54, row = (DG_LY - 43) / 54;
      if (col >= 0 && col < 4 && row >= 0 && row < 3) {
        dgMem.cursor = (uint8_t)(row * 4 + col);
        memory_game_handle_key(&dgMem, INPUT_KEY_A);
      }
      return;
    }
    case 1: {                                   // 四块 100x96：(16,48)(124,48)(16,154)(124,154)
      int lx = DG_LX, ly = DG_LY;
      if (lx >= 0 && lx < 224 && ly >= 48 && ly < 250) {
        int lane = (lx >= 124 ? 1 : 0) + (ly >= 154 ? 2 : 0);
        static const input_key_t k[4] = { INPUT_KEY_B, INPUT_KEY_A,
                                          INPUT_KEY_LEFT, INPUT_KEY_RIGHT };
        simon_game_handle_key(&dgSim, k[lane]);
      }
      return;
    }
    case 2: {                                   // 4x4 方格：16 / 47 / 53x38
      int col = (DG_LX - 16) / 53, row = (DG_LY - 47) / 38;
      if (col >= 0 && col < DIG_GRID_WIDTH && row >= 0 && row < DIG_GRID_HEIGHT) {
        dgDig.cursor = (uint8_t)(row * DIG_GRID_WIDTH + col);
        dig_game_handle_key(&dgDig, INPUT_KEY_A);
      }
      return;
    }
    case 3: {                                   // 接零食：点哪去哪（上游是按住左右）
      int lx = DG_LX;
      if (lx < 0) lx = 0;
      if (lx > 218) lx = 218;
      dgSnk.player_x = (float)lx;
      return;
    }
    case 7: {                                   // 五子棋：11 路，36 / 46 / 16
      int col = (DG_LX - 36 + 8) / 16, row = (DG_LY - 46 + 8) / 16;
      if (col >= 0 && col < GOMOKU_BOARD_SIZE && row >= 0 && row < GOMOKU_BOARD_SIZE) {
        dgGmk.cursor = (uint8_t)(row * GOMOKU_BOARD_SIZE + col);
        gomoku_game_handle_key(&dgGmk, INPUT_KEY_A);
      }
      return;
    }
    default: break;
  }
  // 其余 15 款：点一下就是 A
  switch (dgGameId) {
    case 4:  dino_game_handle_key(&dgDno, INPUT_KEY_A); break;
    case 5:  fish_game_handle_key(&dgFsh, INPUT_KEY_A); break;
    case 6:  train_game_handle_key(&dgTrn, INPUT_KEY_A); break;
    case 8:  flappy_game_handle_key(&dgFlp, INPUT_KEY_A); break;
    case 9:  jump_game_handle_key(&dgJmp, INPUT_KEY_A); break;
    case 10: parkour_game_handle_key(&dgPrk, INPUT_KEY_A); break;
    case 11: pinball_game_handle_key(&dgPin, INPUT_KEY_A); break;
    case 12: rhythm_game_handle_key(&dgRhy, INPUT_KEY_A); break;
    case 13: explore_game_handle_key(&dgExp, INPUT_KEY_A); break;
    case 14: survivor_game_handle_key(&dgSrv, INPUT_KEY_A); break;
    case 15: battle_game_handle_key(&dgBtl, INPUT_KEY_A); break;
    case 16: world_boss_game_handle_key(&dgBos, INPUT_KEY_A); break;
    case 17: coop_breakout_game_handle_key(&dgCop, INPUT_KEY_A); break;
    case 18: rpg_game_handle_key(&dgRpg, INPUT_KEY_A); break;
    default: break;
  }
}

// 把任意 input_key_t 喂给当前游戏（退出/暂停/方向共用一张表）
static void dgGameKey(input_key_t k) {
  // 先置「按住」脉冲：走位/拨板/加速这几款只读 input_is_down()，不看 handle_key()
  dgInputPulse(k, 180);
  switch (dgGameId) {
    case 0:  memory_game_handle_key(&dgMem, k); break;
    case 1:  simon_game_handle_key(&dgSim, k); break;
    case 2:  dig_game_handle_key(&dgDig, k); break;
    case 3:  snack_catch_handle_key(&dgSnk, k); break;
    case 4:  dino_game_handle_key(&dgDno, k); break;
    case 5:  fish_game_handle_key(&dgFsh, k); break;
    case 6:  train_game_handle_key(&dgTrn, k); break;
    case 7:  gomoku_game_handle_key(&dgGmk, k); break;
    case 8:  flappy_game_handle_key(&dgFlp, k); break;
    case 9:  jump_game_handle_key(&dgJmp, k); break;
    case 10: parkour_game_handle_key(&dgPrk, k); break;
    case 11: pinball_game_handle_key(&dgPin, k); break;
    case 12: rhythm_game_handle_key(&dgRhy, k); break;
    case 13: explore_game_handle_key(&dgExp, k); break;
    case 14: survivor_game_handle_key(&dgSrv, k); break;
    case 15: battle_game_handle_key(&dgBtl, k); break;
    case 16: world_boss_game_handle_key(&dgBos, k); break;
    case 17: coop_breakout_game_handle_key(&dgCop, k); break;
    default: rpg_game_handle_key(&dgRpg, k); break;
  }
}

static void dgGamePlayTap(int x, int y) {
  // 玩完了：点一下回目录（上游要按 A 或 B，触摸上没有，这里代劳）
  if (dgGComplete()) { dgPage = 10; render(); return; }

  int pad = dgTvPadHit(x, y);
  if (pad >= 0) {
    switch (pad) {
      case DG_TV_PAD_START: {                                            // 暂停/继续
        bool was = dgGPaused();
        dgGameKey(INPUT_KEY_START);
        // 按完还不在暂停态 = 这款上游压根没做暂停（翻牌/挖宝/认路/对战那几款）
        if (!was && !dgGPaused()) dgSay("这款没有暂停");
        render(); return;
      }
      case DG_TV_PAD_LEFT:  dgGameKey(INPUT_KEY_LEFT);  render(); return;
      case DG_TV_PAD_RIGHT: dgGameKey(INPUT_KEY_RIGHT); render(); return;
      // 确定键在方框外，不能把坐标丢给 dgGameCanvasTap ——
      // 「接零食」会把它当成"点哪去哪"把角色瞬移到屏幕底部。
      case DG_TV_PAD_OK:    dgGameKey(INPUT_KEY_A);     render(); return;
      default:
        dgGameKey(INPUT_KEY_B);                                  // 退出
        dgGameKey(INPUT_KEY_MENU);                               // 有的只认 MENU
        dgGameFinish();
        dgPage = 10; render(); return;
    }
  }
  dgGameCanvasTap(x, y);
}

// 游戏里滑动 = 方向键（探索/幸存者/跑酷要走位）
static bool dgGameSwipe(char dir) {
  if (dgPage != 11) return false;
  input_key_t k = (dir == 'U') ? INPUT_KEY_UP
                : (dir == 'D') ? INPUT_KEY_DOWN
                : (dir == 'L') ? INPUT_KEY_LEFT : INPUT_KEY_RIGHT;
  dgGameKey(k);
  return true;
}

// ------------------------------------------------------------ 主渲染
static void dgUiRender() {
  dgTick();
  uint32_t t = millis();
  clear(C_DARK);
  if (dgPage == 11) { dgGamePlay(); return; }   // 游戏自己铺满整屏，连 toast 都不画
  dgBg();
  dgStats();
  dgMood();
  dgPetSprite(t);
  dgButtons();
  if (dgPage == 1) dgStatusPanel();
  else if (dgPage == 2) dgShop();
  else if (dgPage == 3) dgBag();
  else if (dgPage == 4) dgCareer();
  else if (dgPage == 5) dgFarmPage();
  else if (dgPage == 6) dgSeedPage();
  else if (dgPage == 7) dgWorkPage();
  else if (dgPage == 8) dgTravelPage();
  else if (dgPage == 9) dgDivPage();
  else if (dgPage == 10) dgGameList();

  if (dgToast[0] && millis() < dgToastUntil) {
    int w = textWidth(dgToast, 16, 1) + 24;
    if (w > 240) w = 240;
    // 主页 toast 压在顶部信息条上（方框下面的 298 已经是机身了，写在那儿看不见）；
    // 状态中心：底下两排圆键排到 314，toast 改到标题行 30。
    int ty = (dgPage == 1) ? 30 : (dgPage == 0 ? DGP_Y + 3 : 298);
    fillRoundRect(180 - w / 2, ty, w, 22, 11, COL(16, 22, 30));
    drawText(180, ty + 2, dgToast, C_WHITE, 16, 1, 1);
  }
}

// ------------------------------------------------------------ 返回一层（v3.6）
// 宠物页内部有 12 个子页，手势返回必须**一次只退一层**，不能从商店直接跳回主页：
//   游戏 11 -> 列表 10 -> 主页 0
//   选种子 6 -> 农场 5 -> 状态中心 1 -> 主页 0
//   占卜 9 先退内部视图（解签 2 -> 签文 1 -> 菜单 0），再退到状态中心
//   背包 3 -> 从哪进来回哪（底栏进来回主页，状态中心进来回中心）
// 返回 false = 已在主页，交给跨页返回（回应用中心）。这样"返回"才是逐层退。
static uint8_t dgBagFrom = 1;      // 背包的上一层：0 = 主页，1 = 状态中心
static bool dgBack() {
  if (dgPage == 0) return false;
  if (dgPage == 11) { dgPage = 10; return true; }   // 游戏中 -> 游戏列表
  if (dgPage == 10) { dgPage = 0;  return true; }   // 游戏列表 -> 主页
  if (dgPage == 9) {                                // 占卜：先退视图
    if (dgDivView == 2) { dgDivView = 1; return true; }
    if (dgDivView != 0) { dgDivView = 0; return true; }
    dgPage = 1; return true;
  }
  if (dgPage == 6) { dgPage = 5; return true; }     // 选种子 -> 农场
  if (dgPage == 3) { dgPage = dgBagFrom; return true; }
  if (dgPage == 1) { dgPage = 0; return true; }     // 状态中心 -> 主页
  dgPage = 1; return true;                          // 2/4/5/7/8 -> 状态中心
}

// ------------------------------------------------------------ 触摸
static void dgDoAction(int i) {
  switch (i) {
    case 0: dgBagFrom = 0; dgPage = 3; break;  // 苹果键 -> 背包（返回时回主页）
    case 1: dgClean(); break;
    case 2: dgGamePage = 0; dgPage = 10; break;   // 每次进目录都从第 1 页开始
    case 3: dgPage = 1; break;
    case 4: dgToggleSleep(); break;
  }
  if (dgPage == 0) dgSave();
}

static void dgUiTap(int x, int y) {
  dgTick();
  if (dgPage == 2) { dgShopTap(x, y); return; }
  if (dgPage == 3) { dgBagTap(x, y);  return; }
  if (dgPage == 4) { dgCareerTap(x, y); return; }
  if (dgPage == 5) { dgFarmTap(x, y); return; }
  if (dgPage == 6) { dgSeedTap(x, y); return; }
  if (dgPage == 7) { dgWorkTap(x, y); return; }
  if (dgPage == 8) { dgTravelTap(x, y); return; }
  if (dgPage == 9) { dgDivTap(x, y); return; }
  if (dgPage == 10) { dgGameListTap(x, y); return; }
  if (dgPage == 11) { dgGamePlayTap(x, y); return; }
  if (dgPage == 1) {
    // 六个圆键：商店/职业/农场/工作/旅行/占卜，点空白回主页
    static const uint8_t target[6] = { 2, 4, 5, 7, 8, 9 };
    for (int i = 0; i < 6; i++) {
      int cx = DG_HUB_X0 + (i % 3) * DG_HUB_DX;
      int cy = (i < 3) ? DG_HUB_Y1 : DG_HUB_Y2;
      if (hit(x, y, cx, cy, DG_HUB_R + 6)) {
        if (target[i] == 3) dgBagFrom = 1;     // 从状态中心进背包，返回时回中心
        dgPage = target[i];
        if (dgPage == 2) dgShopTop = 0;
        if (dgPage == 9) { dgDivSyncDay(); dgDivView = 0; }
        render(); return;
      }
    }
    dgPage = 0; render(); return;
  }

  // 底部 5 个动作键（间距 45，热区 21 不重叠）
  for (int i = 0; i < 5; i++) {
    if (hit(x, y, DG_BTN_X0 + i * DG_BTN_DX, DG_BTN_Y, 21)) {
      dgDoAction(i); render(); return;
    }
  }
  // 点顶部状态条 = 直接开状态页（方框内 4 条微状态那条横带）
  if (y >= DGP_Y + 28 && y <= DGP_Y + 54) { dgPage = 1; render(); return; }
  // 摸头：点方框里的坨坨（64×64 精灵占局部 88..152 / 94..158）
  if (x > DGP_X + 82 && x < DGP_X + 158 && y > DGP_Y + 78 && y < DGP_Y + 170) {
    dgPet(); dgSave(); render(); return;
  }
}
