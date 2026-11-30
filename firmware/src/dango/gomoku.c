#include "gomoku.h"

#include <stddef.h>
#include <stdlib.h>

static bool in_bounds(int row, int column)
{
    return row >= 0 && row < GOMOKU_BOARD_SIZE &&
           column >= 0 && column < GOMOKU_BOARD_SIZE;
}

static uint8_t opponent_of(uint8_t player)
{
    return player == GOMOKU_PLAYER ? GOMOKU_PET : GOMOKU_PLAYER;
}

static bool would_win(const gomoku_state_t *state, int row, int column,
                      uint8_t player)
{
    static const int8_t directions[4][2] = {
        {1, 0}, {0, 1}, {1, 1}, {1, -1},
    };
    for (int direction = 0; direction < 4; ++direction) {
        int count = 1;
        for (int sign = -1; sign <= 1; sign += 2) {
            int r = row + directions[direction][0] * sign;
            int c = column + directions[direction][1] * sign;
            while (in_bounds(r, c) &&
                   state->board[r * GOMOKU_BOARD_SIZE + c] == player) {
                ++count;
                r += directions[direction][0] * sign;
                c += directions[direction][1] * sign;
            }
        }
        if (count >= 5) {
            return true;
        }
    }
    return false;
}

static int line_window_score(const gomoku_state_t *state, int row, int column,
                             uint8_t player, int dr, int dc)
{
    static const int weights[6] = {
        0, 3, 24, 260, 14000, 1000000,
    };
    uint8_t opponent = opponent_of(player);
    int total = 0;
    for (int start = -4; start <= 0; ++start) {
        int friendly = 0;
        bool blocked = false;
        for (int offset = 0; offset < 5; ++offset) {
            int r = row + (start + offset) * dr;
            int c = column + (start + offset) * dc;
            if (!in_bounds(r, c)) {
                blocked = true;
                break;
            }
            uint8_t cell = state->board[r * GOMOKU_BOARD_SIZE + c];
            if (cell == opponent) {
                blocked = true;
                break;
            }
            if (cell == player || (r == row && c == column)) {
                ++friendly;
            }
        }
        if (!blocked) {
            total += weights[friendly];
        }
    }
    return total;
}

static int score_candidate(const gomoku_state_t *state, uint8_t index,
                           uint8_t player)
{
    static const int8_t directions[4][2] = {
        {1, 0}, {0, 1}, {1, 1}, {1, -1},
    };
    int row = index / GOMOKU_BOARD_SIZE;
    int column = index % GOMOKU_BOARD_SIZE;
    int score = 0;
    for (int direction = 0; direction < 4; ++direction) {
        score += line_window_score(
            state, row, column, player, directions[direction][0],
            directions[direction][1]);
    }
    int center = GOMOKU_BOARD_SIZE / 2;
    score += 12 - (abs(row - center) + abs(column - center)) * 2;
    return score;
}

static bool has_nearby_stone(const gomoku_state_t *state, int row, int column)
{
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            if (dr == 0 && dc == 0) {
                continue;
            }
            int r = row + dr;
            int c = column + dc;
            if (in_bounds(r, c) &&
                state->board[r * GOMOKU_BOARD_SIZE + c] != GOMOKU_EMPTY) {
                return true;
            }
        }
    }
    return false;
}

static uint32_t mix32(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16);
}

void gomoku_state_start(gomoku_state_t *state, uint8_t aggression,
                        uint8_t caution, uint8_t skill, uint32_t seed)
{
    if (state == NULL) {
        return;
    }
    *state = (gomoku_state_t){
        .aggression = aggression,
        .caution = caution,
        .skill = skill,
        .seed = seed,
    };
}

bool gomoku_is_legal_move(const gomoku_state_t *state, uint8_t row,
                          uint8_t column)
{
    return state != NULL && state->outcome == GOMOKU_IN_PROGRESS &&
           row < GOMOKU_BOARD_SIZE && column < GOMOKU_BOARD_SIZE &&
           state->board[row * GOMOKU_BOARD_SIZE + column] == GOMOKU_EMPTY;
}

