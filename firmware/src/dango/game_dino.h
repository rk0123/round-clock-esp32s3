#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

typedef struct {
    float player_y;
    float player_vy;
    float obstacle_x;
    float obstacle_speed;
    float cloud_x;
    float collectible_x;
    float collectible_y;
    uint32_t distance;
    uint32_t score;
    uint32_t best;
    uint32_t rng;
    uint32_t animation_ms;
    uint16_t obstacle_kind;
    uint8_t lives;
    bool jumping;
    bool paused;
    bool game_over;
    bool exit_requested;
    bool new_best;
} dino_game_t;

void dino_game_start(dino_game_t *game, uint32_t best_score);
void dino_game_update(dino_game_t *game, uint32_t elapsed_ms);
bool dino_game_handle_key(dino_game_t *game, input_key_t key);
void dino_game_draw(const dino_game_t *game, uint32_t now_ms);
game_result_t dino_game_result(const dino_game_t *game);
