#pragma once
// ============================================================
//  坨坨（Dango）· 主页界面
//  上游 digipet_-esp32 是 240x240 方屏：整块画面在这里**原样 1:1 居中**贴到 360 圆屏上
//  （offset 60,60；240 方框半对角 170 < 圆屏半径 180，能完整放进内切圆），
//  四周留下的环形空白正好当"掌机边框"，虚拟按键就画在那圈上。
//
//  坐标全部照抄上游，不做重排：
//    main/ui/ui_internal.h  HEADER_HEIGHT=28 / HOME_ROOM_END=164 / ICON_Y=205
//    main/ui/ui.c           HUD -> 房间 -> 坨坨 -> 底部图标栏 的绘制顺序
//    main/include/display.h DISPLAY_* 配色
//  像素素材来自上游 assets/sprites/*.png，由 tools/png2sprite.py 转成 RGB565（色键 0xF81F）。
// ============================================================
#include "pet_sprites.h"

#define DG_W        240
#define DG_H        240
#define DG_OX       60
#define DG_OY       60

#define DG_HEADER      28     // 上游 HEADER_HEIGHT
#define DG_ROOM_END    164    // 上游 HOME_ROOM_END
#define DG_ICON_Y      205    // 上游 ICON_Y
#define DG_ICON_SIZE   21     // 上游 icon_size
#define DG_ICON_R      10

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
// 底部控制区底色：上游 ui_draw_home 里写死 DISPLAY_RGB565(255,239,211)
#define D_DOCK_BG COL(255, 239, 211)

static uint8_t dgFocus = 0;          // 当前高亮的底部图标（0..4）
static uint8_t dgPanel = 0;          // 0 主页 / 1 状态页

// ------------------------------------------------------------ 基础贴图
static inline void dgPx(int x, int y, uint16_t c) {
  int sx = x + DG_OX, sy = y + DG_OY;
  if (sx < 0 || sy < 0 || sx >= 360 || sy >= 360) return;
  setPixel(sx, sy, c);
}
// 不透明大图整块贴（room_bg 没有透明像素，直接按行铺）
static void dgBlit(const uint16_t *px, int w, int h, int dx, int dy) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      uint16_t c = px[j * w + i];
      if (c == 0xF81F) continue;
      dgPx(dx + i, dy + j, c);
    }
}
// 带缩放的贴图（图标 32 -> 21）；最近邻，像素风缩小时不会糊成一团
static void dgBlitScaled(const uint16_t *px, int sw, int sh, int sx0, int sy0,
                         int dx, int dy, int dw, int dh) {
  for (int j = 0; j < dh; j++) {
    int sy = sy0 + j * sh / dh;
    for (int i = 0; i < dw; i++) {
      int sx = sx0 + i * sw / dw;
      uint16_t c = px[sy * sw + sx];
      if (c == 0xF81F) continue;
      dgPx(dx + i, dy + j, c);
    }
  }
}

// ------------------------------------------------------------ 坨坨精灵
// 上游 12 帧：行 = 路线（平衡/温柔/战斗），列 = 阶段（白团/软团/星团/团子王）。
// 蛋单独在 eggs.png 里，每个 34x44。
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

// ------------------------------------------------------------ HUD（上游 draw_home_header_status）
static void dgHud() {
  fillRect(DG_OX, DG_OY, DG_W, DG_HEADER, D_NAVY);
  drawText(DG_OX + 6, DG_OY + 6, "坨坨", D_WHITE, 16, 1, 0);
  // 年龄（上游 HOME_HEADER_RIGHT_X=207 右对齐）
  char age[20];
  uint32_t s = dg.age;
  if (s < 3600)       snprintf(age, sizeof(age), "%lu分", (unsigned long)(s / 60));
  else if (s < 86400) snprintf(age, sizeof(age), "%lu时", (unsigned long)(s / 3600));
  else                snprintf(age, sizeof(age), "%lu天", (unsigned long)(s / 86400));
  drawText(DG_OX + 207, DG_OY + 7, age, D_WHITE, 12, 1, 2);
  // 电量（上游 ui_draw_battery(209, 8, ...)）：外框 22x11 + 内胆
  int bx = DG_OX + 209, by = DG_OY + 8;
  int pct = gBat.valid ? gBat.socShow : 0;
  if (pct < 0) pct = 0;
  fillRect(bx, by, 22, 11, D_WHITE);
  fillRect(bx + 1, by + 1, 20, 9, D_BLACK);
  int w = 20 * pct / 100;
  if (w > 0) fillRect(bx + 1, by + 1, w, 9,
                      gBat.charging ? D_YELLOW : (pct <= 15 ? D_CORAL : D_GREEN));
  fillRect(bx + 22, by + 3, 2, 5, D_WHITE);
}

