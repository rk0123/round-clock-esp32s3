#include "game_gomoku.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define BOARD_X       28
#define BOARD_Y       36
#define BOARD_PIXELS  176
#define GRID_X        36
#define GRID_Y        46
#define GRID_STEP     16
#define THINK_MS      520
#define DROP_MS       650
#define EFFECT_MS     360

static uint8_t clamp_u8(int value, int minimum, int maximum)
{
    if (value < minimum) {
        return (uint8_t)minimum;
    }
    if (value > maximum) {
        return (uint8_t)maximum;
    }
    return (uint8_t)value;
}

void gomoku_game_start(gomoku_game_t *game, const pet_state_t *pet,
                       uint32_t seed)
{
    if (game == NULL) {
        return;
    }
    uint8_t stage = pet != NULL && pet->stage <= PET_STAGE_ADULT
                        ? pet->stage : PET_STAGE_BABY;
    int skill = 30 + stage * 12;
    int aggression = 100;
    int caution = 105;
    if (pet != NULL) {
        skill += pet->profile.personality.decision / 50;
        aggression += pet->profile.personality.energy / 40;
        caution += pet->profile.personality.perception / 50;
        if (pet->path == PET_PATH_BATTLE) {
            aggression += 22;
            caution -= 8;
        } else if (pet->path == PET_PATH_CARING) {
            aggression -= 12;
            caution += 20;
        } else {
            aggression += 5;
            caution += 5;
        }
    }
    *game = (gomoku_game_t){
        .cursor = (uint8_t)(GOMOKU_BOARD_SIZE / 2 * GOMOKU_BOARD_SIZE +
                            GOMOKU_BOARD_SIZE / 2),
        .pet_target = UINT8_MAX,
        .last_move = UINT8_MAX,
        .phase = GOMOKU_PHASE_PLAYER,
    };
    gomoku_state_start(&game->board,
                       clamp_u8(aggression, 60, 145),
                       clamp_u8(caution, 60, 145),
                       clamp_u8(skill, 20, 95),
                       seed != 0 ? seed : 0x60D0C0DEu);
}

static void set_complete_if_finished(gomoku_game_t *game)
{
    if (game->board.outcome != GOMOKU_IN_PROGRESS) {
        game->phase = GOMOKU_PHASE_COMPLETE;
        game->pet_target = UINT8_MAX;
    }
}

void gomoku_game_update(gomoku_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    game->move_effect_ms = game->move_effect_ms > elapsed_ms
                               ? game->move_effect_ms - elapsed_ms : 0;
    if (game->phase == GOMOKU_PHASE_THINKING) {
        game->phase_ms += elapsed_ms;
        if (game->phase_ms >= THINK_MS) {
            game->pet_target = gomoku_choose_move(&game->board, GOMOKU_PET);
            game->phase_ms = 0;
            game->phase = game->pet_target == UINT8_MAX
                              ? GOMOKU_PHASE_PLAYER
                              : GOMOKU_PHASE_DROPPING;
        }
    } else if (game->phase == GOMOKU_PHASE_DROPPING) {
        game->phase_ms += elapsed_ms;
        if (game->phase_ms >= DROP_MS) {
            uint8_t row = game->pet_target / GOMOKU_BOARD_SIZE;
            uint8_t column = game->pet_target % GOMOKU_BOARD_SIZE;
            if (gomoku_place(&game->board, row, column, GOMOKU_PET)) {
                game->last_move = game->pet_target;
                game->last_actor = GOMOKU_PET;
                game->move_effect_ms = EFFECT_MS;
            }
            game->pet_target = UINT8_MAX;
            game->phase_ms = 0;
            game->phase = GOMOKU_PHASE_PLAYER;
            set_complete_if_finished(game);
        }
    }
}

