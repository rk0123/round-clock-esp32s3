/**
 * 板级适配层（上游 drivers/board.c 的替代品）
 *
 * 上游 dango_boy 板是 240x240 ST7789 + 三键（左/右/确定）。本机是 360 圆屏，
 * 显示由 gfx_shim.cpp 接管，按键由触摸合成，所以这里只补 UI/APP 层真正会调的
 * 四个函数：电量、电压、充电状态、深睡前准备。
 *
 * 数值由主固件通过 dgBoardSetBattery() 注入（main.cpp 的 batteryPoll 已经有真值），
 * 这样不必把 BQ27220 的读取逻辑搬进来重复一份。
 */
#include "board.h"

#include <stdint.h>

static uint8_t  s_pct = 80;
static uint32_t s_mv  = 3950;
static bool     s_chg = false;

void dgBoardSetBattery(uint8_t pct, uint32_t mv, bool charging)
{
    if (pct > 100) pct = 100;
    s_pct = pct;
    s_mv = mv;
    s_chg = charging;
}

esp_err_t board_read_battery_mv(uint32_t *voltage_mv)
{
    if (voltage_mv == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *voltage_mv = s_mv;
    return ESP_OK;
}

uint8_t board_battery_percent(uint32_t voltage_mv)
{
    (void)voltage_mv;
    return s_pct;
}

bool board_is_charging(void)
{
    return s_chg;
}

/* 真正进深睡由本机 main.cpp 负责（还要处理背光、功放、SD 卸载），这里留空。 */
void board_prepare_deep_sleep(void) {}
void board_prepare_maintenance_sleep(void) {}
