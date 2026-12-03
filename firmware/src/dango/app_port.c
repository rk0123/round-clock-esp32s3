/**
 * 上游宠物应用的接线层（v3.8：宠物页整体交给上游）。
 *
 * 目的：让 upstream 的 app_controller / ui 系列真正被引用（否则 --gc-sections
 * 会把它们整片丢掉），并按上游 app_main 的顺序初始化：加载存档 → 初始化运行时
 * → 首帧。之后主循环每帧喂 app_update_game_state()，每秒喂 app_advance_seconds()，
 * 按键喂 app_handle_event()。
 *
 * 这里刻意只用 int 传参：main.cpp / pet_ui.h 一旦 include 上游头，
 * 会把整条 ui.h -> sprites.h -> ... 头链拖进来，arduino-cli 的库检测
 * 会为此多花十几分钟。
 */
#include "app_port.h"

#include "app_internal.h"
#include "sprites.h"

void dgUpstreamBoot(void)
{
    sprites_init();          /* 95 张精灵 RLE -> PSRAM（失败则界面无图，不崩） */
    app_load_state(0);
    app_init_runtime();
    /* 不在这里 app_render()：调用方（pet_ui.h 的 dgUiRender）紧接着就会推一帧，
     * 这里再画一次只会让首帧闪一下。 */
}

void dgUpstreamFrame(uint32_t dt_ms)
{
    if (dt_ms > 200u) dt_ms = 200u;          // 卡过就别一次性补太多步
    app_update_game_state(dt_ms);
    app_render();
}

void dgUpstreamSecond(uint32_t seconds)
{
    app_advance_seconds(seconds);
}

void dgUpstreamEvent(int key, int type, int source, uint32_t held_ms)
{
    input_event_t ev;
    ev.key = (input_key_t)key;
    ev.type = (input_event_type_t)type;
    ev.held_ms = held_ms;
    ev.source = (input_event_source_t)source;
    app_handle_event(&ev);
    app_render();
}

void dgUpstreamSetScreen(int screen)
{
    g_app.screen = (app_screen_t)screen;
    app_render();
}

int dgUpstreamScreen(void)
{
    return (int)g_app.screen;          /* app_internal.h: #define s_screen (g_app.screen) */
}