bool gomoku_game_handle_key(gomoku_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (game->phase == GOMOKU_PHASE_COMPLETE) {
            game->exit_requested = true;
        } else {
            game->paused = !game->paused;
        }
        return true;
    }
    if (game->phase == GOMOKU_PHASE_COMPLETE) {
        if (key == INPUT_KEY_A) {
            game->exit_requested = true;
        }
        return true;
    }
    if (game->paused || game->phase != GOMOKU_PHASE_PLAYER) {
        return false;
    }

    uint8_t row = game->cursor / GOMOKU_BOARD_SIZE;
    uint8_t column = game->cursor % GOMOKU_BOARD_SIZE;
    switch (key) {
    case INPUT_KEY_LEFT:
        column = column == 0 ? 0 : column - 1;
        break;
    case INPUT_KEY_RIGHT:
        column = column == GOMOKU_BOARD_SIZE - 1
                     ? GOMOKU_BOARD_SIZE - 1 : column + 1;
        break;
    case INPUT_KEY_UP:
        row = row == 0 ? 0 : row - 1;
        break;
    case INPUT_KEY_DOWN:
        row = row == GOMOKU_BOARD_SIZE - 1
                  ? GOMOKU_BOARD_SIZE - 1 : row + 1;
        break;
    case INPUT_KEY_A:
        if (!gomoku_is_legal_move(&game->board, row, column)) {
            return true;
        }
        if (gomoku_place(&game->board, row, column, GOMOKU_PLAYER)) {
            game->last_move = (uint8_t)(row * GOMOKU_BOARD_SIZE + column);
            game->last_actor = GOMOKU_PLAYER;
            game->move_effect_ms = EFFECT_MS;
            game->phase_ms = 0;
            game->phase = GOMOKU_PHASE_THINKING;
            set_complete_if_finished(game);
        }
        return true;
    default:
        return false;
    }
    game->cursor = (uint8_t)(row * GOMOKU_BOARD_SIZE + column);
    return true;
}

static void draw_stone(int x, int y, uint8_t player, bool winning,
                       uint32_t now_ms)
{
    if (player == GOMOKU_PLAYER) {
        display_fill_circle(x, y, 6, DISPLAY_NAVY);
        display_fill_circle(x - 2, y - 2, 2, DISPLAY_RGB565(116, 135, 166));
    } else {
        display_fill_circle(x, y, 6, DISPLAY_NAVY);
        display_fill_circle(x, y, 5, DISPLAY_WHITE);
        display_fill_circle(x - 2, y - 2, 2, DISPLAY_SKY);
    }
    if (winning) {
        display_circle(x, y, 8 + (int)(now_ms / 180u % 2u),
                       DISPLAY_YELLOW);
    }
}

static void draw_pet_avatar(int x, int y, const gomoku_game_t *game,
                            uint32_t now_ms)
{
    int bob = game->phase == GOMOKU_PHASE_THINKING
                  ? (int)(now_ms / 180u % 2u) : 0;
    y += bob;
    display_fill_circle(x - 7, y - 8, 4, DISPLAY_WHITE);
    display_fill_circle(x + 7, y - 8, 4, DISPLAY_WHITE);
    display_fill_circle(x, y, 12, DISPLAY_NAVY);
    display_fill_circle(x, y, 11, DISPLAY_CREAM);
    int eye_height = now_ms % 4200u < 120u ? 2 : 7;
    display_fill_rect(x - 5, y - 2, 2, eye_height, DISPLAY_NAVY);
    display_fill_rect(x + 5, y - 2, 2, eye_height, DISPLAY_NAVY);
    if (game->phase == GOMOKU_PHASE_THINKING) {
        for (int i = 0; i < 3; ++i) {
            if ((now_ms / 260u) % 3u >= (uint32_t)i) {
                display_fill_circle(x + 11 + i * 3, y - 14, 1, DISPLAY_YELLOW);
            }
        }
    }
}

static void draw_dropping_pet(int target, const gomoku_game_t *game,
                              uint32_t now_ms)
{
    int column = target % GOMOKU_BOARD_SIZE;
    int row = target / GOMOKU_BOARD_SIZE;
    int x = GRID_X + column * GRID_STEP;
    int y = GRID_Y + row * GRID_STEP;
    int progress = game->phase_ms > DROP_MS ? DROP_MS : (int)game->phase_ms;
    int lift = 16 - progress * 16 / DROP_MS;
    if (progress > DROP_MS * 2 / 3) {
        display_circle(x, y, 6, DISPLAY_YELLOW);
    }
    draw_pet_avatar(x, y - lift - 10, game, now_ms);
    display_line(x, y - lift - 1, x, y - 8, DISPLAY_WHITE);
}

