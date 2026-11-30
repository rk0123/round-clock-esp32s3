#include "game_snack.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define SNACK_GAME_DURATION_MS 25000

static uint32_t snack_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static void spawn_item(snack_catch_game_t *game)
{
    for (int i = 0; i < SNACK_ITEM_COUNT; ++i) {
        snack_item_t *item = &game->items[i];
        if (item->active) {
            continue;
        }
        item->active = true;
        item->x = 20.0f + (float)(snack_random(&game->seed) % 200u);
        item->y = 36.0f;
        item->speed = 44.0f + (float)(snack_random(&game->seed) % 42u);
        uint32_t roll = snack_random(&game->seed) % 10u;
        item->kind = roll < 2u ? 2 : roll < 5u ? 1 : 0;
        return;
    }
}

void snack_catch_start(snack_catch_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (snack_catch_game_t){
        .player_x = 120.0f,
        .lives = 3,
        .best = best_score,
        .seed = 0x5AC00001u + best_score,
    };
    for (int i = 0; i < 5; ++i) {
        spawn_item(game);
        game->items[i].y -= i * 34.0f;
    }
}

static void complete_game(snack_catch_game_t *game)
{
    game->complete = true;
    game->victory = game->lives > 0 && game->caught >= 10;
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

void snack_catch_update(snack_catch_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->complete || game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    float dt = (float)elapsed_ms / 1000.0f;
    float move = 130.0f * dt;
    if (input_is_down(INPUT_KEY_LEFT)) {
        game->player_x -= move;
    }
    if (input_is_down(INPUT_KEY_RIGHT)) {
        game->player_x += move;
    }
    if (game->player_x < 22.0f) {
        game->player_x = 22.0f;
    } else if (game->player_x > DISPLAY_WIDTH - 22.0f) {
        game->player_x = DISPLAY_WIDTH - 22.0f;
    }

    game->spawn_ms += elapsed_ms;
    if (game->spawn_ms >= 620) {
        game->spawn_ms = 0;
        spawn_item(game);
    }

    for (int i = 0; i < SNACK_ITEM_COUNT; ++i) {
        snack_item_t *item = &game->items[i];
        if (!item->active) {
            continue;
        }
        item->y += item->speed * dt;
        if (item->y >= 187.0f && fabsf(item->x - game->player_x) < 24.0f) {
            item->active = false;
            if (item->kind == 1) {
                --game->lives;
                game->score = game->score > 120 ? game->score - 120 : 0;
                if (game->lives == 0) {
                    complete_game(game);
                }
            } else {
                ++game->caught;
                game->score += item->kind == 2 ? 300 : 100;
            }
        } else if (item->y > 218.0f) {
            item->active = false;
        }
    }

    if (game->elapsed_ms >= SNACK_GAME_DURATION_MS) {
        complete_game(game);
    }
}

bool snack_catch_handle_key(snack_catch_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (game->complete) {
            game->exit_requested = true;
        } else {
            game->paused = !game->paused;
        }
        return true;
    }
    if (key == INPUT_KEY_A && game->complete) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_LEFT || key == INPUT_KEY_RIGHT) {
        return true;
    }
    return false;
}

static void draw_snack_item(const snack_item_t *item, uint32_t now_ms)
{
    if (!item->active) {
        return;
    }
    int x = (int)item->x;
    int y = (int)item->y;
    if (item->kind == 1) {
        display_fill_circle(x, y, 8, DISPLAY_NAVY);
        display_line(x + 5, y - 5, x + 9, y - 10, DISPLAY_BROWN);
        display_fill_circle(x + 10 + ((now_ms / 90u) % 2u), y - 11, 2, DISPLAY_YELLOW);
    } else if (item->kind == 2) {
        display_line(x, y - 9, x + 4, y - 2, DISPLAY_YELLOW);
        display_line(x + 4, y - 2, x + 9, y - 1, DISPLAY_YELLOW);
        display_line(x + 9, y - 1, x + 4, y + 4, DISPLAY_YELLOW);
        display_line(x + 4, y + 4, x + 6, y + 10, DISPLAY_YELLOW);
        display_line(x + 6, y + 10, x, y + 6, DISPLAY_YELLOW);
        display_line(x, y + 6, x - 6, y + 10, DISPLAY_YELLOW);
    } else {
        display_fill_circle(x, y, 7, DISPLAY_CORAL);
        display_fill_rect(x, y - 9, 3, 4, DISPLAY_DARK_GREEN);
    }
}

void snack_catch_draw(const snack_catch_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(255, 222, 158));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_SNACK_CATCH), DISPLAY_YELLOW, 1);
    char info[40];
    snprintf(info, sizeof(info), "%s %lu  %s %u", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score, i18n_text(I18N_LIVES), game->lives);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    for (int i = 0; i < SNACK_ITEM_COUNT; ++i) {
        draw_snack_item(&game->items[i], now_ms);
    }
    int basket_x = (int)game->player_x;
    display_fill_rect(basket_x - 25, 188, 50, 8, DISPLAY_BROWN);
    display_fill_rect(basket_x - 20, 196, 40, 5, DISPLAY_BROWN);
    display_line(basket_x - 25, 188, basket_x, 207, DISPLAY_YELLOW);
    display_line(basket_x + 25, 188, basket_x, 207, DISPLAY_YELLOW);
    display_fill_rect(0, 211, DISPLAY_WIDTH, 29, DISPLAY_GREEN);
    display_text_center(120, 216,
                        i18n_language() == APP_LANGUAGE_ZH ? "左右移动，接住零食！"
                                                          : "<> MOVE  CATCH SNACKS!",
                        DISPLAY_WHITE, 1);

    int time_left = (SNACK_GAME_DURATION_MS - (int)game->elapsed_ms) / 1000;
    if (time_left < 0) {
        time_left = 0;
    }
    snprintf(info, sizeof(info), "%d", time_left);
    display_text_right(231, 40, info, DISPLAY_NAVY, 1);
    if (game->paused && !game->complete) {
        display_round_rect(46, 86, 148, 42, 7, DISPLAY_NAVY);
        display_text_center(120, 99, i18n_text(I18N_GAME_PAUSED), DISPLAY_YELLOW, 1);
    }
    if (game->complete) {
        display_fill_rect(28, 68, 184, 98, DISPLAY_NAVY);
        display_text_center(120, 81,
                            game->victory ? i18n_text(I18N_WIN) : i18n_text(I18N_LOSE),
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %lu", i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 104, info, DISPLAY_WHITE, 1);
        display_text_center(120, 127,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 148,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t snack_catch_result(const snack_catch_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = (int)(game->caught * 2u),
        .happiness = game->victory ? 140 : 35,
        .energy = -90,
        .strength = 5,
        .health = 3,
        .victory = game->victory,
    };
    return result;
}
