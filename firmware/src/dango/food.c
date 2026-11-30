#include "food.h"

#include <stddef.h>

#include "career.h"

#define FOOD_ENTRY(price_, hunger_, happy_, energy_, health_, strength_, \
                   weight_, family_, palette_, category_)                 \
    {.price = price_, .hunger = hunger_, .happiness = happy_,             \
     .energy = energy_, .health = health_, .strength = strength_,         \
     .weight = weight_, .icon_family = family_,                           \
     .icon_palette = palette_, .category = category_}

#define FOOD_MEAL  PET_FOOD_CATEGORY_MEAL
#define FOOD_SNACK PET_FOOD_CATEGORY_SNACK
#define FOOD_DRINK PET_FOOD_CATEGORY_DRINK

/* Full pets may still consume a concentrated energy food when energy is low. */
#define PET_FOOD_FULL_HUNGER          950u
#define PET_FOOD_ENERGY_RESCUE_LIMIT  300u
#define PET_FOOD_ENERGY_RESCUE_MIN    120u

/* The first eight indices are stable because they are restored from food-save v1. */
static const pet_food_info_t s_food_info[PET_FOOD_COUNT] = {
    [PET_FOOD_RICE_BALL] = FOOD_ENTRY(12, 260, 20, 20, 8, 2, 1, 0, 0, FOOD_MEAL),
    [PET_FOOD_BERRY_TART] = FOOD_ENTRY(24, 190, 75, 25, 4, 1, 1, 1, 3, FOOD_SNACK),
    [PET_FOOD_FISH_BUN] = FOOD_ENTRY(38, 340, 35, 55, 12, 18, 1, 2, 5, FOOD_MEAL),
    [PET_FOOD_PUMPKIN_SOUP] = FOOD_ENTRY(46, 230, 45, 40, 90, 4, 1, 3, 0, FOOD_DRINK),
    [PET_FOOD_HONEY_MILK] = FOOD_ENTRY(32, 130, 55, 120, 25, 2, 1, 4, 4, FOOD_DRINK),
    [PET_FOOD_ENERGY_JELLY] = FOOD_ENTRY(75, 90, 25, 280, 8, 5, 1, 5, 6, FOOD_SNACK),
    [PET_FOOD_HEARTY_BENTO] = FOOD_ENTRY(140, 470, 70, 230, 55, 24, 2, 6, 0, FOOD_MEAL),
    [PET_FOOD_STAR_FRUIT] = FOOD_ENTRY(88, 170, 125, 75, 120, 12, 0, 7, 4, FOOD_SNACK),
    [PET_FOOD_CHICKEN_RICE] = FOOD_ENTRY(42, 360, 40, 45, 18, 20, 1, 0, 1, FOOD_MEAL),
    [PET_FOOD_BEEF_RICE] = FOOD_ENTRY(52, 400, 45, 55, 22, 28, 1, 1, 7, FOOD_MEAL),
    [PET_FOOD_EGG_RICE] = FOOD_ENTRY(30, 300, 50, 40, 20, 12, 1, 2, 4, FOOD_MEAL),
    [PET_FOOD_SALMON_RICE] = FOOD_ENTRY(65, 390, 70, 75, 45, 24, 1, 3, 0, FOOD_MEAL),
    [PET_FOOD_SHRIMP_RICE] = FOOD_ENTRY(68, 370, 65, 70, 40, 26, 1, 4, 0, FOOD_MEAL),
    [PET_FOOD_VEGGIE_RICE] = FOOD_ENTRY(34, 300, 55, 45, 35, 12, 1, 5, 2, FOOD_MEAL),
    [PET_FOOD_CURRY_RICE] = FOOD_ENTRY(72, 420, 65, 85, 25, 22, 1, 6, 6, FOOD_MEAL),
    [PET_FOOD_OMELET_RICE] = FOOD_ENTRY(48, 350, 90, 50, 25, 16, 1, 7, 4, FOOD_MEAL),
    [PET_FOOD_FRIED_RICE] = FOOD_ENTRY(44, 380, 55, 65, 15, 18, 1, 0, 7, FOOD_MEAL),
    [PET_FOOD_DUMPLING_PLATE] = FOOD_ENTRY(58, 390, 60, 55, 24, 20, 1, 1, 3, FOOD_MEAL),
    [PET_FOOD_MEAT_BUN] = FOOD_ENTRY(36, 320, 50, 45, 16, 18, 1, 2, 5, FOOD_MEAL),
    [PET_FOOD_CHEESE_PASTA] = FOOD_ENTRY(70, 360, 85, 90, 30, 14, 1, 3, 4, FOOD_MEAL),
    [PET_FOOD_TOMATO_PASTA] = FOOD_ENTRY(56, 330, 75, 65, 32, 12, 1, 4, 0, FOOD_MEAL),
    [PET_FOOD_MUSHROOM_PASTA] = FOOD_ENTRY(62, 340, 70, 75, 45, 14, 1, 5, 7, FOOD_MEAL),
    [PET_FOOD_POTATO_STEW] = FOOD_ENTRY(54, 330, 60, 65, 55, 18, 1, 6, 4, FOOD_MEAL),
    [PET_FOOD_GARDEN_SALAD] = FOOD_ENTRY(28, 220, 65, 35, 40, 8, 0, 7, 2, FOOD_MEAL),
    [PET_FOOD_ADVENTURE_BENTO] = FOOD_ENTRY(110, 480, 110, 220, 65, 28, 2, 0, 1, FOOD_MEAL),
    [PET_FOOD_ROYAL_BENTO] = FOOD_ENTRY(180, 520, 150, 260, 90, 35, 2, 1, 6, FOOD_MEAL),
    [PET_FOOD_MOUNTAIN_BENTO] = FOOD_ENTRY(125, 500, 90, 210, 75, 32, 2, 2, 7, FOOD_MEAL),
    [PET_FOOD_SEAFOOD_BENTO] = FOOD_ENTRY(150, 510, 125, 230, 100, 34, 2, 3, 0, FOOD_MEAL),
    [PET_FOOD_RICE_GRATIN] = FOOD_ENTRY(95, 390, 135, 95, 65, 16, 1, 4, 4, FOOD_MEAL),
    [PET_FOOD_STRAWBERRY_CAKE] = FOOD_ENTRY(50, 220, 135, 45, 18, 6, 1, 5, 3, FOOD_SNACK),
    [PET_FOOD_HONEY_TOAST] = FOOD_ENTRY(26, 210, 90, 55, 12, 4, 1, 6, 4, FOOD_SNACK),
    [PET_FOOD_APPLE_PIE] = FOOD_ENTRY(46, 240, 125, 45, 20, 5, 1, 7, 0, FOOD_SNACK),
    [PET_FOOD_CREAM_PUFF] = FOOD_ENTRY(38, 180, 110, 35, 12, 4, 1, 0, 4, FOOD_SNACK),
    [PET_FOOD_CHOCOLATE_COOKIE] = FOOD_ENTRY(34, 160, 115, 30, 8, 3, 1, 1, 7, FOOD_SNACK),
    [PET_FOOD_MOCHI] = FOOD_ENTRY(42, 230, 95, 60, 15, 8, 1, 2, 6, FOOD_SNACK),
    [PET_FOOD_PUDDING] = FOOD_ENTRY(40, 180, 120, 45, 18, 4, 1, 3, 4, FOOD_SNACK),
    [PET_FOOD_CARAMEL_FLAN] = FOOD_ENTRY(48, 190, 130, 50, 20, 5, 1, 4, 7, FOOD_SNACK),
    [PET_FOOD_FRUIT_JELLY] = FOOD_ENTRY(36, 150, 110, 55, 15, 4, 1, 5, 2, FOOD_SNACK),
    [PET_FOOD_MELON_BREAD] = FOOD_ENTRY(44, 250, 90, 55, 18, 4, 1, 6, 2, FOOD_SNACK),
    [PET_FOOD_CROISSANT] = FOOD_ENTRY(40, 220, 85, 50, 14, 4, 1, 7, 7, FOOD_SNACK),
    [PET_FOOD_DONUT] = FOOD_ENTRY(46, 210, 120, 60, 12, 4, 1, 0, 3, FOOD_SNACK),
    [PET_FOOD_MACARON] = FOOD_ENTRY(55, 180, 140, 45, 16, 4, 1, 1, 5, FOOD_SNACK),
    [PET_FOOD_COTTON_CANDY] = FOOD_ENTRY(32, 120, 130, 35, 8, 2, 1, 2, 3, FOOD_SNACK),
    [PET_FOOD_ICE_CREAM] = FOOD_ENTRY(52, 170, 150, 50, 18, 4, 1, 3, 6, FOOD_SNACK),
    [PET_FOOD_CHEESECAKE] = FOOD_ENTRY(68, 230, 145, 65, 30, 6, 1, 4, 4, FOOD_SNACK),
    [PET_FOOD_MOON_COOKIE] = FOOD_ENTRY(60, 210, 155, 55, 25, 5, 1, 5, 4, FOOD_SNACK),
    [PET_FOOD_CORN_SOUP] = FOOD_ENTRY(32, 180, 55, 70, 45, 5, 1, 6, 4, FOOD_DRINK),
    [PET_FOOD_TOMATO_SOUP] = FOOD_ENTRY(36, 170, 60, 65, 55, 5, 1, 7, 0, FOOD_DRINK),
    [PET_FOOD_MUSHROOM_TEA] = FOOD_ENTRY(40, 120, 65, 75, 60, 4, 1, 0, 7, FOOD_DRINK),
    [PET_FOOD_BERRY_JUICE] = FOOD_ENTRY(34, 110, 80, 85, 25, 3, 1, 1, 3, FOOD_DRINK),
    [PET_FOOD_APPLE_JUICE] = FOOD_ENTRY(30, 120, 70, 90, 20, 3, 1, 2, 2, FOOD_DRINK),
    [PET_FOOD_ORANGE_JUICE] = FOOD_ENTRY(32, 120, 75, 95, 25, 3, 1, 3, 0, FOOD_DRINK),
    [PET_FOOD_GRAPE_SODA] = FOOD_ENTRY(42, 100, 90, 110, 15, 2, 1, 4, 5, FOOD_DRINK),
    [PET_FOOD_CREAM_SODA] = FOOD_ENTRY(46, 110, 110, 120, 18, 2, 1, 5, 6, FOOD_DRINK),
    [PET_FOOD_LEMON_TEA] = FOOD_ENTRY(36, 100, 85, 105, 28, 3, 1, 6, 4, FOOD_DRINK),
    [PET_FOOD_MILK_TEA] = FOOD_ENTRY(44, 160, 95, 130, 25, 4, 1, 7, 7, FOOD_DRINK),
    [PET_FOOD_COCOA] = FOOD_ENTRY(40, 150, 100, 115, 35, 4, 1, 0, 7, FOOD_DRINK),
    [PET_FOOD_CAFE_LATTE] = FOOD_ENTRY(52, 130, 105, 150, 30, 4, 1, 1, 7, FOOD_DRINK),
    [PET_FOOD_YOGURT_DRINK] = FOOD_ENTRY(38, 140, 90, 125, 40, 5, 1, 2, 4, FOOD_DRINK),
    [PET_FOOD_COCONUT_WATER] = FOOD_ENTRY(44, 110, 75, 135, 35, 3, 1, 3, 6, FOOD_DRINK),
    [PET_FOOD_PEACH_NECTAR] = FOOD_ENTRY(48, 120, 105, 145, 30, 3, 1, 4, 3, FOOD_DRINK),
    [PET_FOOD_MELON_SODA] = FOOD_ENTRY(42, 100, 120, 130, 20, 2, 1, 5, 2, FOOD_DRINK),
    [PET_FOOD_RAINBOW_FLOAT] = FOOD_ENTRY(72, 140, 170, 160, 30, 5, 1, 6, 5, FOOD_DRINK),
    [PET_FOOD_MOONLIGHT_TEA] = FOOD_ENTRY(90, 130, 190, 180, 70, 8, 1, 7, 4, FOOD_DRINK),
};

