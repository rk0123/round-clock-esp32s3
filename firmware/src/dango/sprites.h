#pragma once

#include <stdint.h>

typedef struct {
    uint16_t width;
    uint16_t height;
    const uint16_t *pixels;
} sprite_image_t;

extern const sprite_image_t g_sprite_room;
extern const sprite_image_t g_sprite_clinic;
extern const sprite_image_t g_sprite_hospital;
extern const sprite_image_t g_sprites_egg[3];
extern const sprite_image_t g_sprites_dino[3][4];
extern const sprite_image_t g_sprites_action[9];
extern const sprite_image_t g_sprites_scene_bg[10];
extern const sprite_image_t g_sprites_travel_card[16];
extern const sprite_image_t g_sprites_work[18];
extern const sprite_image_t g_sprites_event[13];
extern const sprite_image_t g_sprites_arcade[11];
