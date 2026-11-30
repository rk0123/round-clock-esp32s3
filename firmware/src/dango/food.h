#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

/* 每种食物的库存上限；商店显示和 NVS 校验共用此值。 */
#define PET_FOOD_STOCK_MAX 9

typedef enum {
    PET_FOOD_RICE_BALL = 0,
    PET_FOOD_BERRY_TART,
    PET_FOOD_FISH_BUN,
    PET_FOOD_PUMPKIN_SOUP,
    PET_FOOD_HONEY_MILK,
    PET_FOOD_ENERGY_JELLY,
    PET_FOOD_HEARTY_BENTO,
    PET_FOOD_STAR_FRUIT,
    PET_FOOD_CHICKEN_RICE,
    PET_FOOD_BEEF_RICE,
    PET_FOOD_EGG_RICE,
    PET_FOOD_SALMON_RICE,
    PET_FOOD_SHRIMP_RICE,
    PET_FOOD_VEGGIE_RICE,
    PET_FOOD_CURRY_RICE,
    PET_FOOD_OMELET_RICE,
    PET_FOOD_FRIED_RICE,
    PET_FOOD_DUMPLING_PLATE,
    PET_FOOD_MEAT_BUN,
    PET_FOOD_CHEESE_PASTA,
    PET_FOOD_TOMATO_PASTA,
    PET_FOOD_MUSHROOM_PASTA,
    PET_FOOD_POTATO_STEW,
    PET_FOOD_GARDEN_SALAD,
    PET_FOOD_ADVENTURE_BENTO,
    PET_FOOD_ROYAL_BENTO,
    PET_FOOD_MOUNTAIN_BENTO,
    PET_FOOD_SEAFOOD_BENTO,
    PET_FOOD_RICE_GRATIN,
    PET_FOOD_STRAWBERRY_CAKE,
    PET_FOOD_HONEY_TOAST,
    PET_FOOD_APPLE_PIE,
    PET_FOOD_CREAM_PUFF,
    PET_FOOD_CHOCOLATE_COOKIE,
    PET_FOOD_MOCHI,
    PET_FOOD_PUDDING,
    PET_FOOD_CARAMEL_FLAN,
    PET_FOOD_FRUIT_JELLY,
    PET_FOOD_MELON_BREAD,
    PET_FOOD_CROISSANT,
    PET_FOOD_DONUT,
    PET_FOOD_MACARON,
    PET_FOOD_COTTON_CANDY,
    PET_FOOD_ICE_CREAM,
    PET_FOOD_CHEESECAKE,
    PET_FOOD_MOON_COOKIE,
    PET_FOOD_CORN_SOUP,
    PET_FOOD_TOMATO_SOUP,
    PET_FOOD_MUSHROOM_TEA,
    PET_FOOD_BERRY_JUICE,
    PET_FOOD_APPLE_JUICE,
    PET_FOOD_ORANGE_JUICE,
    PET_FOOD_GRAPE_SODA,
    PET_FOOD_CREAM_SODA,
    PET_FOOD_LEMON_TEA,
    PET_FOOD_MILK_TEA,
    PET_FOOD_COCOA,
    PET_FOOD_CAFE_LATTE,
    PET_FOOD_YOGURT_DRINK,
    PET_FOOD_COCONUT_WATER,
    PET_FOOD_PEACH_NECTAR,
    PET_FOOD_MELON_SODA,
    PET_FOOD_RAINBOW_FLOAT,
    PET_FOOD_MOONLIGHT_TEA,
    PET_FOOD_COUNT,
} pet_food_t;

typedef enum {
    PET_FOOD_CATEGORY_MEAL = 0,
    PET_FOOD_CATEGORY_SNACK,
    PET_FOOD_CATEGORY_DRINK,
    PET_FOOD_CATEGORY_COUNT,
} pet_food_category_t;

typedef enum {
    PET_FOOD_RESULT_OK = 0,
    PET_FOOD_RESULT_NO_STOCK,
    PET_FOOD_RESULT_FULL,
    PET_FOOD_RESULT_ASLEEP,
    PET_FOOD_RESULT_HOSPITALIZED,
    PET_FOOD_RESULT_REFUSED,
    PET_FOOD_RESULT_STOCK_FULL,
    PET_FOOD_RESULT_NOT_ENOUGH,
} pet_food_result_t;

typedef struct {
    uint16_t price;
    uint16_t hunger;
    uint16_t happiness;
    uint16_t energy;
    uint16_t health;
    uint16_t strength;
    uint8_t weight;
    uint8_t icon_family;
    uint8_t icon_palette;
    uint8_t category;
} pet_food_info_t;

typedef struct {
    uint8_t stock[PET_FOOD_COUNT];
} pet_food_state_t;

typedef struct {
    pet_food_state_t pets[PET_ROSTER_MAX];
} pet_food_roster_t;

void pet_food_state_default(pet_food_state_t *food);
void pet_food_roster_default(pet_food_roster_t *roster);
bool pet_food_state_valid(const pet_food_state_t *food);
const pet_food_info_t *pet_food_info(pet_food_t food);
pet_food_t pet_food_desired(const pet_state_t *pet);
pet_food_category_t pet_food_category(pet_food_t food);
uint8_t pet_food_category_count(pet_food_category_t category);
pet_food_t pet_food_category_item(pet_food_category_t category,
                                  uint8_t index);
/* Return a category entry ordered by stock, then by the current craving. */
pet_food_t pet_food_category_item_sorted(const pet_food_state_t *food,
                                         pet_food_category_t category,
                                         uint8_t index,
                                         pet_food_t preferred);
uint8_t pet_food_stock(const pet_food_state_t *food, pet_food_t item);
bool pet_food_from_shop_item(pet_shop_item_t shop_item, pet_food_t *food);
pet_food_result_t pet_food_buy(pet_state_t *pet, pet_food_state_t *food,
                               pet_food_t item);
pet_food_result_t pet_food_feed(pet_state_t *pet, pet_food_state_t *food,
                                pet_food_t item, bool *preferred);
