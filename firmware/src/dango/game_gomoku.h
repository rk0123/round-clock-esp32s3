#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "gomoku.h"
#include "input.h"
#include "dango_pet.h"

typedef enum {
    GOMOKU_PHASE_PLAYER = 0,
    GOMOKU_PHASE_THINKING,
    GOMOKU_PHASE_DROPPING,
    GOMOKU_PHASE_COMPLETE,
} gomoku_phase_t;

typedef struct {
    gomoku_state_t board;
    uint32_t elapsed_ms;
    uint32_t phase_ms;
    uint32_t move_effect_ms;
    uint8_t cursor;
    uint8_t pet_target;
    uint8_t last_move;
    uint8_t last_actor;
    uint8_t phase;
    bool paused;
    bool exit_requested;
} gomoku_game_t;

void gomoku_game_start(gomoku_game_t *game, const pet_state_t *pet,
                       uint32_t seed);
void gomoku_game_update(gomoku_game_t *game, uint32_t elapsed_ms);
bool gomoku_game_handle_key(gomoku_game_t *game, input_key_t key);
void gomoku_game_draw(const gomoku_game_t *game, uint32_t now_ms);
game_result_t gomoku_game_result(const gomoku_game_t *game);