static uint16_t add_stat(uint16_t value, uint16_t amount)
{
    return value > PET_STAT_MAX - amount
               ? PET_STAT_MAX : (uint16_t)(value + amount);
}

static uint16_t subtract_stat(uint16_t value, uint16_t amount)
{
    return value > amount ? (uint16_t)(value - amount) : 0;
}

static uint16_t career_boost(uint16_t value, uint8_t bonus_percent)
{
    return (uint16_t)(((uint32_t)value * (100u + bonus_percent) + 50u) /
                      100u);
}

static uint32_t food_random(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value;
}

void pet_food_state_default(pet_food_state_t *food)
{
    if (food == NULL) {
        return;
    }
    *food = (pet_food_state_t){0};
    food->stock[PET_FOOD_RICE_BALL] = 3;
    food->stock[PET_FOOD_BERRY_TART] = 1;
    food->stock[PET_FOOD_FISH_BUN] = 1;
    food->stock[PET_FOOD_PUMPKIN_SOUP] = 1;
    food->stock[PET_FOOD_HONEY_MILK] = 1;
}

void pet_food_roster_default(pet_food_roster_t *roster)
{
    if (roster == NULL) {
        return;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        pet_food_state_default(&roster->pets[i]);
    }
}

bool pet_food_state_valid(const pet_food_state_t *food)
{
    if (food == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < PET_FOOD_COUNT; ++i) {
        if (food->stock[i] > PET_FOOD_STOCK_MAX) {
            return false;
        }
    }
    return true;
}

