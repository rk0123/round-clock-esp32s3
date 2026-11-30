#include "game_memory.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define MEMORY_COLUMNS 4
#define MEMORY_ROWS    3
#define CARD_WIDTH     48
#define CARD_HEIGHT    48
#define CARD_GAP       6
#define BOARD_X        12
#define BOARD_Y        43

static uint32_t random_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

void memory_game_start(memory_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (memory_game_t){
        .first_card = UINT8_MAX,
        .second_card = UINT8_MAX,
        .best = best_score,
        .seed = best_score * 31u + 0x4D454Du,
    };
    for (uint8_t i = 0; i < MEMORY_CARD_COUNT; ++i) {
        game->cards[i] = i / 2u;
    }
    for (int i = MEMORY_CARD_COUNT - 1; i > 0; --i) {
        uint32_t value = random_next(&game->seed) % (uint32_t)(i + 1);
        uint8_t swap = game->cards[i];
        game->cards[i] = game->cards[value];
        game->cards[value] = swap;
    }
}

static void finish_memory_game(memory_game_t *game)
{
    game->complete = true;
    uint32_t score = 3000u;
    uint32_t move_penalty = (uint32_t)game->moves * 110u;
    uint32_t time_penalty = (game->elapsed_ms / 1000u) * 5u;
    score = score > move_penalty + time_penalty ? score - move_penalty - time_penalty : 100u;
    if (score > game->best) {
        game->best = score;
        game->new_best = true;
    }
}

void memory_game_update(memory_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->first_card == UINT8_MAX || game->second_card == UINT8_MAX) {
        return;
    }

    game->wait_ms += elapsed_ms;
    if (game->wait_ms < 700) {
        return;
    }

    if (game->cards[game->first_card] == game->cards[game->second_card]) {
        game->card_state[game->first_card] = 2;
        game->card_state[game->second_card] = 2;
        ++game->matched_pairs;
        if (game->matched_pairs == MEMORY_CARD_COUNT / 2) {
            finish_memory_game(game);
        }
    } else {
        game->card_state[game->first_card] = 0;
        game->card_state[game->second_card] = 0;
    }
    game->first_card = UINT8_MAX;
    game->second_card = UINT8_MAX;
    game->wait_ms = 0;
}

bool memory_game_handle_key(memory_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (game->complete) {
        if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            game->exit_requested = true;
        }
        return true;
    }
    if (game->second_card != UINT8_MAX) {
        return false;
    }

    uint8_t row = game->cursor / MEMORY_COLUMNS;
    uint8_t column = game->cursor % MEMORY_COLUMNS;
    switch (key) {
    case INPUT_KEY_LEFT:
        column = column == 0 ? MEMORY_COLUMNS - 1 : column - 1;
        break;
    case INPUT_KEY_RIGHT:
        column = column == MEMORY_COLUMNS - 1 ? 0 : column + 1;
        break;
    case INPUT_KEY_UP:
        row = row == 0 ? MEMORY_ROWS - 1 : row - 1;
        break;
    case INPUT_KEY_DOWN:
        row = row == MEMORY_ROWS - 1 ? 0 : row + 1;
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (game->card_state[game->cursor] == 0) {
            game->card_state[game->cursor] = 1;
            if (game->first_card == UINT8_MAX) {
                game->first_card = game->cursor;
            } else if (game->cursor != game->first_card) {
                game->second_card = game->cursor;
                ++game->moves;
            }
        }
        return true;
    default:
        return false;
    }
    game->cursor = row * MEMORY_COLUMNS + column;
    return true;
}

static void draw_card_icon(int kind, int center_x, int center_y)
{
    switch (kind) {
    case 0:
        display_fill_circle(center_x, center_y, 11, DISPLAY_WHITE);
        display_fill_rect(center_x - 4, center_y - 10, 8, 4, DISPLAY_YELLOW);
        display_fill_circle(center_x + 4, center_y + 2, 2, DISPLAY_ORANGE);
        break;
    case 1:
        display_fill_rect(center_x - 11, center_y - 8, 22, 17, DISPLAY_GREEN);
        display_fill_rect(center_x + 7, center_y - 3, 8, 6, DISPLAY_DARK_GREEN);
        display_fill_rect(center_x - 4, center_y - 4, 4, 4, DISPLAY_WHITE);
        display_fill_rect(center_x - 3, center_y - 4, 2, 2, DISPLAY_NAVY);
        break;
    case 2:
        display_line(center_x, center_y - 11, center_x + 4, center_y - 3, DISPLAY_YELLOW);
        display_line(center_x + 4, center_y - 3, center_x + 12, center_y - 2, DISPLAY_YELLOW);
        display_line(center_x + 12, center_y - 2, center_x + 5, center_y + 4, DISPLAY_YELLOW);
        display_line(center_x + 5, center_y + 4, center_x + 7, center_y + 12, DISPLAY_YELLOW);
        display_line(center_x + 7, center_y + 12, center_x, center_y + 7, DISPLAY_YELLOW);
        display_line(center_x, center_y + 7, center_x - 7, center_y + 12, DISPLAY_YELLOW);
        display_line(center_x - 7, center_y + 12, center_x - 5, center_y + 4, DISPLAY_YELLOW);
        display_line(center_x - 5, center_y + 4, center_x - 12, center_y - 2, DISPLAY_YELLOW);
        display_line(center_x - 12, center_y - 2, center_x - 4, center_y - 3, DISPLAY_YELLOW);
        display_line(center_x - 4, center_y - 3, center_x, center_y - 11, DISPLAY_YELLOW);
        break;
    case 3:
        display_fill_circle(center_x - 5, center_y - 3, 7, DISPLAY_CORAL);
        display_fill_circle(center_x + 5, center_y - 3, 7, DISPLAY_CORAL);
        display_line(center_x - 11, center_y, center_x, center_y + 11, DISPLAY_CORAL);
        display_line(center_x + 11, center_y, center_x, center_y + 11, DISPLAY_CORAL);
        break;
    case 4:
        display_fill_circle(center_x, center_y + 2, 10, DISPLAY_CORAL);
        display_fill_rect(center_x - 1, center_y - 12, 3, 8, DISPLAY_DARK_GREEN);
        display_fill_rect(center_x + 2, center_y - 11, 7, 4, DISPLAY_GREEN);
        break;
    default:
        display_line(center_x + 5, center_y - 12, center_x - 6, center_y + 1, DISPLAY_BLUE);
        display_line(center_x - 6, center_y + 1, center_x + 2, center_y + 1, DISPLAY_BLUE);
        display_line(center_x + 2, center_y + 1, center_x - 5, center_y + 12, DISPLAY_BLUE);
        break;
    }
}

