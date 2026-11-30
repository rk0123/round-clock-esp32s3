#pragma once

#include <stdbool.h>
#include <stdint.h>

/* 五子棋为 11x11 棋盘，尺寸同时用于状态校验、AI 和绘制。 */
#define GOMOKU_BOARD_SIZE 11
/* 棋盘总格数，用于一维数组存储。 */
#define GOMOKU_CELL_COUNT (GOMOKU_BOARD_SIZE * GOMOKU_BOARD_SIZE)

typedef enum {
    GOMOKU_EMPTY = 0,
    GOMOKU_PLAYER = 1,
    GOMOKU_PET = 2,
} gomoku_piece_t;

typedef enum {
    GOMOKU_IN_PROGRESS = 0,
    GOMOKU_PLAYER_WIN,
    GOMOKU_PET_WIN,
    GOMOKU_DRAW,
} gomoku_outcome_t;

typedef struct {
    uint8_t board[GOMOKU_CELL_COUNT];
    uint8_t winning_cells[GOMOKU_BOARD_SIZE];
    uint8_t winning_count;
    uint8_t moves;
    uint8_t outcome;
    uint8_t aggression;
    uint8_t caution;
    uint8_t skill;
    uint32_t seed;
} gomoku_state_t;

void gomoku_state_start(gomoku_state_t *state, uint8_t aggression,
                        uint8_t caution, uint8_t skill, uint32_t seed);
bool gomoku_is_legal_move(const gomoku_state_t *state, uint8_t row,
                          uint8_t column);
bool gomoku_place(gomoku_state_t *state, uint8_t row, uint8_t column,
                  uint8_t player);
uint8_t gomoku_choose_move(gomoku_state_t *state, uint8_t player);
bool gomoku_state_valid(const gomoku_state_t *state);
