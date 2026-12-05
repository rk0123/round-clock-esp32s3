#pragma once
// ============================================================
//  坨坨（Dango）· 360 圆屏 —— 上游 1:1 复刻 + 边缘按键层
//
//  这一版把宠物这一栏**整体交回上游**（digipet_-esp32 / dango_boy 板）：
//  ui_pet / ui_room / ui_status / career / farm / travel / divination / arcade
//  和 18 款小游戏全部由上游的 app_render() 画，app_handle_event() 处理输入。
//  本文件只剩两件事：
//
//    1) 每帧推一帧上游画面（app_update_game_state + app_render）；
//       上游按 240x240 画在画布上，gfx_shim 再 1.5 倍放大铺满 360 圆屏。
//    2) 在圆屏最外一圈画五颗虚拟键，把触摸翻译成上游的按键事件。
//
//  按键映射严格照上游语义，**不新增也不改写任何功能**：
//    「暂」= INPUT_KEY_START（上游 18 款游戏里 START 就是暂停）
//    「退」= INPUT_KEY_B     （上游所有页面的返回/取消）
//    「◀」「▶」= LEFT / RIGHT（上游菜单选择、游戏方向键）
//    「确」= INPUT_KEY_A     （上游的确认）
//    「确」长按 = A + LONG_PRESS + SOURCE_OK（上游 compact 三键方案里的"打开菜单"）
//
//  按键画成半透明浮层压在画面最外圈：上游 UI 铺满全屏的时候也不可能留出
//  一圈纯色边给按钮，半透明至少让底下的标题栏/提示条仍然读得出来。
//
//  上游的 240 方屏在 1.5 倍放大后四角会被圆玻璃切掉一点点 —— 这是全屏的代价，
//  切掉的是画面四角（本来就是背景），不影响任何文字和按钮。
// ============================================================

#include <math.h>

#include "src/dango/app_port.h"

// gfx_shim.cpp：给"按住型"游戏（走位/拨板/加速）打一个 180ms 的按下脉冲
extern "C" void dgInputPulse(int key, uint16_t ms);
// gfx_shim.cpp：画布落屏的缩放百分比（100 = 240 方框 1:1，110 = 主页放大到 264）
extern "C" int dgCanvasScale100;

// 当前是不是"方框模式"。只有上游主页（APP_SCREEN_HOME = 0）走全屏，
// 其余页面（选蛋/状态/商店/街机/游戏…）都是上游按 240 方屏排的版，
// 放大 1.5 倍会把标题、底栏顶到圆边上 —— 所以它们保持方框。
static bool dgBoxMode = false;

// 上游 display.h 的调色板（数值逐条照抄，保持跨页面一致）
#define D_WHITE   COL(255, 255, 255)
#define D_NAVY    COL(31, 45, 79)

// ------------------------------------------------------------ 帧循环
// 上游把「世界推进」和「画面刷新」分开：
//   app_advance_seconds(1)  —— 每秒一次，掉饱食度、作物生长、旅行到达
//   app_update_game_state() —— 每帧一次，给游戏步进
// 两个都由这里按主循环的真实间隔驱动，不自己造节拍。
static uint32_t dgLastFrameMs = 0;
static uint32_t dgSecAcc      = 0;
static bool     dgBooted      = false;

static void dgTvPad();          // 定义在下面（布局常量之后）
static void dgTvBezel();
static void dgPaintChrome();    // 按键 + 电视边框，事件重绘后要再压一遍