static void draw_cursor_marker(int x, int y, uint32_t now_ms, bool active,
                               bool occupied)
{
    uint16_t accent =
        active ? (now_ms % 620u < 310u ? DISPLAY_CORAL : DISPLAY_YELLOW)
               : DISPLAY_MINT;
    display_circle(x, y, occupied ? 8 : 7, DISPLAY_WHITE);
    display_circle(x, y, occupied ? 7 : 6, DISPLAY_NAVY);
    const int outer = 9;
    const int inner = 4;
    display_line(x - outer, y - outer, x - inner, y - outer, DISPLAY_NAVY);
    display_line(x - outer, y - outer, x - outer, y - inner, DISPLAY_NAVY);
    display_line(x + outer, y - outer, x + inner, y - outer, DISPLAY_NAVY);
    display_line(x + outer, y - outer, x + outer, y - inner, DISPLAY_NAVY);
    display_line(x - outer, y + outer, x - inner, y + outer, DISPLAY_NAVY);
    display_line(x - outer, y + outer, x - outer, y + inner, DISPLAY_NAVY);
    display_line(x + outer, y + outer, x + inner, y + outer, DISPLAY_NAVY);
    display_line(x + outer, y + outer, x + outer, y + inner, DISPLAY_NAVY);
    display_line(x - outer + 1, y - outer + 1, x - inner + 1, y - outer + 1,
                 accent);
    display_line(x - outer + 1, y - outer + 1, x - outer + 1, y - inner + 1,
                 accent);
    display_line(x + outer - 1, y - outer + 1, x + inner - 1, y - outer + 1,
                 accent);
    display_line(x + outer - 1, y - outer + 1, x + outer - 1, y - inner + 1,
                 accent);
    display_line(x - outer + 1, y + outer - 1, x - inner + 1, y + outer - 1,
                 accent);
    display_line(x - outer + 1, y + outer - 1, x - outer + 1, y + inner - 1,
                 accent);
    display_line(x + outer - 1, y + outer - 1, x + inner - 1, y + outer - 1,
                 accent);
    display_line(x + outer - 1, y + outer - 1, x + outer - 1, y + inner - 1,
                 accent);
}