const pet_food_info_t *pet_food_info(pet_food_t food)
{
    return food >= PET_FOOD_RICE_BALL && food < PET_FOOD_COUNT
               ? &s_food_info[food] : NULL;
}

pet_food_t pet_food_desired(const pet_state_t *pet)
{
    if (pet == NULL) {
        return PET_FOOD_RICE_BALL;
    }

    /*
     * Keep one concrete craving for a full 30-minute bucket. Exact stat values
     * are intentionally excluded from the seed so gradual decay cannot reroll
     * the food every simulation tick.
     */
    uint32_t bucket = pet->age_seconds / PET_FOOD_CRAVING_SECONDS;
    uint32_t seed = food_random(
        pet->profile.seed ^ (bucket * 0x9E3779B9u));
    pet_food_category_t category;
    if (pet->hunger < 380) {
        category = PET_FOOD_CATEGORY_MEAL;
    } else if (pet->happiness < 300) {
        category = PET_FOOD_CATEGORY_SNACK;
    } else if (pet->energy < 300) {
        category = PET_FOOD_CATEGORY_DRINK;
    } else {
        uint32_t roll = food_random(seed) % 10u;
        category = roll < 5u
                       ? PET_FOOD_CATEGORY_MEAL
                       : roll < 8u
                             ? PET_FOOD_CATEGORY_SNACK
                             : PET_FOOD_CATEGORY_DRINK;
    }
    uint8_t count = pet_food_category_count(category);
    return count == 0
               ? PET_FOOD_RICE_BALL
               : pet_food_category_item(
                     category,
                     (uint8_t)(food_random(seed) % count));
}