static void dgUiRender() {
  const uint32_t now = millis();
  if (!dgBooted) {
    dgBooted = true;
    dgLastFrameMs = now;
    dgUpstreamBoot();
  }
  uint32_t dt = now - dgLastFrameMs;
  dgLastFrameMs = now;
  if (dt > 3000) {
    // 中间离开过宠物页（在表盘/音乐页待了很久）：按真实经过的秒数把世界时间补上，
    // 否则一回到宠物页它还是走的时候那个状态，饱食度、作物、旅行全冻住。
    dgUpstreamSecond((dt - 200) / 1000);
    dt = 200;
  } else if (dt > 200) {
    dt = 200;                          // 卡过就别一次性补太多步
  }

  dgSecAcc += dt;
  if (dgSecAcc >= 1000) {
    uint32_t s = dgSecAcc / 1000;
    dgSecAcc -= s * 1000;
    dgUpstreamSecond(s);               // 只推世界，不额外重绘（紧跟的 frame 会画）
  }
  dgBoxMode = (dgUpstreamScreen() != 0);
  // 圆内最大只能放 254 边长的正方形（360/√2）。240 的画布放大到 264 已经吃掉
  // 四角一两个像素的背景了，再放大页眉和底部图标行就会被圆边咬掉 ——
  // 这正是"直接拉伸以后很多功能看不到"的原因。所以主页只放到 110，
  // 剩下的外圈（48px）整片给按键，谁也不压谁。
  dgCanvasScale100 = dgBoxMode ? 100 : 110;
  dgUpstreamFrame(dt);                 // 含 display_present → FB 已经是上游画面
  dgPaintChrome();                     // 再把按键压上去（两套布局见下）
}

// ------------------------------------------------------------ 按键布局
// 全屏（主页）用：画布 264 居中 → 48..312，外圈正好剩 48px 给按键，
// 键完全落在画布之外，一个像素都不压画面。这是圆屏能做到的"最大且不遮挡"。
// 顶部两块不能贴着 y=4 起：圆顶帽在 y=4 处只剩 x 142..218，任何横向长条
// 放上去左上/右上角都会被弧切掉一半（就是"按钮显示不全"）。
// 取 y=20 起、x 从 108 起，四角到圆心都在 176 以内，整块完整落在圆内。
#define DG_PAD_TLX0  108
#define DG_PAD_TLX1  176
#define DG_PAD_TRX0  184
#define DG_PAD_TRX1  252
#define DG_PAD_TY0    16
#define DG_PAD_TY1    46
// 侧键和底键同样不能"顺着圆弧收窄"—— 月牙形的两头会缩成细尖，看着就是缺角。
// 全部改成四角都在圆内的完整圆角块（rr=12 再把四角收进去一点，余量足够）：
//   侧键 30x148 @ x16..46 / y106..254（最外角半径 175）
//   底键 124x32 @ x118..242 / y314..346（最外角半径 177）
#define DG_PAD_SX0    16
#define DG_PAD_SX1    46
#define DG_PAD_SY0   106
#define DG_PAD_SY1   254
#define DG_PAD_OKX0  118
#define DG_PAD_OKX1  242
#define DG_PAD_OKY0  314
#define DG_PAD_OKY1  346

// ---- 方框模式（除主页以外的所有页面）：240x240 画面固定在 60..300，
//      四周那圈边角料整片分给五颗键（v3.7 的电视造型，位置一模一样）
#define DG_BOX_T_Y0    4
#define DG_BOX_T_Y1   53
#define DG_BOX_T_LX1 170
#define DG_BOX_T_RX0 190
#define DG_BOX_S_X0    6
#define DG_BOX_S_X1   54
#define DG_BOX_S_Y0   66
#define DG_BOX_S_Y1  294
#define DG_BOX_B_Y0  305
#define DG_BOX_B_Y1  358

// 语义编号
#define DG_PAD_START 0
#define DG_PAD_QUIT  1
#define DG_PAD_LEFT  2
#define DG_PAD_RIGHT 3
#define DG_PAD_OK    4

static int8_t  dgPadDown  = -1;      // 当前按住的键（画高亮用）
static uint32_t dgPadFlash = 0;      // 松开后残留高亮的截止时间

// 逐行填 [x0,x1] ∩ 圆内，再按 alpha 和已有画面混合（alpha 255 = 不透明）
static void dgPadRow(int x0, int x1, int y0, int y1, uint16_t col, uint8_t alpha) {
  for (int y = y0; y <= y1; y++) {
    if ((unsigned)y >= 360u) continue;
    int dy = y - 180;
    int sq = 32400 - dy * dy;
    if (sq <= 4) continue;
    int hw = (int)sqrtf((float)sq) - 2;
    int a = x0 > 180 - hw ? x0 : 180 - hw;
    int b = x1 < 180 + hw ? x1 : 180 + hw;
    if (b < a) continue;
    uint16_t *row = FB + (size_t)y * 360;
    for (int x = a; x <= b; x++) {
      row[x] = alpha >= 250 ? col : mix(row[x], col, alpha);
    }
  }
}

