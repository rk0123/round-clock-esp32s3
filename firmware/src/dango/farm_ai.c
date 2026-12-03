#include "farm_ai.h"

#include <stddef.h>

#include "farm_kitchen.h"

static uint16_t stock_at(const farm_state_t *farm, farm_crop_t crop)
{
    return farm != NULL && crop > FARM_CROP_NONE && crop < FARM_CROP_COUNT
               ? farm->inventory[crop] : 0;
}

static int recipe_value(farm_crop_t crop, pet_food_t favorite)
{
    int value = 0;
    for (uint8_t i = 0; i < FARM_RECIPE_COUNT; ++i) {
        const farm_recipe_t *recipe = farm_recipe_get(i);
        if (recipe == NULL ||
            (recipe->crop_a != crop && recipe->crop_b != crop)) {
            continue;
        }
        value += recipe->food == favorite ? 14 : 4;
    }
    return value;
}

static int duration_fit(uint32_t grow_seconds, uint32_t target_seconds)
{
    if (target_seconds == 0) {
        target_seconds = 30u * 60u;
    }
    uint64_t ratio = (uint64_t)grow_seconds * 100u / target_seconds;
    if (ratio < 25u) {
        return -180;
    }
    if (ratio < 50u) {
        return -120;
    }
    if (ratio < 75u) {
        return -45;
    }
    if (ratio <= 140u) {
        return 120;
    }
    if (ratio <= 225u) {
        return 10;
    }
    if (ratio <= 400u) {
        return -100;
    }
    return -220;
}

farm_crop_t farm_ai_recommend_crop(const farm_state_t *farm,
                                   const pet_food_state_t *food,
                                   pet_stage_t stage, uint16_t coins,
                                   uint8_t favorite_food,
                                   const player_activity_state_t *activity)
{
    (void)food;
    uint32_t target_seconds =
        player_activity_recommended_crop_seconds(activity);
    farm_crop_t best = FARM_CROP_NONE;
    int best_score = -1000000;
    for (uint8_t i = FARM_CROP_CLOVER; i < FARM_CROP_COUNT; ++i) {
        farm_crop_t crop = (farm_crop_t)i;
        const farm_crop_info_t *info = farm_crop_get(crop);
        if (info == NULL || !farm_crop_unlocked(crop, stage) ||
            coins < info->seed_cost) {
            continue;
        }

        uint32_t gross =
            (uint32_t)info->harvest_coins * info->harvest_amount;
        int profit = (int)gross - info->seed_cost;
        uint16_t stock = stock_at(farm, crop);
        int profit_score = profit * 2;
        if (profit_score > 160) {
            profit_score = 160 + (profit_score - 160) / 4;
        }
        int score = profit_score;
        score += info->harvest_amount * 7;
        score += recipe_value(crop, (pet_food_t)favorite_food);
        score -= stock > 12u ? 60 : stock * 4;
        score += (int)((uint32_t)info->harvest_coins * 100u /
                       (info->grow_seconds + 60u));
        score += duration_fit(info->grow_seconds, target_seconds);
        if (score > best_score) {
            best_score = score;
            best = crop;
        }
    }
    return best;
}