pet_food_category_t pet_food_category(pet_food_t food)
{
    const pet_food_info_t *info = pet_food_info(food);
    return info != NULL && info->category < PET_FOOD_CATEGORY_COUNT
               ? (pet_food_category_t)info->category
               : PET_FOOD_CATEGORY_MEAL;
}

uint8_t pet_food_category_count(pet_food_category_t category)
{
    uint8_t count = 0;
    for (uint8_t food = 0; food < PET_FOOD_COUNT; ++food) {
        if (s_food_info[food].category == category) {
            ++count;
        }
    }
    return count;
}

pet_food_t pet_food_category_item(pet_food_category_t category,
                                  uint8_t index)
{
    for (uint8_t food = 0; food < PET_FOOD_COUNT; ++food) {
        if (s_food_info[food].category != category) {
            continue;
        }
        if (index == 0) {
            return (pet_food_t)food;
        }
        --index;
    }
    return PET_FOOD_RICE_BALL;
}

static bool food_stock_precedes(const pet_food_state_t *food,
                                pet_food_t candidate, pet_food_t existing,
                                pet_food_t preferred)
{
    uint8_t candidate_stock = pet_food_stock(food, candidate);
    uint8_t existing_stock = pet_food_stock(food, existing);
    if (candidate_stock != existing_stock) {
        return candidate_stock > existing_stock;
    }
    return candidate == preferred && existing != preferred;
}

pet_food_t pet_food_category_item_sorted(const pet_food_state_t *food,
                                         pet_food_category_t category,
                                         uint8_t index,
                                         pet_food_t preferred)
{
    pet_food_t items[PET_FOOD_COUNT] = {0};
    uint8_t count = pet_food_category_count(category);
    for (uint8_t i = 0; i < count; ++i) {
        items[i] = pet_food_category_item(category, i);
    }

    /*
     * Keep the catalogue order when stock is equal. The second insertion-sort
     * condition only promotes the current craving among otherwise tied items.
     */
    for (uint8_t i = 1; i < count; ++i) {
        pet_food_t current = items[i];
        uint8_t position = i;
        while (position > 0 &&
               food_stock_precedes(food, current, items[position - 1u],
                                   preferred)) {
            items[position] = items[position - 1u];
            --position;
        }
        items[position] = current;
    }

    return index < count ? items[index]
                         : pet_food_category_item(category, 0);
}

