#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "farm.h"
#include "food.h"

typedef enum {
    FARM_UI_GRID = 0,
    FARM_UI_ACTION_MENU,
    FARM_UI_CROP_SELECT,
    FARM_UI_FERTILIZER,
    FARM_UI_KITCHEN,
    FARM_UI_COOK_QUANTITY,
    FARM_UI_REMOVE_CONFIRM,
} farm_ui_mode_t;

typedef struct {
    const farm_state_t *farm;
    const pet_food_state_t *food;
    pet_stage_t stage;
    uint32_t coins;
    uint32_t now_ms;
    uint32_t loading_elapsed_ms;
    uint32_t loading_duration_ms;
    uint16_t ai_target_minutes;
    uint8_t selected_plot;
    uint8_t selected_crop;
    uint8_t recommended_crop;
    uint8_t selected_fertilizer;
    uint8_t selected_recipe;
    uint8_t cook_quantity;
    uint8_t remove_choice;
    uint8_t selected_action;
    farm_ui_mode_t mode;
} farm_ui_view_t;

void farm_ui_draw(const farm_ui_view_t *view);
const char *farm_ui_crop_name(farm_crop_t crop);
const char *farm_ui_fertilizer_name(farm_fertilizer_t type);
