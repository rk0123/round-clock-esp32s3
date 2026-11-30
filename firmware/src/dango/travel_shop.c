#include "travel_shop.h"

static uint8_t item_bit(travel_shop_item_t item)
{
    if (item == TRAVEL_SHOP_BERRY || item == TRAVEL_SHOP_MOON_CRYSTAL) {
        return 0;
    }
    /* Bit 4 was unused by repeatable berry purchases; reuse it for calendar. */
    if (item == TRAVEL_SHOP_CALENDAR) {
        return (uint8_t)(1u << 4);
    }
    return item < TRAVEL_SHOP_MOON_CRYSTAL ? (uint8_t)(1u << item) : 0;
}

uint16_t travel_shop_price(travel_shop_item_t item)
{
    static const uint16_t prices[TRAVEL_SHOP_ITEM_COUNT] = {
        8, 16, 28, 35, 4, 18, 32, 20, 12,
    };
    return item < TRAVEL_SHOP_ITEM_COUNT ? prices[item] : 0;
}

travel_shop_currency_t travel_shop_currency(travel_shop_item_t item)
{
    return item <= TRAVEL_SHOP_LENS
               ? TRAVEL_SHOP_CURRENCY_STAMP
               : TRAVEL_SHOP_CURRENCY_BADGE;
}

bool travel_shop_owned(const travel_state_t *travel,
                       travel_shop_item_t item)
{
    if (item == TRAVEL_SHOP_BERRY || item == TRAVEL_SHOP_MOON_CRYSTAL) {
        return false;
    }
    return travel != NULL && item < TRAVEL_SHOP_ITEM_COUNT &&
           (travel->exchange_mask & item_bit(item)) != 0;
}

bool travel_shop_is_frame(travel_shop_item_t item)
{
    return item >= TRAVEL_SHOP_WOOD_FRAME &&
           item <= TRAVEL_SHOP_SAKURA_FRAME;
}

bool travel_shop_is_wall_decor(travel_shop_item_t item)
{
    return item == TRAVEL_SHOP_CLOCK || item == TRAVEL_SHOP_CALENDAR;
}

travel_shop_item_t travel_shop_selected_frame(const travel_state_t *travel)
{
    if (travel == NULL || travel->selected_frame == TRAVEL_FRAME_NONE) {
        return TRAVEL_SHOP_ITEM_COUNT;
    }
    travel_shop_item_t frame =
        (travel_shop_item_t)(travel->selected_frame - 1u);
    return travel_shop_is_frame(frame) &&
                   travel_shop_owned(travel, frame)
               ? frame : TRAVEL_SHOP_ITEM_COUNT;
}

travel_shop_item_t travel_shop_selected_wall_decor(
    const travel_state_t *travel)
{
    if (travel == NULL || travel->selected_wall_decor == 0) {
        return TRAVEL_SHOP_ITEM_COUNT;
    }
    travel_shop_item_t item =
        (travel_shop_item_t)(travel->selected_wall_decor - 1u);
    return travel_shop_is_wall_decor(item) &&
                   travel_shop_owned(travel, item)
               ? item : TRAVEL_SHOP_ITEM_COUNT;
}

travel_shop_result_t travel_shop_buy(travel_state_t *travel, pet_state_t *pet,
                                     travel_shop_item_t item)
{
    if (travel == NULL || pet == NULL || item >= TRAVEL_SHOP_ITEM_COUNT) {
        return TRAVEL_SHOP_NOT_ENOUGH;
    }
    bool repeatable = item == TRAVEL_SHOP_BERRY ||
                      item == TRAVEL_SHOP_MOON_CRYSTAL;
    if (!repeatable && travel_shop_owned(travel, item)) {
        if (travel_shop_is_frame(item)) {
            travel->selected_frame = (uint8_t)(item + 1u);
            return TRAVEL_SHOP_OK;
        }
        if (travel_shop_is_wall_decor(item)) {
            travel->selected_wall_decor = (uint8_t)(item + 1u);
            return TRAVEL_SHOP_OK;
        }
        return TRAVEL_SHOP_OWNED;
    }
    uint16_t price = travel_shop_price(item);
    bool stamps = travel_shop_currency(item) == TRAVEL_SHOP_CURRENCY_STAMP;
    uint16_t *balance = stamps ? &travel->memory_stamps
                               : &travel->travel_badges;
    if (*balance < price) {
        return TRAVEL_SHOP_NOT_ENOUGH;
    }
    *balance = (uint16_t)(*balance - price);
    if (item == TRAVEL_SHOP_BERRY) {
        pet->energy = pet->energy > PET_STAT_MAX - 120u
                          ? PET_STAT_MAX : (uint16_t)(pet->energy + 120u);
    } else if (item == TRAVEL_SHOP_MOON_CRYSTAL) {
        if (pet->rpg.crystals < UINT16_MAX) {
            ++pet->rpg.crystals;
        }
    } else {
        travel->exchange_mask |= item_bit(item);
        if (travel_shop_is_frame(item)) {
            travel->selected_frame = (uint8_t)(item + 1u);
        } else if (travel_shop_is_wall_decor(item)) {
            travel->selected_wall_decor = (uint8_t)(item + 1u);
        }
    }
    return TRAVEL_SHOP_OK;
}
