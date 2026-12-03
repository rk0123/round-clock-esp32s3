#include "bedding.h"

#include <stddef.h>

static const uint16_t s_bedding_price[PET_BEDDING_COUNT] = {
    0, 80, 110, 140, 160, 190, 230, 280, 350, 500,
};

static uint16_t bedding_bit(pet_bedding_t item)
{
    return item < PET_BEDDING_COUNT ? (uint16_t)(1u << item) : 0;
}

void pet_bedding_default(pet_bedding_state_t *bedding)
{
    if (bedding == NULL) {
        return;
    }
    *bedding = (pet_bedding_state_t){
        .owned_mask = bedding_bit(PET_BEDDING_CORAL),
        .active = PET_BEDDING_CORAL,
    };
}

void pet_bedding_roster_default(pet_bedding_roster_t *roster)
{
    if (roster == NULL) {
        return;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        pet_bedding_default(&roster->pets[i]);
    }
}

void pet_bedding_migrate(pet_bedding_state_t *bedding,
                         const pet_state_t *pet)
{
    if (bedding == NULL) {
        return;
    }
    pet_bedding_default(bedding);
    if (pet == NULL) {
        return;
    }
    /* Import the four colors previously encoded in pet->accessories. */
    for (uint8_t color = PET_BLANKET_CORAL;
         color < PET_BLANKET_COLOR_COUNT; ++color) {
        if (pet_blanket_owned(pet, (pet_blanket_color_t)color)) {
            bedding->owned_mask |=
                bedding_bit((pet_bedding_t)color);
        }
    }
    bedding->active = (uint8_t)pet_blanket_color(pet);
}

bool pet_bedding_valid(const pet_bedding_state_t *bedding)
{
    uint16_t valid_mask =
        (uint16_t)((1u << PET_BEDDING_COUNT) - 1u);
    return bedding != NULL &&
           (bedding->owned_mask & (uint16_t)~valid_mask) == 0 &&
           bedding->active < PET_BEDDING_COUNT &&
           (bedding->owned_mask & bedding_bit(
                (pet_bedding_t)bedding->active)) != 0;
}

bool pet_bedding_owned(const pet_bedding_state_t *bedding,
                       pet_bedding_t item)
{
    return bedding != NULL && item < PET_BEDDING_COUNT &&
           (bedding->owned_mask & bedding_bit(item)) != 0;
}

bool pet_bedding_select(pet_bedding_state_t *bedding, pet_bedding_t item)
{
    if (!pet_bedding_owned(bedding, item)) {
        return false;
    }
    bedding->active = (uint8_t)item;
    return true;
}

uint16_t pet_bedding_price(pet_bedding_t item)
{
    return item < PET_BEDDING_COUNT ? s_bedding_price[item] : 0;
}

bool pet_bedding_from_shop_item(pet_shop_item_t shop_item,
                                pet_bedding_t *bedding)
{
    if (shop_item < PET_SHOP_BLANKET_CORAL ||
        shop_item > PET_SHOP_BLANKET_RAINBOW || bedding == NULL) {
        return false;
    }
    *bedding =
        (pet_bedding_t)(shop_item - PET_SHOP_BLANKET_CORAL);
    return true;
}

pet_shop_result_t pet_bedding_buy(pet_state_t *pet,
                                  pet_bedding_state_t *bedding,
                                  pet_bedding_t item)
{
    if (pet == NULL || bedding == NULL || item >= PET_BEDDING_COUNT) {
        return PET_SHOP_OWNED;
    }
    if (pet_bedding_owned(bedding, item)) {
        pet_bedding_select(bedding, item);
        return PET_SHOP_OK;
    }
    uint16_t price = pet_bedding_price(item);
    if (pet->coins < price) {
        return PET_SHOP_NOT_ENOUGH;
    }
    pet->coins -= price;
    bedding->owned_mask |= bedding_bit(item);
    bedding->active = (uint8_t)item;
    pet->happiness =
        pet->happiness > PET_STAT_MAX - 35u
            ? PET_STAT_MAX : (uint16_t)(pet->happiness + 35u);
    return PET_SHOP_OK;
}