uint8_t pet_food_stock(const pet_food_state_t *food, pet_food_t item)
{
    return food != NULL && item >= PET_FOOD_RICE_BALL &&
                   item < PET_FOOD_COUNT
               ? food->stock[item] : 0;
}

bool pet_food_from_shop_item(pet_shop_item_t shop_item, pet_food_t *food)
{
    if (shop_item < PET_SHOP_RICE_BALL ||
        shop_item >= PET_SHOP_PROTEIN || food == NULL) {
        return false;
    }
    *food = (pet_food_t)(shop_item - PET_SHOP_RICE_BALL);
    return true;
}

pet_food_result_t pet_food_buy(pet_state_t *pet, pet_food_state_t *food,
                               pet_food_t item)
{
    const pet_food_info_t *info = pet_food_info(item);
    if (pet == NULL || food == NULL || info == NULL) {
        return PET_FOOD_RESULT_REFUSED;
    }
    if (food->stock[item] >= PET_FOOD_STOCK_MAX) {
        return PET_FOOD_RESULT_STOCK_FULL;
    }
    if (pet->coins < info->price) {
        return PET_FOOD_RESULT_NOT_ENOUGH;
    }
    pet->coins -= info->price;
    ++food->stock[item];
    return PET_FOOD_RESULT_OK;
}

pet_food_result_t pet_food_feed(pet_state_t *pet, pet_food_state_t *food,
                                pet_food_t item, bool *preferred)
{
    const pet_food_info_t *info = pet_food_info(item);
    if (pet == NULL || food == NULL || info == NULL) {
        return PET_FOOD_RESULT_REFUSED;
    }
    if (preferred != NULL) {
        *preferred = false;
    }
    if (pet_is_hospitalized(pet)) {
        return PET_FOOD_RESULT_HOSPITALIZED;
    }
    if (pet->asleep || pet->stage == PET_STAGE_EGG) {
        return pet->asleep ? PET_FOOD_RESULT_ASLEEP
                           : PET_FOOD_RESULT_REFUSED;
    }
    if (food->stock[item] == 0) {
        return PET_FOOD_RESULT_NO_STOCK;
    }
    bool energy_rescue =
        pet->energy < PET_FOOD_ENERGY_RESCUE_LIMIT &&
        info->energy >= PET_FOOD_ENERGY_RESCUE_MIN;
    if (pet->hunger >= PET_FOOD_FULL_HUNGER && !energy_rescue) {
        return PET_FOOD_RESULT_FULL;
    }

    uint8_t chef_bonus = pet_career_get(pet) == PET_CAREER_CHEF
                             ? pet_career_bonus_percent(pet) : 0;
    bool favorite = pet_food_desired(pet) == item;
    --food->stock[item];
    uint16_t hunger_before = pet->hunger;
    pet->hunger = add_stat(
        pet->hunger, career_boost(info->hunger, chef_bonus));
    pet->happiness = add_stat(
        pet->happiness, career_boost(info->happiness, chef_bonus));
    pet->energy = add_stat(
        pet->energy, career_boost(info->energy, chef_bonus));
    pet->health = add_stat(
        pet->health, career_boost(info->health, chef_bonus));
    pet->strength = add_stat(
        pet->strength, career_boost(info->strength, chef_bonus));
    pet->weight =
        pet->weight > 999u - info->weight
            ? 999 : (uint16_t)(pet->weight + info->weight);
    pet_note_food_consumed(
        pet, pet->hunger > hunger_before
                 ? (uint16_t)(pet->hunger - hunger_before) : 0);
    if (favorite) {
        pet->care_score = add_stat(pet->care_score, 8);
    } else {
        pet->happiness = subtract_stat(pet->happiness, 30);
        pet->care_score = add_stat(pet->care_score, 3);
    }
    if (preferred != NULL) {
        *preferred = favorite;
    }
    return PET_FOOD_RESULT_OK;
}
