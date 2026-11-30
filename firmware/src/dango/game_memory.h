#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 翻牌总数必须为偶数，当前生成 6 对共 12 张。 */
#define MEMORY_CARD_COUNT 12

typedef struct {
    uint8_t cards[MEMORY_CARD_COUNT];
    uint8_t card_state[MEMORY_CARD_COUNT];
    uint8_t cursor;
    uint8_t first_card;
    uint8_t second_card;
    uint8_t moves;
    uint8_t matched_pairs;
    uint16_t wait_ms;
    uint32_t elapsed_ms;
    uint32_t best;
    uint32_t seed;
    bool complete;
    bool exit_requested;
    bool new_best;
} memory_game_t;

void memory_game_start(memory_game_t *game, uint32_t best_score);
void memory_game_update(memory_game_t *game, uint32_t elapsed_ms);
bool memory_game_handle_key(memory_game_t *game, input_key_t key);
void memory_game_draw(const memory_game_t *game, uint32_t now_ms);
game_result_t memory_game_result(const memory_game_t *game);