// 4 条状态（上游 draw_micro_stat：图标 x+7，槽 x+17,y=34,34x9，内胆 x+19,y=36）
#define dgfRect(x, y, w, h, c)  fillRect((x) + DG_OX, (y) + DG_OY, (w), (h), (c))
#define dgfCircle(x, y, r, c)   fillCircle((x) + DG_OX, (y) + DG_OY, (r), (c))
#define dgfTri(x1,y1,x2,y2,x3,y3,c) fillTri((x1)+DG_OX,(y1)+DG_OY,(x2)+DG_OX,(y2)+DG_OY,(x3)+DG_OX,(y3)+DG_OY,(c))

static void dgMicroStat(int x, int v, uint16_t iconCol, int kind) {
  int iy = 37;
  if (kind == 0) {                       // 苹果
    dgfCircle(x + 7, iy + 3, 4, iconCol);
    dgfRect(x + 7, iy - 3, 1, 4, D_BROWN);
    dgfCircle(x + 10, iy - 2, 2, D_GREEN);
  } else if (kind == 1) {                // 心
    dgfCircle(x + 5, iy + 2, 3, iconCol);
    dgfCircle(x + 9, iy + 2, 3, iconCol);
    dgfTri(x + 2, iy + 3, x + 12, iy + 3, x + 7, iy + 9, iconCol);
  } else if (kind == 2) {                // 闪电
    dgfRect(x + 8, iy - 2, 4, 4, iconCol);
    dgfRect(x + 5, iy + 2, 4, 4, iconCol);
    dgfTri(x + 8, iy - 3, x + 12, iy - 3, x + 8, iy + 2, iconCol);
  } else {                               // 泡泡
    dgfCircle(x + 7, iy + 3, 4, iconCol);
    dgfCircle(x + 6, iy + 2, 1, D_WHITE);
  }
  const int slotX = x + 17, slotY = 34, slotW = 34, slotH = 9;
  fillRoundRect(DG_OX + slotX, DG_OY + slotY, slotW, slotH, 4, D_NAVY);
  int p = v * 30 / DG_STAT_MAX;
  if (p > 0) {
    uint16_t c = v < 250 ? D_CORAL : (v < 500 ? D_YELLOW : D_GREEN);
    fillRect(DG_OX + slotX + 2, DG_OY + slotY + 2, p, 5, c);
  }
}

// ------------------------------------------------------------ 房间（上游 ui_draw_room）
static void dgRoom() {
  if (dg.phase == DG_PHASE_HOSPITAL) { dgBlit(DGS_ward, 240, 240, 0, 0); return; }
  if (dg.sick)                       { dgBlit(DGS_clinic, 240, 240, 0, 0); return; }
  dgBlit(DGS_room, 240, 136, 0, DG_HEADER);
  // 便便（上游：x=75+i*42, y=148, r=6 + 4）
  if (dg.stage != DG_STAGE_EGG) {
    int n = dg.poops > 3 ? 3 : dg.poops;
    for (int i = 0; i < n; i++) {
      int x = 75 + i * 42;
      fillCircle(DG_OX + x, DG_OY + 148, 6, D_BROWN);
      fillCircle(DG_OX + x + 4, DG_OY + 144, 4, D_BROWN);
    }
  }
}

// 坨坨本体：上游 home_pet_pose 让它站在房间地面，基线约 y=148
static void dgPetSprite(uint32_t t) {
  bool sleeping = dg.asleep;
  int bob = 0;
  if (!sleeping) bob = (int)(sinf((float)t / 900.0f) * 1.5f);
  int px = 88, py = 84 + bob;
  if (dg.stage == DG_STAGE_EGG) {
    // 蛋：eggs.png 里 3 颗并排，每颗 34x44，按路线取
    int row = dg.path > 2 ? 0 : dg.path;
    dgBlitScaled(DGS_eggs, 102, 44, row * 34, 0, 103, 90, 34, 44);
  } else {
    const uint16_t *sp = dgSpriteFor(dg.stage, dg.path);
    if (sp) dgBlit(sp, 64, 64, px, py);
  }
  // 睡觉的 Zzz（上游在床上冒，这里就地冒）
  if (sleeping) {
    for (int i = 0; i < 3; i++) {
      int ph = (int)((t / 700 + i) % 3);
      drawText(DG_OX + 150 + i * 8, DG_OY + 78 - ph * 9, "z", D_MINT, 16, 1, 0);
    }
  }
  // 生病：头顶汗滴（上游诊所界面另有处理，这里给主页一个可读提示）
  if (dg.sick && !sleeping) {
    int dy = (int)((t / 400) % 3);
    fillCircle(DG_OX + 152, DG_OY + 84 + dy, 3, D_SKY);
  }
}

