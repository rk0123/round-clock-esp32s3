#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

#define PET_WALL_DECOR_COUNT 8

typedef enum {
    PET_WALL_DECOR_MINT = 0,
    PET_WALL_DECOR_SAKURA,
    PET_WALL_DECOR_OCEAN,
    PET_WALL_DECOR_FOREST,
    PET_WALL_DECOR_GALAXY,
    PET_WALL_DECOR_CLOUD,
    PET_WALL_DECOR_PEACH_STRIPE,
    PET_WALL_DECOR_LATTE_BRICK,
} pet_wall_decor_t;

typedef struct {
    uint16_t owned_mask;
    uint8_t active;
} pet_wall_decor_state_t;

typedef struct {
    pet_wall_decor_state_t pets[PET_ROSTER_MAX];
} pet_wall_decor_roster_t;

void pet_wall_decor_default(pet_wall_decor_state_t *wall_decor);
void pet_wall_decor_roster_default(pet_wall_decor_roster_t *roster);
bool pet_wall_decor_valid(const pet_wall_decor_state_t *wall_decor);
bool pet_wall_decor_owned(const pet_wall_decor_state_t *wall_decor,
                          pet_wall_decor_t item);
bool pet_wall_decor_select(pet_wall_decor_state_t *wall_decor,
                           pet_wall_decor_t item);
uint16_t pet_wall_decor_price(pet_wall_decor_t item);
bool pet_wall_decor_from_shop_item(pet_shop_item_t shop_item,
                                   pet_wall_decor_t *wall_decor);
pet_shop_result_t pet_wall_decor_buy(
    pet_state_t *pet, pet_wall_decor_state_t *wall_decor,
    pet_wall_decor_t item);
