#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 一局钓鱼固定进行 5 次抛竿判定。 */
#define FISH_CAST_COUNT 5

typedef struct {
    float marker_position;
    float fish_position;
    float marker_speed;
    int8_t marker_direction;
    uint32_t score;
    uint32_t best;
    uint32_t wait_ms;
    uint32_t seed;
    uint8_t round;
    uint8_t catches;
    uint8_t perfect_catches;
    bool last_catch;
    bool waiting;
    bool paused;
    bool complete;
    bool exit_requested;
    bool new_best;
} fish_game_t;

void fish_game_start(fish_game_t *game, uint32_t best_score);
void fish_game_update(fish_game_t *game, uint32_t elapsed_ms);
bool fish_game_handle_key(fish_game_t *game, input_key_t key);
void fish_game_draw(const fish_game_t *game, uint32_t now_ms);
game_result_t fish_game_result(const fish_game_t *game);
