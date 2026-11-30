#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "travel.h"

typedef enum {
    TRAVEL_SHOP_WOOD_FRAME = 0,
    TRAVEL_SHOP_CLOUD_FRAME,
    TRAVEL_SHOP_SAKURA_FRAME,
    TRAVEL_SHOP_LENS,
    TRAVEL_SHOP_BERRY,
    TRAVEL_SHOP_CLOCK,
    TRAVEL_SHOP_CABINET,
    TRAVEL_SHOP_MOON_CRYSTAL,
    TRAVEL_SHOP_CALENDAR,
    TRAVEL_SHOP_ITEM_COUNT,
} travel_shop_item_t;

typedef enum {
    TRAVEL_SHOP_CURRENCY_STAMP = 0,
    TRAVEL_SHOP_CURRENCY_BADGE,
} travel_shop_currency_t;

typedef enum {
    TRAVEL_SHOP_OK = 0,
    TRAVEL_SHOP_NOT_ENOUGH,
    TRAVEL_SHOP_OWNED,
} travel_shop_result_t;

uint16_t travel_shop_price(travel_shop_item_t item);
travel_shop_currency_t travel_shop_currency(travel_shop_item_t item);
bool travel_shop_owned(const travel_state_t *travel,
                       travel_shop_item_t item);
bool travel_shop_is_frame(travel_shop_item_t item);
bool travel_shop_is_wall_decor(travel_shop_item_t item);
travel_shop_item_t travel_shop_selected_frame(const travel_state_t *travel);
travel_shop_item_t travel_shop_selected_wall_decor(
    const travel_state_t *travel);
travel_shop_result_t travel_shop_buy(travel_state_t *travel, pet_state_t *pet,
                                     travel_shop_item_t item);
