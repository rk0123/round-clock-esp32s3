#pragma once

#include <stdint.h>

#include "dango_pet.h"

typedef enum {
    SHOP_TAB_MEAL = 0,
    SHOP_TAB_SNACK,
    SHOP_TAB_DRINK,
    SHOP_TAB_CARE,
    SHOP_TAB_DECOR,
    SHOP_TAB_COUNT,
} shop_tab_t;

uint8_t shop_tab_item_count(shop_tab_t tab);
pet_shop_item_t shop_tab_item_at(shop_tab_t tab, uint8_t index);
