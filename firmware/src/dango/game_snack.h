#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 同时可存在的下落食物和炸弹对象池容量。 */
#define SNACK_ITEM_COUNT 20

typedef struct {
    float x;
    float y;
    float speed;
    uint32_t seed;
    uint8_t kind;
    bool active;
} snack_item_t;

typedef struct {
    snack_item_t items[SNACK_ITEM_COUNT];
    float player_x;
    uint32_t elapsed_ms;
    uint32_t spawn_ms;
    uint32_t score;
    uint32_t best;
    uint16_t caught;
    uint32_t seed;
    uint8_t lives;
    bool paused;
    bool complete;
    bool victory;
    bool exit_requested;
    bool new_best;
} snack_catch_game_t;

void snack_catch_start(snack_catch_game_t *game, uint32_t best_score);
void snack_catch_update(snack_catch_game_t *game, uint32_t elapsed_ms);
bool snack_catch_handle_key(snack_catch_game_t *game, input_key_t key);
void snack_catch_draw(const snack_catch_game_t *game, uint32_t now_ms);
game_result_t snack_catch_result(const snack_catch_game_t *game);
