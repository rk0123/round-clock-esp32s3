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
#include "i18n.h"
#include "nvs.h"
#include "sprites.h"

/* ---- 汉化迁移（一次性） ------------------------------------------------
 * 上游 app_settings 结构体零值 = APP_LANGUAGE_EN，而 storage_load_settings()
 * 失败时调用方只打一行日志、不填默认值 —— 全新存档/旧存档都会让整机停在英文。
 * 这里在首次启动时把语言写回中文并存盘；之后用户在设置里切换语言照常生效。
 */
static bool langFixDone(void)
{
    nvs_handle_t handle;
    uint8_t value = 0;
    if (nvs_open_from_partition("nvs_data", "dango", NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    esp_err_t err = nvs_get_u8(handle, "lang_fix", &value);
    nvs_close(handle);
    return err == ESP_OK && value == 1u;
}

static void langFixMark(void)
{
    nvs_handle_t handle;
    if (nvs_open_from_partition("nvs_data", "dango", NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }
    nvs_set_u8(handle, "lang_fix", 1u);
    nvs_commit(handle);
    nvs_close(handle);
}

void dgUpstreamBoot(void)
{
    sprites_init();          /* 95 张精灵 RLE -> PSRAM（失败则界面无图，不崩） */
    app_load_state(0);
    if (!langFixDone()) {
        app_set_language_persist(i18n_default_language());
        langFixMark();
    }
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

/* ---- 掉电保护：周期性落盘 ----------------------------------------------
 * 上游只在一组"操作完成"的时机调 app_save_pet()，主页靠时间自然衰减的那部分
 * 状态（饱食/心情/精力/清洁、作物生长、年龄）一直只活在内存里。直接断电就会
 * 回档到上一次操作，看起来像"存不住"。
 *
 * 这里每 3 分钟补存一次。不选更短是因为 NVS 在 flash 上：一次 app_save_pet()
 * 要写十来个 blob（合计十来 KB），每秒写会几分钟就把一个 NVS 页写满、加速磨损。
 * 3 分钟 = 一天 480 次，对这个分区寿命是可接受的。
 *
 * 游戏页里不存：上游 app_autosave() 在游戏页只挂 pending（怕掉帧），而本机没有
 * 调用 app_update_frame 去消费那个 pending —— 一旦置上就再也不会存。所以这里
 * 直接在非游戏页调用，游戏页让计数器继续累积，退出游戏后立刻补存。 */
#define DG_AUTOSAVE_SECONDS 180u
static uint32_t s_secs_since_save;

void dgUpstreamSecond(uint32_t seconds)
{
    app_advance_seconds(seconds);
    s_secs_since_save += seconds;
    if (s_secs_since_save >= DG_AUTOSAVE_SECONDS && s_screen != APP_SCREEN_GAME) {
        s_secs_since_save = 0;
        app_autosave();
        printf("[DG] periodic autosave (%us)\n", (unsigned)DG_AUTOSAVE_SECONDS);
    }
}

/* 强制切中文并落盘（存档/设置被写坏后语言回落到英文时，用一条命令救回来）。 */
void dgUpstreamLanguage(int zh)
{
    app_set_language_persist(zh ? APP_LANGUAGE_ZH : APP_LANGUAGE_EN);
    app_render();
    printf("[DG] language -> %s\n", zh ? "zh" : "en");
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

/* 验收用：把当前内存状态整套写盘再读回，逐项字节比对。
 * NVS 写满时 save 会返 ESP_ERR_NVS_NOT_ENOUGH_SPACE —— 那正是
 * "断电重启变回蛋"的真因，所以这里把每一项的返回码都打出来。 */
void dgStorageProbe(void)
{
    static pet_roster_t r;
    static travel_roster_t tv;
    static travel_report_roster_t tr;
    static work_roster_t wk;
    static pet_food_roster_t fd;
    static pet_bedding_roster_t bd;
    static pet_floor_decor_roster_t fl;
    static pet_wall_decor_roster_t wl;
    static farm_state_t fm;
    static app_settings_t se;
    static player_activity_state_t ac;
    static divination_state_t dv;
    static social_state_t so;
    int bad = 0;

    printf("[PROBE] sizeof roster=%u pet=%u farm=%u travel=%u report=%u work=%u "
           "food=%u bedding=%u settings=%u\n",
           (unsigned)sizeof(pet_roster_t), (unsigned)sizeof(pet_state_t),
           (unsigned)sizeof(farm_state_t), (unsigned)sizeof(travel_roster_t),
           (unsigned)sizeof(travel_report_roster_t), (unsigned)sizeof(work_roster_t),
           (unsigned)sizeof(pet_food_roster_t), (unsigned)sizeof(pet_bedding_roster_t),
           (unsigned)sizeof(app_settings_t));

#define DG_PROBE(tag, savecall, loadcall, dst, src)                            \
    do {                                                                       \
        esp_err_t _e1 = (savecall);                                            \
        esp_err_t _e2 = (loadcall);                                            \
        bool _ok = (_e1 == ESP_OK && _e2 == ESP_OK &&                          \
                    memcmp(&(dst), &(src), sizeof(dst)) == 0);                 \
        printf("[PROBE] %-9s save=%-24s load=%-24s %s\n", tag,                 \
               esp_err_to_name(_e1), esp_err_to_name(_e2), _ok ? "OK" : "FAIL");\
        if (!_ok) bad++;                                                       \
    } while (0)

    DG_PROBE("roster", storage_save_pet_roster(&g_app.roster),
             storage_load_pet_roster(&r), r, g_app.roster);
    DG_PROBE("travel", storage_save_travel_roster(&g_app.travels),
             storage_load_travel_roster(&tv), tv, g_app.travels);
    DG_PROBE("report", storage_save_travel_reports(&g_app.travel_reports),
             storage_load_travel_reports(&tr), tr, g_app.travel_reports);
    DG_PROBE("work", storage_save_work_roster(&g_app.works),
             storage_load_work_roster(&wk), wk, g_app.works);
    DG_PROBE("food", storage_save_food_roster(&g_app.foods),
             storage_load_food_roster(&fd), fd, g_app.foods);
    DG_PROBE("bedding", storage_save_bedding_roster(&g_app.beddings),
             storage_load_bedding_roster(&bd), bd, g_app.beddings);
    DG_PROBE("floor", storage_save_floor_decor_roster(&g_app.floor_decor),
             storage_load_floor_decor_roster(&fl), fl, g_app.floor_decor);
    DG_PROBE("wall", storage_save_wall_decor_roster(&g_app.wall_decor),
             storage_load_wall_decor_roster(&wl), wl, g_app.wall_decor);
    DG_PROBE("farm", storage_save_farm(&g_app.farm),
             storage_load_farm(&fm), fm, g_app.farm);
#undef DG_PROBE

    /* settings / activity / divination / social 由各自的 save 函数负责，
     * 这里只验证能否写成功（它们带 checksum，读回不逐字节比）。 */
    esp_err_t e;
    e = storage_save_settings(&s_settings);
    printf("[PROBE] settings  save=%-24s\n", esp_err_to_name(e));
    if (e != ESP_OK) bad++;
    e = storage_save_player_activity(&s_activity);
    printf("[PROBE] activity  save=%-24s\n", esp_err_to_name(e));
    if (e != ESP_OK) bad++;
    e = storage_save_divination(&g_app.divination);
    printf("[PROBE] divination save=%-24s\n", esp_err_to_name(e));
    if (e != ESP_OK) bad++;
    e = storage_save_social(&g_app.social);
    printf("[PROBE] social    save=%-24s\n", esp_err_to_name(e));
    if (e != ESP_OK) bad++;

    (void)se; (void)ac; (void)dv; (void)so;
    printf("[PROBE] %d failed\n", bad);
    storage_nvs_report();
}