static void draw_card_cursor(int x, int y, uint32_t now_ms)
{
    uint16_t accent = (now_ms / 240u) % 2u == 0
                          ? DISPLAY_YELLOW : DISPLAY_ORANGE;
    display_rect(x - 3, y - 3, CARD_WIDTH + 6, CARD_HEIGHT + 6, accent);
    display_rect(x - 2, y - 2, CARD_WIDTH + 4, CARD_HEIGHT + 4, DISPLAY_NAVY);
    display_rect(x - 1, y - 1, CARD_WIDTH + 2, CARD_HEIGHT + 2, accent);
    int center_x = x + CARD_WIDTH / 2;
    int arrow_y = y + CARD_HEIGHT - 8 + (int)((now_ms / 180u) & 1u);
    display_line(center_x - 5, arrow_y, center_x, arrow_y + 4, accent);
    display_line(center_x, arrow_y + 4, center_x + 5, arrow_y, accent);
}

void memory_game_draw(const memory_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(255, 188, 210));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    /* 本地改动：16px 中文顶栏放不下上游那套长标签，改短（配对/步数 -> 0/6 步0）。 */
    display_text(8, 7, "翻牌", DISPLAY_YELLOW, 1);
    char info[40];
    snprintf(info, sizeof(info), "%u/%u 步%u",
             game->matched_pairs, MEMORY_CARD_COUNT / 2, game->moves);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    for (int i = 0; i < MEMORY_CARD_COUNT; ++i) {
        int row = i / MEMORY_COLUMNS;
        int column = i % MEMORY_COLUMNS;
        int x = BOARD_X + column * (CARD_WIDTH + CARD_GAP);
        int y = BOARD_Y + row * (CARD_HEIGHT + CARD_GAP);
        uint16_t color = game->card_state[i] == 2 ? DISPLAY_MINT : DISPLAY_PURPLE;
        if (game->card_state[i] == 1) {
            color = DISPLAY_WHITE;
        }
        display_round_rect(x, y, CARD_WIDTH, CARD_HEIGHT, 5, color);
        if (game->card_state[i] == 0) {
            display_text_center(x + CARD_WIDTH / 2, y + 16, "?", DISPLAY_YELLOW, 1);
        } else {
            draw_card_icon(game->cards[i], x + CARD_WIDTH / 2, y + CARD_HEIGHT / 2);
        }
        if (i == game->cursor && !game->complete) {
            draw_card_cursor(x, y, now_ms);
        }
    }

    if (game->complete) {
        display_fill_rect(35, 82, 170, 74, DISPLAY_NAVY);
        display_text_center(120, 94, i18n_text(I18N_WIN), DISPLAY_YELLOW, 1);
        display_text_center(120, 117,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(I18N_MEMORY),
                            DISPLAY_WHITE, 1);
        display_text_center(120, 139, i18n_text(I18N_GAME_RETRY), DISPLAY_GREEN, 1);
    }
    display_text_center(120, 224, i18n_text(I18N_GAME_EXIT), DISPLAY_NAVY, 1);
}

game_result_t memory_game_result(const memory_game_t *game)
{
    uint32_t score = 3000u;
    uint32_t penalty = (uint32_t)game->moves * 110u + (game->elapsed_ms / 1000u) * 5u;
    score = score > penalty ? score - penalty : 100u;
    game_result_t result = {
        .score = (int)score,
        .coins = (int)score / 100,
        .happiness = game->complete ? 130 : 30,
        .energy = -70,
        .strength = 0,
        .health = 5,
        .victory = game->complete,
    };
    return result;
}