// 圆角矩形贴圆：逐行按圆角内缩，再与圆求交。
// 顶部那两块键用这个画 —— 四个角本来就是圆的，不能再用直角矩形。
static void dgPadRound(int x0, int x1, int y0, int y1, int rr,
                       uint16_t col, uint8_t alpha) {
  if (rr > (y1 - y0) / 2) rr = (y1 - y0) / 2;
  for (int y = y0; y <= y1; y++) {
    if ((unsigned)y >= 360u) continue;
    int d = y - y0, db = y1 - y;
    if (db < d) d = db;
    int inset = 0;
    if (d < rr) {
      const int t = rr - d;
      inset = rr - (int)sqrtf((float)(rr * rr - t * t));
    }
    int a = x0 + inset, b = x1 - inset;
    const int dy = y - 180;
    const int sq = 32400 - dy * dy;
    if (sq <= 4) continue;
    const int hw = (int)sqrtf((float)sq) - 2;
    if (a < 180 - hw) a = 180 - hw;
    if (b > 180 + hw) b = 180 + hw;
    if (b < a) continue;
    uint16_t *row = FB + (size_t)y * 360;
    for (int x = a; x <= b; x++) {
      row[x] = alpha >= 250 ? col : mix(row[x], col, alpha);
    }
  }
}

// 逐列填 [y0,y1] ∩ 圆内（左右两条竖条）
static void dgPadCol(int x0, int x1, int y0, int y1, uint16_t col, uint8_t alpha) {
  for (int x = x0; x <= x1; x++) {
    if ((unsigned)x >= 360u) continue;
    int dx = x - 180;
    int sq = 32400 - dx * dx;
    if (sq <= 4) continue;
    int hh = (int)sqrtf((float)sq) - 2;
    int a = y0 > 180 - hh ? y0 : 180 - hh;
    int b = y1 < 180 + hh ? y1 : 180 + hh;
    if (b < a) continue;
    for (int y = a; y <= b; y++) {
      uint16_t *p = FB + (size_t)y * 360 + x;
      *p = alpha >= 250 ? col : mix(*p, col, alpha);
    }
  }
}

