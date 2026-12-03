#include "farm_kitchen.h"

#include <stddef.h>

static const farm_recipe_t s_recipes[FARM_RECIPE_COUNT] = {
    {FARM_CROP_PADDY_RICE, FARM_CROP_BUTTON_MUSHROOM, 2, 1,
     PET_FOOD_RICE_BALL, 1},
    {FARM_CROP_CLOUD_BERRY, FARM_CROP_BERRY_COTTON, 2, 1,
     PET_FOOD_BERRY_TART, 1},
    {FARM_CROP_GOLDEN_RICE, FARM_CROP_CLOUD_BEAN, 2, 1,
     PET_FOOD_FISH_BUN, 1},
    {FARM_CROP_FLUFF_PUMPKIN, FARM_CROP_METEOR_POTATO, 2, 1,
     PET_FOOD_PUMPKIN_SOUP, 1},
    {FARM_CROP_HONEY_PEA, FARM_CROP_MINT_LEAF, 2, 1,
     PET_FOOD_HONEY_MILK, 1},
    {FARM_CROP_MOON_DEW, FARM_CROP_GALAXY_GRAPE, 2, 1,
     PET_FOOD_STAR_FRUIT, 1},
    {FARM_CROP_CLOVER, FARM_CROP_POM_CARROT, 2, 1,
     PET_FOOD_GARDEN_SALAD, 1},
    {FARM_CROP_SUN_TOMATO, FARM_CROP_BUBBLE_LETTUCE, 2, 1,
     PET_FOOD_TOMATO_PASTA, 1},
    {FARM_CROP_STAR_CORN, FARM_CROP_PEACH_CORN, 2, 1,
     PET_FOOD_CORN_SOUP, 1},
    {FARM_CROP_COCOA_BEAN, FARM_CROP_LEMON_SPROUT, 2, 1,
     PET_FOOD_COCOA, 1},
    {FARM_CROP_RAINBOW_CHARD, FARM_CROP_TINY_EGGPLANT, 2, 1,
     PET_FOOD_VEGGIE_RICE, 1},
    {FARM_CROP_MOON_RADISH, FARM_CROP_COMET_WHEAT, 2, 1,
     PET_FOOD_DUMPLING_PLATE, 1},
    {FARM_CROP_NEBULA_CHILI, FARM_CROP_AURORA_CABBAGE, 2, 1,
     PET_FOOD_CURRY_RICE, 1},
    {FARM_CROP_CRYSTAL_CUCUMBER, FARM_CROP_SUNSET_MELON, 2, 1,
     PET_FOOD_FRUIT_JELLY, 1},
    {FARM_CROP_STARLIGHT_ONION, FARM_CROP_DRAGON_GRASS, 2, 1,
     PET_FOOD_POTATO_STEW, 1},
    {FARM_CROP_STARRY_LOTUS, FARM_CROP_NIGHT_JASMINE, 2, 1,
     PET_FOOD_MOON_COOKIE, 1},
    {FARM_CROP_AMBER_PEAR, FARM_CROP_AURORA_ROSE, 2, 1,
     PET_FOOD_PEACH_NECTAR, 1},
    {FARM_CROP_DREAM_MELON, FARM_CROP_SKY_GOURD, 2, 1,
     PET_FOOD_RAINBOW_FLOAT, 1},
};

const farm_recipe_t *farm_recipe_get(uint8_t index)
{
    return index < FARM_RECIPE_COUNT ? &s_recipes[index] : NULL;
}

bool farm_recipe_available(const farm_state_t *farm, uint8_t index)
{
    const farm_recipe_t *recipe = farm_recipe_get(index);
    return farm != NULL && recipe != NULL &&
           farm->inventory[recipe->crop_a] >= recipe->amount_a &&
           (recipe->crop_b == FARM_CROP_NONE ||
             farm->inventory[recipe->crop_b] >= recipe->amount_b);
}

uint8_t farm_recipe_max_crafts(const farm_state_t *farm,
                               const pet_food_state_t *food,
                               uint8_t index)
{
    const farm_recipe_t *recipe = farm_recipe_get(index);
    if (farm == NULL || food == NULL || recipe == NULL ||
        recipe->amount_a == 0 || recipe->food_amount == 0) {
        return 0;
    }
    uint16_t maximum = farm->inventory[recipe->crop_a] / recipe->amount_a;
    if (recipe->crop_b != FARM_CROP_NONE && recipe->amount_b > 0) {
        uint16_t by_b =
            farm->inventory[recipe->crop_b] / recipe->amount_b;
        if (by_b < maximum) {
            maximum = by_b;
        }
    }
    uint8_t available_stock =
        food->stock[recipe->food] < PET_FOOD_STOCK_MAX
            ? (uint8_t)(PET_FOOD_STOCK_MAX - food->stock[recipe->food])
            : 0;
    uint16_t by_stock = available_stock / recipe->food_amount;
    if (by_stock < maximum) {
        maximum = by_stock;
    }
    return maximum > UINT8_MAX ? UINT8_MAX : (uint8_t)maximum;
}

farm_cook_result_t farm_recipe_cook(farm_state_t *farm,
                                    pet_food_state_t *food,
                                    uint8_t index, uint8_t quantity)
{
    const farm_recipe_t *recipe = farm_recipe_get(index);
    if (farm == NULL || food == NULL || recipe == NULL || quantity == 0) {
        return FARM_COOK_INVALID;
    }
    uint32_t amount_a = (uint32_t)recipe->amount_a * quantity;
    uint32_t amount_b = (uint32_t)recipe->amount_b * quantity;
    if (farm->inventory[recipe->crop_a] < amount_a ||
        (recipe->crop_b != FARM_CROP_NONE &&
         farm->inventory[recipe->crop_b] < amount_b)) {
        return FARM_COOK_NO_INGREDIENTS;
    }
    uint32_t output_amount = (uint32_t)recipe->food_amount * quantity;
    uint32_t stock_room =
        (uint32_t)PET_FOOD_STOCK_MAX - food->stock[recipe->food];
    if (output_amount > stock_room) {
        return FARM_COOK_FOOD_FULL;
    }
    farm->inventory[recipe->crop_a] -= (uint16_t)amount_a;
    if (recipe->crop_b != FARM_CROP_NONE) {
        farm->inventory[recipe->crop_b] -= (uint16_t)amount_b;
    }
    food->stock[recipe->food] += (uint8_t)output_amount;
    return FARM_COOK_OK;
}
