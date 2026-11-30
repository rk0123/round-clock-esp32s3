#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

typedef struct {
    float marker;
    float marker_speed;
    float target_center;
    float target_width;
    uint32_t round_score[3];
    uint32_t total_score;
    uint32_t best;
    uint32_t elapsed_ms;
    uint32_t wait_ms;
    uint8_t round;
    uint8_t perfect_rounds;
    bool waiting_for_next;
    bool complete;
    bool exit_requested;
    bool new_best;
} train_game_t;

void train_game_start(train_game_t *game, uint32_t best_score);
void train_game_update(train_game_t *game, uint32_t elapsed_ms);
bool train_game_handle_key(train_game_t *game, input_key_t key);
void train_game_draw(const train_game_t *game, uint32_t now_ms);
game_result_t train_game_result(const train_game_t *game);
