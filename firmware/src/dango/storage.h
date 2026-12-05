#pragma once

#include <stdbool.h>

#include "app_config.h"
#include "bedding.h"
#include "divination.h"
#include "esp_err.h"
#include "farm.h"
#include "floor_decor.h"
#include "food.h"
#include "dango_pet.h"
#include "player_activity.h"
#include "social.h"
#include "travel.h"
#include "wall_decor.h"
#include "weapon.h"
#include "work.h"

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t language;
    uint8_t sound_enabled;
    uint8_t deep_sleep_mode;
    uint8_t volume_percent;
    uint8_t backlight_percent;
    uint8_t auto_sleep_value;
    uint8_t reserved;
    uint32_t checksum;
} app_settings_t;

typedef struct {
    pet_state_t pets[PET_ROSTER_MAX];
    weapon_state_t weapons[PET_ROSTER_MAX];
    uint8_t count;
    uint8_t active;
} pet_roster_t;

esp_err_t storage_init(void);
bool storage_sd_ready(void);
bool storage_internal_ready(void);
bool storage_ensure_sd(void);

esp_err_t storage_load_pet(pet_state_t *pet);
esp_err_t storage_save_pet(const pet_state_t *pet);
esp_err_t storage_save_pet_backup(const pet_state_t *pet);
esp_err_t storage_delete_pet(void);

esp_err_t storage_load_pet_roster(pet_roster_t *roster);
esp_err_t storage_save_pet_roster(const pet_roster_t *roster);
esp_err_t storage_save_pet_roster_backup(const pet_roster_t *roster);
esp_err_t storage_load_pet_roster_backup(pet_roster_t *roster);
esp_err_t storage_delete_pet_roster(void);

esp_err_t storage_load_travel_roster(travel_roster_t *travels);
esp_err_t storage_save_travel_roster(const travel_roster_t *travels);
esp_err_t storage_delete_travel_roster(void);
esp_err_t storage_load_travel_reports(travel_report_roster_t *reports);
esp_err_t storage_save_travel_reports(const travel_report_roster_t *reports);
esp_err_t storage_delete_travel_reports(void);
esp_err_t storage_load_travel_daily_roster(travel_daily_roster_t *daily);
esp_err_t storage_save_travel_daily_roster(
    const travel_daily_roster_t *daily);
esp_err_t storage_delete_travel_daily_roster(void);

esp_err_t storage_load_food_roster(pet_food_roster_t *foods);
esp_err_t storage_save_food_roster(const pet_food_roster_t *foods);
esp_err_t storage_delete_food_roster(void);

esp_err_t storage_load_bedding_roster(pet_bedding_roster_t *beddings);
esp_err_t storage_save_bedding_roster(const pet_bedding_roster_t *beddings);
esp_err_t storage_delete_bedding_roster(void);
esp_err_t storage_load_floor_decor_roster(
    pet_floor_decor_roster_t *floor_decor);
esp_err_t storage_save_floor_decor_roster(
    const pet_floor_decor_roster_t *floor_decor);
esp_err_t storage_delete_floor_decor_roster(void);
esp_err_t storage_load_wall_decor_roster(
    pet_wall_decor_roster_t *wall_decor);
esp_err_t storage_save_wall_decor_roster(
    const pet_wall_decor_roster_t *wall_decor);
esp_err_t storage_delete_wall_decor_roster(void);

esp_err_t storage_load_work_roster(work_roster_t *works);
esp_err_t storage_save_work_roster(const work_roster_t *works);
esp_err_t storage_delete_work_roster(void);

esp_err_t storage_load_farm(farm_state_t *farm);
esp_err_t storage_save_farm(const farm_state_t *farm);
esp_err_t storage_delete_farm(void);

esp_err_t storage_load_weapon_state(weapon_state_t *state);
esp_err_t storage_save_weapon_state(const weapon_state_t *state);
esp_err_t storage_delete_weapon_state(void);

esp_err_t storage_load_settings(app_settings_t *settings);
esp_err_t storage_save_settings(const app_settings_t *settings);
esp_err_t storage_load_player_activity(player_activity_state_t *activity);
esp_err_t storage_save_player_activity(
    const player_activity_state_t *activity);
esp_err_t storage_delete_player_activity(void);
esp_err_t storage_load_divination(divination_state_t *state);
esp_err_t storage_save_divination(const divination_state_t *state);
esp_err_t storage_delete_divination(void);
esp_err_t storage_load_social(social_state_t *state);
esp_err_t storage_save_social(const social_state_t *state);
esp_err_t storage_delete_social(void);
esp_err_t storage_load_clock_epoch(uint32_t *epoch);
esp_err_t storage_save_clock_epoch(uint32_t epoch);

/* 存盘自检（验收用）：打印 dango 命名空间里每个键的类型/长度，
 * 以及 NVS 分区还剩多少条目。写盘能否成功靠 nvs_get_stats 判断。 */
void storage_nvs_report(void);

void app_settings_defaults(app_settings_t *settings);
uint32_t app_checksum(const void *data, size_t length);