// 五颗键的画法：两套布局。
//   全屏（主页）  —— 画面铺满圆，键只能骑在画面最外圈，靠低透明度让位；
//   方框（其它页）—— 画面 240x240 居中，四周那圈边角料整片是键，实色、不透明。
static void dgTvPad() {
  // 按键高亮到期就落回去（dgPadKey 只负责点亮，熄灭在这里做，避免多一个定时器）
  if (dgPadDown >= 0 && (int32_t)(millis() - dgPadFlash) >= 0) dgPadDown = -1;
  // 四色四义：暂停=青绿 左右=蓝灰 退出=砖红 确定=暖橙
  const uint16_t kPause = COL(52, 146, 132);
  const uint16_t kLR    = COL(104, 116, 142);
  const uint16_t kQuit  = COL(178, 76, 70);
  const uint16_t kOk    = COL(238, 148, 60);

  if (dgBoxMode) {
    // ---- 方框模式：实色。四周有真正的空地，用不着半透明。
    dgPadRow(60, DG_BOX_T_LX1, DG_BOX_T_Y0, DG_BOX_T_Y1, kPause, 255);
    dgPadRow(DG_BOX_T_RX0, 300, DG_BOX_T_Y0, DG_BOX_T_Y1, kQuit, 255);
    dgPadCol(DG_BOX_S_X0, DG_BOX_S_X1, DG_BOX_S_Y0, DG_BOX_S_Y1, kLR, 255);
    dgPadCol(360 - DG_BOX_S_X1, 360 - DG_BOX_S_X0,
             DG_BOX_S_Y0, DG_BOX_S_Y1, kLR, 255);
    dgPadRow(60, 300, DG_BOX_B_Y0, DG_BOX_B_Y1, kOk, 255);

    // 字按"该行圆内可见宽度"居中：y=32 那一行左块实际可见 78..170（中心 124）
    drawText(124, 32, "暂停", D_WHITE, 16, 1, 1);
    drawText(236, 32, "退出", D_WHITE, 16, 1, 1);
    const uint16_t kArrow = COL(232, 238, 250);
    fillTri(34, 171, 34, 189, 22, 180, kArrow);
    fillTri(326, 171, 326, 189, 338, 180, kArrow);
    drawText(180, 322, "确定", D_WHITE, 16, 1, 1);
    return;
  }

  // ---- 全屏模式（主页）：键整片落在画布外的 48px 圆环里，实色，不压画面
  const uint8_t a   = 236;
  const uint8_t aHi = 255;
  dgPadRound(DG_PAD_TLX0, DG_PAD_TLX1, DG_PAD_TY0, DG_PAD_TY1, 8, kPause,
             dgPadDown == DG_PAD_START ? aHi : a);
  dgPadRound(DG_PAD_TRX0, DG_PAD_TRX1, DG_PAD_TY0, DG_PAD_TY1, 8, kQuit,
             dgPadDown == DG_PAD_QUIT ? aHi : a);
  dgPadRound(DG_PAD_SX0, DG_PAD_SX1, DG_PAD_SY0, DG_PAD_SY1, 12, kLR,
             dgPadDown == DG_PAD_LEFT ? aHi : a);
  dgPadRound(360 - DG_PAD_SX1, 360 - DG_PAD_SX0, DG_PAD_SY0, DG_PAD_SY1, 12, kLR,
             dgPadDown == DG_PAD_RIGHT ? aHi : a);
  dgPadRound(DG_PAD_OKX0, DG_PAD_OKX1, DG_PAD_OKY0, DG_PAD_OKY1, 12, kOk,
             dgPadDown == DG_PAD_OK ? aHi : a);

  // align=1 时 x 是"文字中心"，不是左起点 —— 直接给块中心：
  // 左块 108..176 中心 142，右块 184..252 中心 218；块高 16..46，字顶 y=23 正居中
  drawText(142, 23, "暂停", D_WHITE, 16, 1, 1);
  drawText(218, 23, "退出", D_WHITE, 16, 1, 1);
  // 箭头按新键面重新居中：左键 16..46 中心 31，三角形 24..40 中心 32
  const uint16_t kArrow = COL(236, 242, 255);
  fillTri(40, 169, 40, 191, 24, 180, kArrow);
  fillTri(320, 169, 320, 191, 336, 180, kArrow);
  drawText(180, 322, "确定", D_WHITE, 16, 1, 1);   // 底键 314..346，字顶 322 正居中
}

// 方框两侧的机身框线（画在按键之后，压住键的内边缘，层次才分明）
static void dgTvBezel() {
  line(180, 56, 180, 16, COL(86, 92, 108), 2);      // 天线走两键之间那条缝
  fillCircle(180, 14, 5, COL(146, 152, 168));
  rect(58, 58, 244, 244, COL(42, 48, 62), 2);        // 内层：把键和画面隔开
  rect(56, 56, 248, 248, COL(26, 30, 40), 1);        // 外层：融进机身
}

// 按键 + 边框一起压到 FB 上。凡是在 present 之后直接 render() 的地方都要先走这里，
// 否则推屏的是"上游刚画完、还没叠按键"的那一帧。
static void dgPaintChrome() {
  dgTvPad();
  if (dgBoxMode) dgTvBezel();
}

