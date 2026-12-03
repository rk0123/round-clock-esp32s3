#include "floor_decor.h"

#include <stddef.h>

static const uint16_t s_floor_decor_price[PET_FLOOR_DECOR_COUNT] = {
    [PET_FLOOR_DECOR_WOOD] = 0,
    [PET_FLOOR_DECOR_SAKURA] = 90,
    [PET_FLOOR_DECOR_OCEAN_TILE] = 150,
    [PET_FLOOR_DECOR_MEADOW_TILE] = 220,
    [PET_FLOOR_DECOR_GALAXY_STONE] = 360,
    [PET_FLOOR_DECOR_CREAM_CHECKER] = 180,
    [PET_FLOOR_DECOR_WARM_BRICK] = 280,
    [PET_FLOOR_DECOR_MOON_MARBLE] = 420,
};

static uint16_t floor_decor_bit(pet_floor_decor_t item)
{
    return item < PET_FLOOR_DECOR_COUNT ? (uint16_t)(1u << item) : 0;
}

void pet_floor_decor_default(pet_floor_decor_state_t *floor_decor)
{
    if (floor_decor == NULL) {
        return;
    }
    *floor_decor = (pet_floor_decor_state_t){
        .owned_mask = floor_decor_bit(PET_FLOOR_DECOR_WOOD),
        .active = PET_FLOOR_DECOR_WOOD,
    };
}

void pet_floor_decor_roster_default(pet_floor_decor_roster_t *roster)
{
    if (roster == NULL) {
        return;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        pet_floor_decor_default(&roster->pets[i]);
    }
}

bool pet_floor_decor_valid(const pet_floor_decor_state_t *floor_decor)
{
    uint16_t valid_mask =
        (uint16_t)((1u << PET_FLOOR_DECOR_COUNT) - 1u);
    return floor_decor != NULL &&
           (floor_decor->owned_mask & (uint16_t)~valid_mask) == 0 &&
           floor_decor->active < PET_FLOOR_DECOR_COUNT &&
           (floor_decor->owned_mask & floor_decor_bit(
                (pet_floor_decor_t)floor_decor->active)) != 0;
}

bool pet_floor_decor_owned(const pet_floor_decor_state_t *floor_decor,
                           pet_floor_decor_t item)
{
    return floor_decor != NULL && item < PET_FLOOR_DECOR_COUNT &&
           (floor_decor->owned_mask & floor_decor_bit(item)) != 0;
}

bool pet_floor_decor_select(pet_floor_decor_state_t *floor_decor,
                            pet_floor_decor_t item)
{
    if (!pet_floor_decor_owned(floor_decor, item)) {
        return false;
    }
    floor_decor->active = (uint8_t)item;
    return true;
}

uint16_t pet_floor_decor_price(pet_floor_decor_t item)
{
    return item < PET_FLOOR_DECOR_COUNT ? s_floor_decor_price[item] : 0;
}

bool pet_floor_decor_from_shop_item(pet_shop_item_t shop_item,
                                    pet_floor_decor_t *floor_decor)
{
    if (floor_decor == NULL) {
        return false;
    }
    switch (shop_item) {
    case PET_SHOP_FLOOR_WOOD:
        *floor_decor = PET_FLOOR_DECOR_WOOD;
        break;
    case PET_SHOP_FLOOR_SAKURA:
        *floor_decor = PET_FLOOR_DECOR_SAKURA;
        break;
    case PET_SHOP_FLOOR_OCEAN_TILE:
        *floor_decor = PET_FLOOR_DECOR_OCEAN_TILE;
        break;
    case PET_SHOP_FLOOR_MEADOW_TILE:
        *floor_decor = PET_FLOOR_DECOR_MEADOW_TILE;
        break;
    case PET_SHOP_FLOOR_GALAXY_STONE:
        *floor_decor = PET_FLOOR_DECOR_GALAXY_STONE;
        break;
    case PET_SHOP_FLOOR_CREAM_CHECKER:
        *floor_decor = PET_FLOOR_DECOR_CREAM_CHECKER;
        break;
    case PET_SHOP_FLOOR_WARM_BRICK:
        *floor_decor = PET_FLOOR_DECOR_WARM_BRICK;
        break;
    case PET_SHOP_FLOOR_MOON_MARBLE:
        *floor_decor = PET_FLOOR_DECOR_MOON_MARBLE;
        break;
    default:
        return false;
    }
    return true;
}

pet_shop_result_t pet_floor_decor_buy(
    pet_state_t *pet, pet_floor_decor_state_t *floor_decor,
    pet_floor_decor_t item)
{
    if (pet == NULL || floor_decor == NULL ||
        item >= PET_FLOOR_DECOR_COUNT) {
        return PET_SHOP_OWNED;
    }
    if (pet_floor_decor_owned(floor_decor, item)) {
        pet_floor_decor_select(floor_decor, item);
        return PET_SHOP_OK;
    }
    uint16_t price = pet_floor_decor_price(item);
    if (pet->coins < price) {
        return PET_SHOP_NOT_ENOUGH;
    }
    pet->coins -= price;
    floor_decor->owned_mask |= floor_decor_bit(item);
    floor_decor->active = (uint8_t)item;
    pet->happiness =
        pet->happiness > PET_STAT_MAX - 25u
            ? PET_STAT_MAX : (uint16_t)(pet->happiness + 25u);
    return PET_SHOP_OK;
}
