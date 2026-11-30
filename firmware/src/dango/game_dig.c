#include "game_dig.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define CELL_WIDTH  49
#define CELL_HEIGHT 34
#define CELL_GAP_X  4
#define CELL_GAP_Y  4
#define GRID_X      16
#define GRID_Y      47

enum {
    DIG_EMPTY = 0,
    DIG_TREASURE,
    DIG_BOMB,
};

enum {
    CLUE_NONE = 0,
    CLUE_HOT,
    CLUE_WARM,
    CLUE_COLD,
};

static uint32_t dig_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

void dig_game_start(dig_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (dig_game_t){
        .digs_left = DIG_MAX_DIGS,
        .best = best_score,
        .seed = best_score * 73u + 0xD16u,
    };
    for (int placed = 0; placed < DIG_TREASURE_COUNT + DIG_BOMB_COUNT; ++placed) {
        int cell;
        do {
            cell = (int)(dig_random(&game->seed) % DIG_CELL_COUNT);
        } while (game->cell_type[cell] != DIG_EMPTY);
        game->cell_type[cell] = placed < DIG_TREASURE_COUNT ? DIG_TREASURE : DIG_BOMB;
    }
}

static uint8_t nearest_treasure_clue(const dig_game_t *game, int cell)
{
    float best = 100.0f;
    int cx = cell % DIG_GRID_WIDTH;
    int cy = cell / DIG_GRID_WIDTH;
    for (int i = 0; i < DIG_CELL_COUNT; ++i) {
        if (game->cell_type[i] != DIG_TREASURE) {
            continue;
        }
        int dx = cx - i % DIG_GRID_WIDTH;
        int dy = cy - i / DIG_GRID_WIDTH;
        float distance = sqrtf((float)(dx * dx + dy * dy));
        if (distance < best) {
            best = distance;
        }
    }
    if (best <= 1.5f) {
        return CLUE_HOT;
    }
    if (best <= 3.0f) {
        return CLUE_WARM;
    }
    return CLUE_COLD;
}

void dig_game_update(dig_game_t *game, uint32_t elapsed_ms)
{
    (void)game;
    (void)elapsed_ms;
}

bool dig_game_handle_key(dig_game_t *game, input_key_t key)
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
    int x = game->cursor % DIG_GRID_WIDTH;
    int y = game->cursor / DIG_GRID_WIDTH;
    switch (key) {
    case INPUT_KEY_LEFT:
        x = x == 0 ? DIG_GRID_WIDTH - 1 : x - 1;
        break;
    case INPUT_KEY_RIGHT:
        x = x == DIG_GRID_WIDTH - 1 ? 0 : x + 1;
        break;
    case INPUT_KEY_UP:
        y = y == 0 ? DIG_GRID_HEIGHT - 1 : y - 1;
        break;
    case INPUT_KEY_DOWN:
        y = y == DIG_GRID_HEIGHT - 1 ? 0 : y + 1;
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (game->revealed[game->cursor]) {
            return true;
        }
        game->revealed[game->cursor] = 1;
        --game->digs_left;
        if (game->cell_type[game->cursor] == DIG_TREASURE) {
            ++game->treasures_found;
            game->score += 500;
            game->last_clue = CLUE_HOT;
        } else if (game->cell_type[game->cursor] == DIG_BOMB) {
            game->score = game->score > 300 ? game->score - 300 : 0;
            game->last_clue = CLUE_COLD;
        } else {
            game->last_clue = nearest_treasure_clue(game, game->cursor);
            game->score += 50;
        }
        if (game->treasures_found >= DIG_TREASURE_COUNT) {
            game->complete = true;
            game->victory = true;
            game->score += game->digs_left * 80u;
        } else if (game->digs_left == 0) {
            game->complete = true;
            game->victory = false;
        }
        if (game->complete && game->score > game->best) {
            game->best = game->score;
            game->new_best = true;
        }
        return true;
    default:
        return false;
    }
    game->cursor = y * DIG_GRID_WIDTH + x;
    return true;
}

