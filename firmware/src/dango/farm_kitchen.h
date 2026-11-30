#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "farm.h"
#include "food.h"

#define FARM_RECIPE_COUNT 18

typedef enum {
    FARM_COOK_OK = 0,
    FARM_COOK_NO_INGREDIENTS,
    FARM_COOK_FOOD_FULL,
    FARM_COOK_INVALID,
} farm_cook_result_t;

typedef struct {
    farm_crop_t crop_a;
    farm_crop_t crop_b;
    uint8_t amount_a;
    uint8_t amount_b;
    pet_food_t food;
    uint8_t food_amount;
} farm_recipe_t;

const farm_recipe_t *farm_recipe_get(uint8_t index);
bool farm_recipe_available(const farm_state_t *farm, uint8_t index);
uint8_t farm_recipe_max_crafts(const farm_state_t *farm,
                               const pet_food_state_t *food,
                               uint8_t index);
farm_cook_result_t farm_recipe_cook(farm_state_t *farm,
                                    pet_food_state_t *food,
                                    uint8_t index, uint8_t quantity);
