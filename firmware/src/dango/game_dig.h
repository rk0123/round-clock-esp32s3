#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* Board capacity and per-round treasure/bomb limits. */
/* 宝藏挖掘棋盘尺寸；当前为 4x4，共 16 格。 */
#define DIG_GRID_WIDTH  4
#define DIG_GRID_HEIGHT 4
#define DIG_CELL_COUNT  (DIG_GRID_WIDTH * DIG_GRID_HEIGHT)
/* 每局固定放置 3 个宝藏和 3 个炸弹。 */
#define DIG_TREASURE_COUNT 3
#define DIG_BOMB_COUNT  3
/* 每局最多允许挖掘 10 次。 */
#define DIG_MAX_DIGS    10

typedef struct {
    uint8_t cell_type[DIG_CELL_COUNT];
    uint8_t revealed[DIG_CELL_COUNT];
    uint8_t cursor;
    uint8_t digs_left;
    uint8_t treasures_found;
    uint8_t last_clue;
    uint32_t score;
    uint32_t best;
    uint32_t seed;
    bool complete;
    bool victory;
    bool exit_requested;
    bool new_best;
} dig_game_t;

void dig_game_start(dig_game_t *game, uint32_t best_score);
void dig_game_update(dig_game_t *game, uint32_t elapsed_ms);
bool dig_game_handle_key(dig_game_t *game, input_key_t key);
void dig_game_draw(const dig_game_t *game, uint32_t now_ms);
game_result_t dig_game_result(const dig_game_t *game);
