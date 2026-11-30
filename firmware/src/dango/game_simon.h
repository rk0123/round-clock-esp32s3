#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 记忆旋律可保存的最长序列长度。 */
#define SIMON_MAX_SEQUENCE 10

typedef struct {
    uint8_t sequence[SIMON_MAX_SEQUENCE];
    uint32_t score;
    uint32_t best;
    uint32_t phase_timer_ms;
    uint32_t seed;
    uint8_t length;
    uint8_t shown;
    uint8_t input_index;
    uint8_t lives;
    bool showing;
    bool paused;
    bool complete;
    bool victory;
    bool exit_requested;
    bool new_best;
} simon_game_t;

void simon_game_start(simon_game_t *game, uint32_t best_score);
void simon_game_update(simon_game_t *game, uint32_t elapsed_ms);
bool simon_game_handle_key(simon_game_t *game, input_key_t key);
void simon_game_draw(const simon_game_t *game, uint32_t now_ms);
game_result_t simon_game_result(const simon_game_t *game);