void gomoku_game_draw(const gomoku_game_t *game, uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(246, 186, 115));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_GOMOKU), DISPLAY_YELLOW, 1);
    const char *status =
        game->phase == GOMOKU_PHASE_COMPLETE ? "" :
        game->phase == GOMOKU_PHASE_PLAYER
            ? i18n_text(I18N_GOMOKU_YOUR_TURN)
            : i18n_text(I18N_GOMOKU_THINKING);
    display_text_right(232, 7, status, DISPLAY_WHITE, 1);

    display_round_rect(BOARD_X - 3, BOARD_Y - 3, BOARD_PIXELS + 6,
                       BOARD_PIXELS + 6, 7, DISPLAY_RGB565(177, 105, 55));
    display_round_rect(BOARD_X, BOARD_Y, BOARD_PIXELS, BOARD_PIXELS, 5,
                       DISPLAY_RGB565(236, 181, 93));
    for (int i = 0; i < GOMOKU_BOARD_SIZE; ++i) {
        int offset = i * GRID_STEP;
        display_line(GRID_X, GRID_Y + offset,
                     GRID_X + (GOMOKU_BOARD_SIZE - 1) * GRID_STEP,
                     GRID_Y + offset, DISPLAY_BROWN);
        display_line(GRID_X + offset, GRID_Y,
                     GRID_X + offset,
                     GRID_Y + (GOMOKU_BOARD_SIZE - 1) * GRID_STEP,
                     DISPLAY_BROWN);
    }
    static const uint8_t stars[] = {36, 40, 60, 80, 84};
    for (size_t i = 0; i < sizeof(stars) / sizeof(stars[0]); ++i) {
        int row = stars[i] / GOMOKU_BOARD_SIZE;
        int column = stars[i] % GOMOKU_BOARD_SIZE;
        display_fill_circle(GRID_X + column * GRID_STEP,
                            GRID_Y + row * GRID_STEP, 2, DISPLAY_BROWN);
    }

    for (uint8_t i = 0; i < GOMOKU_CELL_COUNT; ++i) {
        if (game->board.board[i] == GOMOKU_EMPTY) {
            continue;
        }
        bool winning = false;
        for (uint8_t line = 0; line < game->board.winning_count; ++line) {
            if (game->board.winning_cells[line] == i) {
                winning = true;
                break;
            }
        }
        draw_stone(GRID_X + (i % GOMOKU_BOARD_SIZE) * GRID_STEP,
                   GRID_Y + (i / GOMOKU_BOARD_SIZE) * GRID_STEP,
                   game->board.board[i], winning, now_ms);
    }

    if (game->last_move != UINT8_MAX && game->move_effect_ms > 0) {
        int x = GRID_X + (game->last_move % GOMOKU_BOARD_SIZE) * GRID_STEP;
        int y = GRID_Y + (game->last_move / GOMOKU_BOARD_SIZE) * GRID_STEP;
        display_circle(x, y, 9 + (int)(game->move_effect_ms / 90u),
                       game->last_actor == GOMOKU_PLAYER
                           ? DISPLAY_YELLOW : DISPLAY_MINT);
    }

    if (game->phase != GOMOKU_PHASE_COMPLETE) {
        int x = GRID_X + (game->cursor % GOMOKU_BOARD_SIZE) * GRID_STEP;
        int y = GRID_Y + (game->cursor / GOMOKU_BOARD_SIZE) * GRID_STEP;
        draw_cursor_marker(x, y, now_ms,
                           game->phase == GOMOKU_PHASE_PLAYER,
                           game->board.board[game->cursor] != GOMOKU_EMPTY);
    }

    draw_pet_avatar(218, 55, game, now_ms);
    display_text_center(218, 74, i18n_text(I18N_GOMOKU_PET),
                        DISPLAY_NAVY, 1);
    if (game->phase == GOMOKU_PHASE_DROPPING) {
        draw_dropping_pet(game->pet_target, game, now_ms);
    }
    display_text_center(120, 220, i18n_text(I18N_GOMOKU_HINT),
                        DISPLAY_NAVY, 1);

    if (game->paused) {
        display_round_rect(54, 94, 132, 40, 7, DISPLAY_NAVY);
        display_text_center(120, 106, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    }
    if (game->phase == GOMOKU_PHASE_COMPLETE) {
        const char *text =
            game->board.outcome == GOMOKU_PLAYER_WIN
                ? i18n_text(I18N_GOMOKU_WIN) :
            game->board.outcome == GOMOKU_PET_WIN
                ? i18n_text(I18N_GOMOKU_LOSE) :
                  i18n_text(I18N_GOMOKU_DRAW);
        uint16_t color = game->board.outcome == GOMOKU_PLAYER_WIN
                             ? DISPLAY_YELLOW : DISPLAY_WHITE;
        display_fill_rect(34, 84, 172, 84, DISPLAY_NAVY);
        display_text_center(120, 96, text, color, 1);
        display_text_center(120, 120, i18n_text(I18N_GAME_RETRY),
                            DISPLAY_MINT, 1);
        display_text_center(120, 143, i18n_text(I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t gomoku_game_result(const gomoku_game_t *game)
{
    if (game == NULL) {
        return (game_result_t){0};
    }
    int score = 350 + game->board.moves * 75;
    if (game->board.outcome == GOMOKU_PLAYER_WIN) {
        score += 850;
    } else if (game->board.outcome == GOMOKU_DRAW) {
        score += 450;
    } else if (game->board.outcome == GOMOKU_PET_WIN) {
        score += 600;
    }
    game_result_t result = {
        .score = score,
        .coins = score / 260,
        .happiness = game->board.outcome == GOMOKU_PET_WIN ? 160 :
                     game->board.outcome == GOMOKU_DRAW ? 125 :
                     game->board.outcome == GOMOKU_PLAYER_WIN ? 105 : 35,
        .energy = -42,
        .strength = 6,
        .health = 3,
        .victory = game->board.outcome == GOMOKU_PLAYER_WIN,
    };
    return result;
}
