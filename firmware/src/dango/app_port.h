#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 上游 input_key_t / 事件类型的镜像 ----
 * 不 include input.h：那个头会把整条上游头链拖进 main.cpp，
 * arduino-cli 的库检测会为此多花十几分钟。数值必须与上游一致。 */
#define DG_KEY_UP      0
#define DG_KEY_DOWN    1
#define DG_KEY_LEFT    2
#define DG_KEY_RIGHT   3
#define DG_KEY_A       4
#define DG_KEY_B       5
#define DG_KEY_SELECT  6
#define DG_KEY_START   7
#define DG_KEY_MENU    8
#define DG_KEY_OPTION  9

#define DG_EV_PRESS       0
#define DG_EV_LONG        1
#define DG_EV_EXT_LONG    2
#define DG_EV_REPEAT      3

#define DG_SRC_GPIO    0
#define DG_SRC_OK      1
#define DG_SRC_CHORD   2

/* 启动上游宠物应用（加载存档 + 初始化运行时 + 首帧） */
void dgUpstreamBoot(void);
/* 推进一帧：dt_ms 毫秒的游戏步进 + 重绘（内部会 display_present） */
void dgUpstreamFrame(uint32_t dt_ms);
/* 推进 N 秒的世界时间（状态衰减、作物、旅行到达…） */
void dgUpstreamSecond(uint32_t seconds);
/* 交一次按键事件给上游 UI，并重绘 */
void dgUpstreamEvent(int key, int type, int source, uint32_t held_ms);
/* 直接跳到一个上游屏幕（验收用，等价于点进那个页面） */
void dgUpstreamSetScreen(int screen);
/* 当前上游屏幕 ID（0 = 主页） */
int  dgUpstreamScreen(void);
/* 存盘自检（验收用）：整套写盘 + 读回比对 + 打印 NVS 余量 */
void dgStorageProbe(void);
/* 强制切语言并落盘（zh=1 中文 / 0 英文） */
void dgUpstreamLanguage(int zh);

#ifdef __cplusplus
}
#endif
