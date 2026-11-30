#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

typedef struct {
    const pet_state_t *pet;
    int x;
    int baseline;
    uint32_t now_ms;
    uint32_t motion_ms;
    int8_t facing_x;
    int8_t facing_y;
    uint8_t map;
    bool moving;
} rpg_actor_view_t;

void rpg_actor_draw(const rpg_actor_view_t *view);
void rpg_actor_draw_face(const pet_state_t *pet, int x, int sprite_y,
                         int8_t facing_x, int8_t facing_y, uint32_t now_ms);