// ------------------------------------------------------------ 底部图标栏（上游 s_dock_colors）
static const uint16_t dgDockColor[5] = { D_ORANGE, D_PINK, D_GREEN, D_YELLOW, D_PURPLE };
static const uint8_t  dgDockSprite[5] = { 0, 5, 2, 7, 6 };   // action_icons 里对应的格子
static const char    *dgDockName[5] = { "喂食", "清洁", "玩耍", "状态", "睡觉" };

static void dgDockIcon(int idx, int cx, int cy) {
  int half = DG_ICON_SIZE / 2;
  fillRoundRect(DG_OX + cx - half, DG_OY + cy - half, DG_ICON_SIZE, DG_ICON_SIZE, 4,
                dgDockColor[idx]);
  int col = dgDockSprite[idx] % 4, row = dgDockSprite[idx] / 4;
  dgBlitScaled(DGS_actions, 128, 96, col * 32, row * 32,
               cx - half, cy - half, DG_ICON_SIZE, DG_ICON_SIZE);
}

static void dgDock() {
  fillRect(DG_OX, DG_OY + DG_ROOM_END, DG_W, DG_H - DG_ROOM_END, D_DOCK_BG);
  fillRect(DG_OX, DG_OY + DG_ROOM_END, DG_W, 3, D_ORANGE);
  // 当前动作名胶囊（上游 y=166，圆角 5，深蓝底黄字）
  char cond[32];
  const char *name = dgDockName[dgFocus];
  if (dg.phase == DG_PHASE_HOSPITAL) {
    snprintf(cond, sizeof(cond), "住院中 剩%d分", (int)((DG_HOSPITAL_SECONDS - dg.treatSec) / 60));
    name = cond;
  } else if (dg.sick) {
    snprintf(cond, sizeof(cond), "%s", DG_DIS_CN[dg.dis]);
    name = cond;
  }
  int w = textWidth(name, 16, 1) + 18;
  fillRoundRect(DG_OX + 120 - w / 2, DG_OY + 166, w, 17, 5, D_NAVY);
  drawText(DG_OX + 120, DG_OY + 167, name, D_YELLOW, 16, 1, 1);
  // 5 个图标等距：240 宽，间距 36，中心对称
  for (int i = 0; i < 5; i++) dgDockIcon(i, 48 + i * 36, DG_ICON_Y);
  const char *hint = (dg.sick && dg.phase != DG_PHASE_HOSPITAL) ? "去状态页喂药" : "点图标 摸头";
  if (dgPanel == 0) drawText(DG_OX + 120, DG_OY + 222, hint, D_NAVY, 16, 1, 1);
}

// ------------------------------------------------------------ 虚拟按键（圆屏边缘那圈边框）
// 上游是左/右/OK 三个实体键。这块屏只有触摸，且 240x240 画面已经占满内切圆，
// 所以把三个键画到内容区外的环形边框上：左/右在 3 点/9 点方向，OK 在 6 点。
// 尺寸都按「中心距圆心 + 半径 <= 158」算过，不然会被圆玻璃切掉。
#define DG_VK_LX 40
#define DG_VK_RX 320
#define DG_VKY  180
#define DG_VKR  15
#define DG_VK_OKY 318

static void dgArrow(int cx, int cy, bool left) {
  int d = left ? -1 : 1;
  fillTri(cx + d * 6, cy - 7, cx + d * 6, cy + 7, cx - d * 6, cy, D_WHITE);
}
static void dgVirtualKeys() {
  fillCircle(DG_VK_LX, DG_VKY, DG_VKR, D_NAVY);
  dgArrow(DG_VK_LX, DG_VKY, true);
  fillCircle(DG_VK_RX, DG_VKY, DG_VKR, D_NAVY);
  dgArrow(DG_VK_RX, DG_VKY, false);
  fillCircle(180, DG_VK_OKY, 16, D_NAVY);
  drawText(180, DG_VK_OKY - 8, "OK", D_YELLOW, 16, 1, 1);
}

