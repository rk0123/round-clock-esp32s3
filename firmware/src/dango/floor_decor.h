#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

#define PET_FLOOR_DECOR_COUNT 8

typedef enum {
    PET_FLOOR_DECOR_WOOD = 0,
    PET_FLOOR_DECOR_SAKURA,
    PET_FLOOR_DECOR_OCEAN_TILE,
    PET_FLOOR_DECOR_MEADOW_TILE,
    PET_FLOOR_DECOR_GALAXY_STONE,
    PET_FLOOR_DECOR_CREAM_CHECKER,
    PET_FLOOR_DECOR_WARM_BRICK,
    PET_FLOOR_DECOR_MOON_MARBLE,
} pet_floor_decor_t;

typedef struct {
    uint16_t owned_mask;
    uint8_t active;
} pet_floor_decor_state_t;

typedef struct {
    pet_floor_decor_state_t pets[PET_ROSTER_MAX];
} pet_floor_decor_roster_t;

void pet_floor_decor_default(pet_floor_decor_state_t *floor_decor);
void pet_floor_decor_roster_default(pet_floor_decor_roster_t *roster);
bool pet_floor_decor_valid(const pet_floor_decor_state_t *floor_decor);
bool pet_floor_decor_owned(const pet_floor_decor_state_t *floor_decor,
                           pet_floor_decor_t item);
bool pet_floor_decor_select(pet_floor_decor_state_t *floor_decor,
                            pet_floor_decor_t item);
uint16_t pet_floor_decor_price(pet_floor_decor_t item);
bool pet_floor_decor_from_shop_item(pet_shop_item_t shop_item,
                                    pet_floor_decor_t *floor_decor);
pet_shop_result_t pet_floor_decor_buy(
    pet_state_t *pet, pet_floor_decor_state_t *floor_decor,
    pet_floor_decor_t item);
