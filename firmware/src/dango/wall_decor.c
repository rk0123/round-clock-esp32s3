#include "wall_decor.h"

#include <stddef.h>

static const uint16_t s_wall_decor_price[PET_WALL_DECOR_COUNT] = {
    [PET_WALL_DECOR_MINT] = 0,
    [PET_WALL_DECOR_SAKURA] = 80,
    [PET_WALL_DECOR_OCEAN] = 140,
    [PET_WALL_DECOR_FOREST] = 200,
    [PET_WALL_DECOR_GALAXY] = 320,
    [PET_WALL_DECOR_CLOUD] = 180,
    [PET_WALL_DECOR_PEACH_STRIPE] = 240,
    [PET_WALL_DECOR_LATTE_BRICK] = 380,
};

static uint16_t wall_decor_bit(pet_wall_decor_t item)
{
    return item < PET_WALL_DECOR_COUNT ? (uint16_t)(1u << item) : 0;
}

void pet_wall_decor_default(pet_wall_decor_state_t *wall_decor)
{
    if (wall_decor == NULL) {
        return;
    }
    *wall_decor = (pet_wall_decor_state_t){
        .owned_mask = wall_decor_bit(PET_WALL_DECOR_MINT),
        .active = PET_WALL_DECOR_MINT,
    };
}

void pet_wall_decor_roster_default(pet_wall_decor_roster_t *roster)
{
    if (roster == NULL) {
        return;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        pet_wall_decor_default(&roster->pets[i]);
    }
}

bool pet_wall_decor_valid(const pet_wall_decor_state_t *wall_decor)
{
    uint16_t valid_mask =
        (uint16_t)((1u << PET_WALL_DECOR_COUNT) - 1u);
    return wall_decor != NULL &&
           (wall_decor->owned_mask & (uint16_t)~valid_mask) == 0 &&
           wall_decor->active < PET_WALL_DECOR_COUNT &&
           (wall_decor->owned_mask &
            wall_decor_bit((pet_wall_decor_t)wall_decor->active)) != 0;
}

bool pet_wall_decor_owned(const pet_wall_decor_state_t *wall_decor,
                          pet_wall_decor_t item)
{
    return wall_decor != NULL && item < PET_WALL_DECOR_COUNT &&
           (wall_decor->owned_mask & wall_decor_bit(item)) != 0;
}

bool pet_wall_decor_select(pet_wall_decor_state_t *wall_decor,
                           pet_wall_decor_t item)
{
    if (!pet_wall_decor_owned(wall_decor, item)) {
        return false;
    }
    wall_decor->active = (uint8_t)item;
    return true;
}

uint16_t pet_wall_decor_price(pet_wall_decor_t item)
{
    return item < PET_WALL_DECOR_COUNT ? s_wall_decor_price[item] : 0;
}

bool pet_wall_decor_from_shop_item(pet_shop_item_t shop_item,
                                   pet_wall_decor_t *wall_decor)
{
    if (wall_decor == NULL) {
        return false;
    }
    switch (shop_item) {
    case PET_SHOP_WALL_MINT:
        *wall_decor = PET_WALL_DECOR_MINT;
        break;
    case PET_SHOP_WALL_SAKURA:
        *wall_decor = PET_WALL_DECOR_SAKURA;
        break;
    case PET_SHOP_WALL_OCEAN:
        *wall_decor = PET_WALL_DECOR_OCEAN;
        break;
    case PET_SHOP_WALL_FOREST:
        *wall_decor = PET_WALL_DECOR_FOREST;
        break;
    case PET_SHOP_WALL_GALAXY:
        *wall_decor = PET_WALL_DECOR_GALAXY;
        break;
    case PET_SHOP_WALL_CLOUD:
        *wall_decor = PET_WALL_DECOR_CLOUD;
        break;
    case PET_SHOP_WALL_PEACH_STRIPE:
        *wall_decor = PET_WALL_DECOR_PEACH_STRIPE;
        break;
    case PET_SHOP_WALL_LATTE_BRICK:
        *wall_decor = PET_WALL_DECOR_LATTE_BRICK;
        break;
    default:
        return false;
    }
    return true;
}

pet_shop_result_t pet_wall_decor_buy(
    pet_state_t *pet, pet_wall_decor_state_t *wall_decor,
    pet_wall_decor_t item)
{
    if (pet == NULL || wall_decor == NULL ||
        item >= PET_WALL_DECOR_COUNT) {
        return PET_SHOP_OWNED;
    }
    if (pet_wall_decor_owned(wall_decor, item)) {
        pet_wall_decor_select(wall_decor, item);
        return PET_SHOP_OK;
    }
    uint16_t price = pet_wall_decor_price(item);
    if (pet->coins < price) {
        return PET_SHOP_NOT_ENOUGH;
    }
    pet->coins -= price;
    wall_decor->owned_mask |= wall_decor_bit(item);
    wall_decor->active = (uint8_t)item;
    pet->happiness =
        pet->happiness > PET_STAT_MAX - 25u
            ? PET_STAT_MAX : (uint16_t)(pet->happiness + 25u);
    return PET_SHOP_OK;
}