// ------------------------------------------------------------ 状态页（覆盖在 240 画面之上）
static void dgStatusPanel() {
  fillRoundRect(DG_OX + 8, DG_OY + 32, 224, 196, 8, D_NAVY);
  drawText(DG_OX + 120, DG_OY + 40, "坨坨状态", D_YELLOW, 16, 1, 1);
  const char *nm[7] = { "饥饿", "开心", "精力", "清洁", "健康", "管教", "力量" };
  const uint16_t *pv[7] = { &dg.hunger, &dg.happiness, &dg.energy, &dg.hygiene,
                            &dg.health, &dg.discipline, &dg.strength };
  for (int i = 0; i < 7; i++) {
    int cy = 66 + i * 18;
    drawText(DG_OX + 20, DG_OY + cy, nm[i], D_LGRAY, 16, 1, 0);
    int slotW = 120;
    fillRoundRect(DG_OX + 76, DG_OY + cy + 4, slotW, 9, 4, D_BLACK);
    int w = (int)((long)(*pv[i]) * slotW / DG_STAT_MAX);
    if (w > 0) fillRect(DG_OX + 76, DG_OY + cy + 4, w, 9,
                        *pv[i] < 250 ? D_CORAL : (*pv[i] < 500 ? D_YELLOW : D_GREEN));
    char b[8]; snprintf(b, sizeof(b), "%d", *pv[i]);
    drawText(DG_OX + 200, DG_OY + cy, b, D_WHITE, 12, 1, 0);
  }
  char buf[48];
  snprintf(buf, sizeof(buf), "%s 体重%d 便便%d", DG_STAGE_CN[dg.stage], dg.weight, dg.poops);
  drawText(DG_OX + 120, DG_OY + 196, buf, D_MINT, 16, 1, 1);
  if (dg.sick) {
    drawText(DG_OX + 120, DG_OY + 216, DG_DIS_CN[dg.dis], D_CORAL, 16, 1, 1);
  } else {
    drawText(DG_OX + 120, DG_OY + 216, "健康", D_GREEN, 16, 1, 1);
  }
}

// ------------------------------------------------------------ 主渲染
static void dgUiRender() {
  dgTick();
  uint32_t t = millis();
  clear(C_DARK);
  // 画面外的"掌机边框"：深色底，让 240 方框看起来是嵌在设备里的一块屏
  fillCircle(180, 180, 158, COL(26, 30, 40));
  dgHud();
  dgRoom();
  dgPetSprite(t);
  dgMicroStat(7,   dg.hunger,    D_ORANGE, 0);
  dgMicroStat(64,  dg.happiness, D_PINK,   1);
  dgMicroStat(121, dg.energy,    D_YELLOW, 2);
  dgMicroStat(178, dg.hygiene,   D_SKY,    3);
  dgDock();
  dgVirtualKeys();
  if (dgPanel == 1) dgStatusPanel();

  if (dgToast[0] && millis() < dgToastUntil) {
    int w = (int)strlen(dgToast) * 16 + 20;
    if (w > 300) w = 300;
    fillRoundRect(180 - w / 2, 326, w, 22, 10, COL(16, 22, 30));
    drawText(180, 329, dgToast, C_WHITE, 16, 1, 1);
  }
}

// ------------------------------------------------------------ 触摸
static void dgUiTap(int x, int y) {
  dgTick();
  // 虚拟按键优先（在画面外，不会和游戏内容抢）
  if (hit(x, y, DG_VK_LX, DG_VKY, 26)) {
    dgFocus = (dgFocus + 4) % 5; render(); return;
  }
  if (hit(x, y, DG_VK_RX, DG_VKY, 26)) {
    dgFocus = (dgFocus + 1) % 5; render(); return;
  }
  if (hit(x, y, 180, DG_VK_OKY, 26)) {
    // OK = 执行当前高亮动作（上游 A 键确认）
    dgPanel = 0;
    switch (dgFocus) {
      case 0: dgFeed();  break;
      case 1: dgClean(); break;
      case 2: dgPet();   break;
      case 3: dgPanel = 1; break;
      case 4: dgToggleSleep(); break;
    }
    dgSave(); render(); return;
  }
  if (dgPanel == 1) { dgPanel = 0; render(); return; }

  // 底部图标栏：直接点（触摸把"左右选 + A 确认"合并成一次点击）
  int r = (y - (DG_OY + DG_ICON_Y));
  if (r > -14 && r < 14) {
    for (int i = 0; i < 5; i++) {
      int cx = DG_OX + 48 + i * 36;
      if (abs(x - cx) <= 16) {
        dgFocus = (uint8_t)i;
        switch (i) {
          case 0: dgFeed();  break;
          case 1: dgClean(); break;
          case 2: dgPet();   break;
          case 3: dgPanel = 1; break;
          case 4: dgToggleSleep(); break;
        }
        dgSave(); render(); return;
      }
    }
  }
  // 摸头：点画面里的坨坨
  if (x > DG_OX + 80 && x < DG_OX + 160 && y > DG_OY + 76 && y < DG_OY + 152) {
    dgPet(); dgSave(); render(); return;
  }
}
