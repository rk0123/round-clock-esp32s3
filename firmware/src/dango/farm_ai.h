#pragma once

#include "farm.h"
#include "food.h"
#include "player_activity.h"

farm_crop_t farm_ai_recommend_crop(const farm_state_t *farm,
                                   const pet_food_state_t *food,
                                   pet_stage_t stage, uint16_t coins,
                                   uint8_t favorite_food,
                                   const player_activity_state_t *activity);
