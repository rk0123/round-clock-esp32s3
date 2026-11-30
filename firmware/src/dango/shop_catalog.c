#include "shop_catalog.h"

#include <stddef.h>

#include "food.h"

static const pet_shop_item_t s_care_items[] = {
    PET_SHOP_PROTEIN,
    PET_SHOP_SOAP,
};

/* Decoration items are kept in display order; the food tabs derive order from food.c. */
static const pet_shop_item_t s_decor_items[] = {
    PET_SHOP_FLOOR_WOOD,
    PET_SHOP_FLOOR_SAKURA,
    PET_SHOP_FLOOR_OCEAN_TILE,
    PET_SHOP_FLOOR_MEADOW_TILE,
    PET_SHOP_FLOOR_GALAXY_STONE,
    PET_SHOP_FLOOR_CREAM_CHECKER,
    PET_SHOP_FLOOR_WARM_BRICK,
    PET_SHOP_FLOOR_MOON_MARBLE,
    PET_SHOP_WALL_MINT,
    PET_SHOP_WALL_SAKURA,
    PET_SHOP_WALL_OCEAN,
    PET_SHOP_WALL_FOREST,
    PET_SHOP_WALL_GALAXY,
    PET_SHOP_WALL_CLOUD,
    PET_SHOP_WALL_PEACH_STRIPE,
    PET_SHOP_WALL_LATTE_BRICK,
    PET_SHOP_RIBBON,
    PET_SHOP_CROWN,
    PET_SHOP_BLANKET_CORAL,
    PET_SHOP_BLANKET_MINT,
    PET_SHOP_BLANKET_LAVENDER,
    PET_SHOP_BLANKET_LEMON,
    PET_SHOP_BLANKET_SKY,
    PET_SHOP_BLANKET_CHERRY,
    PET_SHOP_BLANKET_OCEAN,
    PET_SHOP_BLANKET_FOREST,
    PET_SHOP_BLANKET_GALAXY,
    PET_SHOP_BLANKET_RAINBOW,
};

uint8_t shop_tab_item_count(shop_tab_t tab)
{
    if (tab <= SHOP_TAB_DRINK) {
        return pet_food_category_count((pet_food_category_t)tab);
    }
    if (tab == SHOP_TAB_CARE) {
        return sizeof(s_care_items) / sizeof(s_care_items[0]);
    }
    if (tab == SHOP_TAB_DECOR) {
        return sizeof(s_decor_items) / sizeof(s_decor_items[0]);
    }
    return 0;
}

pet_shop_item_t shop_tab_item_at(shop_tab_t tab, uint8_t index)
{
    uint8_t count = shop_tab_item_count(tab);
    if (index >= count) {
        index = 0;
    }
    if (tab <= SHOP_TAB_DRINK) {
        pet_food_t food =
            pet_food_category_item((pet_food_category_t)tab, index);
        return PET_SHOP_RICE_BALL + (pet_shop_item_t)food;
    }
    if (tab == SHOP_TAB_CARE) {
        return s_care_items[index];
    }
    if (tab == SHOP_TAB_DECOR) {
        return s_decor_items[index];
    }
    return PET_SHOP_RICE_BALL;
}