static void draw_cell_icon(int type, int x, int y)
{
    if (type == DIG_TREASURE) {
        display_fill_rect(x - 9, y - 5, 18, 12, DISPLAY_ORANGE);
        display_fill_rect(x - 9, y - 9, 18, 5, DISPLAY_YELLOW);
        display_fill_rect(x - 1, y - 9, 3, 12, DISPLAY_BROWN);
        display_fill_circle(x + 2, y, 2, DISPLAY_YELLOW);
    } else if (type == DIG_BOMB) {
        display_fill_circle(x, y + 1, 8, DISPLAY_NAVY);
        display_line(x + 5, y - 5, x + 9, y - 10, DISPLAY_BROWN);
        display_fill_circle(x + 10, y - 11, 2, DISPLAY_CORAL);
    } else {
        display_fill_circle(x, y, 6, DISPLAY_LIGHT_GRAY);
        display_line(x, y - 6, x, y + 6, DISPLAY_GRAY);
        display_line(x - 6, y, x + 6, y, DISPLAY_GRAY);
    }
}

static void draw_cell_cursor(int x, int y, uint32_t now_ms)
{
    uint16_t accent = (now_ms / 240u) % 2u == 0
                          ? DISPLAY_YELLOW : DISPLAY_ORANGE;
    display_rect(x - 3, y - 3, CELL_WIDTH + 6, CELL_HEIGHT + 6, accent);
    display_rect(x - 2, y - 2, CELL_WIDTH + 4, CELL_HEIGHT + 4, DISPLAY_NAVY);
    display_rect(x - 1, y - 1, CELL_WIDTH + 2, CELL_HEIGHT + 2, accent);
    int center_x = x + CELL_WIDTH / 2;
    int arrow_y = y + CELL_HEIGHT - 7 + (int)((now_ms / 180u) & 1u);
    display_line(center_x - 5, arrow_y, center_x, arrow_y + 4, accent);
    display_line(center_x, arrow_y + 4, center_x + 5, arrow_y, accent);
}

void dig_game_draw(const dig_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(242, 191, 109));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 31, DISPLAY_NAVY);
    /* 本地改动：顶栏标签缩短（挖掘次数/宝藏 -> 剩/宝）。 */
    display_text(8, 7, "挖宝", DISPLAY_YELLOW, 1);
    char info[40];
    snprintf(info, sizeof(info), "剩%u 宝%u/%u",
             game->digs_left, game->treasures_found, DIG_TREASURE_COUNT);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    for (int i = 0; i < DIG_CELL_COUNT; ++i) {
        int row = i / DIG_GRID_WIDTH;
        int col = i % DIG_GRID_WIDTH;
        int x = GRID_X + col * (CELL_WIDTH + CELL_GAP_X);
        int y = GRID_Y + row * (CELL_HEIGHT + CELL_GAP_Y);
        uint16_t color = game->revealed[i] ? DISPLAY_CREAM : DISPLAY_BROWN;
        display_round_rect(x, y, CELL_WIDTH, CELL_HEIGHT, 5, color);
        if (game->revealed[i]) {
            draw_cell_icon(game->cell_type[i], x + CELL_WIDTH / 2, y + CELL_HEIGHT / 2);
        } else {
            display_text_center(x + CELL_WIDTH / 2, y + 7, "?", DISPLAY_YELLOW, 1);
        }
        if (i == game->cursor) {
            draw_cell_cursor(x, y, now_ms);
        }
    }

    const char *clue = "";
    uint16_t clue_color = DISPLAY_NAVY;
    if (game->last_clue == CLUE_HOT) {
        clue = i18n_text(I18N_HOT);
        clue_color = DISPLAY_CORAL;
    } else if (game->last_clue == CLUE_WARM) {
        clue = i18n_text(I18N_WARM);
        clue_color = DISPLAY_ORANGE;
    } else if (game->last_clue == CLUE_COLD) {
        clue = i18n_text(I18N_COLD);
        clue_color = DISPLAY_BLUE;
    }
    if (clue[0] != '\0') {
        display_text_center(120, 204, clue, clue_color, 1);
    }

    if (game->complete) {
        display_fill_rect(30, 76, 180, 92, DISPLAY_NAVY);
        display_text_center(120, 88,
                            game->victory ? i18n_text(I18N_WIN) : i18n_text(I18N_LOSE),
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %lu", i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 111, info, DISPLAY_WHITE, 1);
        display_text_center(120, 134,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 153, i18n_text(I18N_GAME_EXIT), DISPLAY_YELLOW, 1);
    }
    display_text_center(120, 224, i18n_text(I18N_GAME_EXIT), DISPLAY_NAVY, 1);
}

game_result_t dig_game_result(const dig_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = (int)game->score / 150,
        .happiness = game->victory ? 160 : 40,
        .energy = -90,
        .strength = game->victory ? 20 : 5,
        .health = 5,
        .victory = game->victory,
    };
    return result;
}
