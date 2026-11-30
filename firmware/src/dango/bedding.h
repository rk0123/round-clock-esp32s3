#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

/* 被子衣柜容量；前四个编号与旧版宠物 accessory 被子颜色一一对应。 */
#define PET_BEDDING_COUNT 10

typedef enum {
    PET_BEDDING_CORAL = 0,
    PET_BEDDING_MINT,
    PET_BEDDING_LAVENDER,
    PET_BEDDING_LEMON,
    PET_BEDDING_SKY,
    PET_BEDDING_CHERRY,
    PET_BEDDING_OCEAN,
    PET_BEDDING_FOREST,
    PET_BEDDING_GALAXY,
    PET_BEDDING_RAINBOW,
} pet_bedding_t;

typedef struct {
    uint16_t owned_mask;
    uint8_t active;
} pet_bedding_state_t;

typedef struct {
    pet_bedding_state_t pets[PET_ROSTER_MAX];
} pet_bedding_roster_t;

void pet_bedding_default(pet_bedding_state_t *bedding);
void pet_bedding_roster_default(pet_bedding_roster_t *roster);
void pet_bedding_migrate(pet_bedding_state_t *bedding,
                         const pet_state_t *pet);
bool pet_bedding_valid(const pet_bedding_state_t *bedding);
bool pet_bedding_owned(const pet_bedding_state_t *bedding,
                       pet_bedding_t item);
bool pet_bedding_select(pet_bedding_state_t *bedding, pet_bedding_t item);
uint16_t pet_bedding_price(pet_bedding_t item);
bool pet_bedding_from_shop_item(pet_shop_item_t shop_item,
                                pet_bedding_t *bedding);
pet_shop_result_t pet_bedding_buy(pet_state_t *pet,
                                  pet_bedding_state_t *bedding,
                                  pet_bedding_t item);