// 命中：两套布局各按各的分区。落在键面之外一律 -1（交给"点画面 = 确认"）。
//
// v3.9：**键面不动，命中区放大**（用户："扩大触摸识别区域，可以适当超出按键范围，
// 界面不变"）。做法不是"把矩形往外推"，而是把整圈边角料**按方位整片分给五颗键**：
//   上带 = 暂停 / 退出（以 x=180 分左右）      下带 = 确定
//   左带 = 左键                                右带 = 右键
// 这样圆环里没有"既不按键面、也不属任何键"的死角 —— 以前点四角那片空白会被当成
// 画面内的 A（确认），手感上就是"按偏了反而多按了一下"。
//
// 每条带都只从画面里多借 6~12px（画面本身仍有 264/240 见方），
// 换来的是侧键从 30x148 变成 ~60x246、底键从 124x32 变成整条下弧。
static int dgTvPadHit(int x, int y) {
  int dx = x - 180, dy = y - 180;
  if (dx * dx + dy * dy > 179 * 179) return -1;      // 圆玻璃之外本来就摸不到
  if (dgBoxMode) {
    // 方框：画面 60..300，四周整片是键；四边各往画面里借 4~8px
    if (y <= 60)                 return (x < 180) ? DG_PAD_START : DG_PAD_QUIT;
    if (y >= 296)                return DG_PAD_OK;
    if (x <= 62)                 return DG_PAD_LEFT;
    if (x >= 360 - 62)           return DG_PAD_RIGHT;
    return -1;
  }
  // 全屏主页：画布 48..312，键面全在画布外；上/下带各借 6~10px，左右各借 14px
  if (y <= 54)                   return (x < 180) ? DG_PAD_START : DG_PAD_QUIT;
  if (y >= 302)                  return DG_PAD_OK;
  if (x <= 60)                   return DG_PAD_LEFT;
  if (x >= 360 - 60)             return DG_PAD_RIGHT;
  return -1;
}

// ------------------------------------------------------------ 触摸 -> 上游按键
static void dgPadKey(int pad, bool longPress) {
  int key = DG_KEY_A, src = DG_SRC_OK;
  switch (pad) {
    case DG_PAD_START: key = DG_KEY_START; src = DG_SRC_GPIO; break;
    case DG_PAD_QUIT:  key = DG_KEY_B;     src = DG_SRC_GPIO; break;
    case DG_PAD_LEFT:  key = DG_KEY_LEFT;  src = DG_SRC_GPIO; break;
    case DG_PAD_RIGHT: key = DG_KEY_RIGHT; src = DG_SRC_GPIO; break;
    default:           key = DG_KEY_A;     src = DG_SRC_OK;   break;
  }
  dgUpstreamEvent(key, longPress ? DG_EV_LONG : DG_EV_PRESS, src,
                  longPress ? 700u : 0u);
  // 命中区已经比键面大，按在空白边角上也会生效 —— 给 140ms 的高亮回执，
  // 让人一眼看出"这一下算在哪个键上"，否则会以为屏幕乱跳。
  dgPadDown  = (int8_t)pad;
  dgPadFlash = millis() + 140;
  Serial.printf("[PAD] %d %s\n", pad, longPress ? "long" : "tap");
  dgInputPulse((int)key, 180);        // 走位/拨板类游戏读的是"按住"
  dgPaintChrome();                    // 事件内部已经重画过整屏，按键要补回来
}

// 触摸点（360 坐标）：先看是不是按在边圈上，否则交给上游当 A
static void dgUiTap(int x, int y) {
  int pad = dgTvPadHit(x, y);
  if (pad >= 0) {
    dgPadKey(pad, false);
    render();
    return;
  }
  // 画面内点一下 = 确认。上游没有触摸概念，这是唯一不改变功能语义的映射。
  dgUpstreamEvent(DG_KEY_A, DG_EV_PRESS, DG_SRC_OK, 0);
  dgPadFlash = millis() + 250;
  dgPaintChrome();
  render();
}

// 长按（≥700ms 且几乎没位移）：上游 compact 三键方案里"长按 OK = 打开菜单/返回"
static void dgUiLong(int x, int y) {
  int pad = dgTvPadHit(x, y);
  if (pad < 0) pad = DG_PAD_OK;        // 按在画面里也算长按确认
  dgPadKey(pad, true);       // 重绘由 pollTouch 负责，别在这里再画一次
}

// 滑动 = 方向键（上游只有左右；上下在 compact 模式下本来就被折叠成左右）
static bool dgGameSwipe(char dir) {
  if (dir == 'L') { dgPadKey(DG_PAD_LEFT, false); return true; }
  if (dir == 'R') { dgPadKey(DG_PAD_RIGHT, false); return true; }
  return false;
}

// 返回一层：还在上游的子页面里就发 B；已经回到主页则交给跨页导航（回应用中心）
static bool dgBack() {
  if (dgUpstreamScreen() == 0) return false;      // 0 = APP_SCREEN_HOME
  dgPadKey(DG_PAD_QUIT, false);
  return true;
}
