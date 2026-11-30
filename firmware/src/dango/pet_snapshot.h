#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#include "bedding.h"
#include "farm.h"
#include "floor_decor.h"
#include "food.h"
#include "player_activity.h"
#include "storage.h"
#include "travel.h"
#include "wall_decor.h"
#include "work.h"

#if APP_BOARD_DANGO_BOY
#define PET_SNAPSHOT_PATH "/store/digipet/full_save.sav"
#else
#define PET_SNAPSHOT_PATH "/sdcard/digipet/full_save.sav"
#endif

typedef struct {
    pet_roster_t roster;
    travel_roster_t travels;
    travel_report_roster_t travel_reports;
    work_roster_t works;
    pet_food_roster_t foods;
    pet_bedding_roster_t beddings;
    pet_floor_decor_roster_t floor_decor;
    pet_wall_decor_roster_t wall_decor;
    farm_state_t farm;
    player_activity_state_t activity;
    divination_state_t divination;
    social_state_t social;
    app_settings_t settings;
    uint32_t clock_epoch;
} pet_snapshot_data_t;

esp_err_t pet_snapshot_save_to_sd(const pet_snapshot_data_t *snapshot);
esp_err_t pet_snapshot_load_from_sd(pet_snapshot_data_t *snapshot);
esp_err_t pet_snapshot_apply_to_nvs(const pet_snapshot_data_t *snapshot);
bool pet_snapshot_data_valid(const pet_snapshot_data_t *snapshot);