static void record_winning_line(gomoku_state_t *state, uint8_t index,
                                uint8_t player)
{
    static const int8_t directions[4][2] = {
        {1, 0}, {0, 1}, {1, 1}, {1, -1},
    };
    int row = index / GOMOKU_BOARD_SIZE;
    int column = index % GOMOKU_BOARD_SIZE;
    for (int direction = 0; direction < 4; ++direction) {
        int start_row = row;
        int start_column = column;
        while (in_bounds(start_row - directions[direction][0],
                         start_column - directions[direction][1]) &&
               state->board[(start_row - directions[direction][0]) *
                                GOMOKU_BOARD_SIZE +
                            start_column - directions[direction][1]] == player) {
            start_row -= directions[direction][0];
            start_column -= directions[direction][1];
        }
        uint8_t cells[GOMOKU_BOARD_SIZE];
        uint8_t count = 0;
        int r = start_row;
        int c = start_column;
        while (in_bounds(r, c) && count < GOMOKU_BOARD_SIZE &&
               state->board[r * GOMOKU_BOARD_SIZE + c] == player) {
            cells[count++] = (uint8_t)(r * GOMOKU_BOARD_SIZE + c);
            r += directions[direction][0];
            c += directions[direction][1];
        }
        if (count >= 5) {
            state->winning_count = count;
            for (uint8_t i = 0; i < count; ++i) {
                state->winning_cells[i] = cells[i];
            }
            return;
        }
    }
}

bool gomoku_place(gomoku_state_t *state, uint8_t row, uint8_t column,
                  uint8_t player)
{
    if (!gomoku_is_legal_move(state, row, column) ||
        (player != GOMOKU_PLAYER && player != GOMOKU_PET)) {
        return false;
    }
    uint8_t index = (uint8_t)(row * GOMOKU_BOARD_SIZE + column);
    state->board[index] = player;
    ++state->moves;
    state->winning_count = 0;
    record_winning_line(state, index, player);
    if (state->winning_count >= 5) {
        state->outcome = player == GOMOKU_PLAYER
                             ? GOMOKU_PLAYER_WIN : GOMOKU_PET_WIN;
    } else if (state->moves >= GOMOKU_CELL_COUNT) {
        state->outcome = GOMOKU_DRAW;
    }
    return true;
}

uint8_t gomoku_choose_move(gomoku_state_t *state, uint8_t player)
{
    if (state == NULL || state->outcome != GOMOKU_IN_PROGRESS ||
        (player != GOMOKU_PLAYER && player != GOMOKU_PET)) {
        return UINT8_MAX;
    }
    uint8_t opponent = opponent_of(player);
    if (state->moves == 0) {
        return (uint8_t)(GOMOKU_BOARD_SIZE / 2 * GOMOKU_BOARD_SIZE +
                         GOMOKU_BOARD_SIZE / 2);
    }

    for (uint8_t index = 0; index < GOMOKU_CELL_COUNT; ++index) {
        if (state->board[index] == GOMOKU_EMPTY &&
            would_win(state, index / GOMOKU_BOARD_SIZE,
                      index % GOMOKU_BOARD_SIZE, player)) {
            return index;
        }
    }
    for (uint8_t index = 0; index < GOMOKU_CELL_COUNT; ++index) {
        if (state->board[index] == GOMOKU_EMPTY &&
            would_win(state, index / GOMOKU_BOARD_SIZE,
                      index % GOMOKU_BOARD_SIZE, opponent)) {
            return index;
        }
    }

    int best_score = -1;
    uint8_t best_move = UINT8_MAX;
    for (uint8_t index = 0; index < GOMOKU_CELL_COUNT; ++index) {
        int row = index / GOMOKU_BOARD_SIZE;
        int column = index % GOMOKU_BOARD_SIZE;
        if (state->board[index] != GOMOKU_EMPTY ||
            !has_nearby_stone(state, row, column)) {
            continue;
        }
        int attack = score_candidate(state, index, player);
        int defense = score_candidate(state, index, opponent);
        int score = attack * state->aggression / 100 +
                    defense * state->caution / 100;
        uint32_t jitter =
            (100u - state->skill) * 12u;
        score += (int)(mix32(state->seed ^
                             (uint32_t)index * 0x9E3779B9u ^
                             (uint32_t)state->moves * 0x85EBCA6Bu) %
                       (jitter + 1u));
        if (score > best_score) {
            best_score = score;
            best_move = index;
        }
    }
    state->seed = mix32(state->seed + state->moves + 1u);
    return best_move;
}

bool gomoku_state_valid(const gomoku_state_t *state)
{
    if (state == NULL || state->moves > GOMOKU_CELL_COUNT ||
        state->outcome > GOMOKU_DRAW ||
        state->winning_count > GOMOKU_BOARD_SIZE) {
        return false;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < GOMOKU_CELL_COUNT; ++i) {
        if (state->board[i] > GOMOKU_PET) {
            return false;
        }
        if (state->board[i] != GOMOKU_EMPTY) {
            ++count;
        }
    }
    return count == state->moves;
}
