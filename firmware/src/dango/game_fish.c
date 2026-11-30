#include "game_fish.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define FISH_BAR_X       32
#define FISH_BAR_Y       154
#define FISH_BAR_WIDTH   176
#define FISH_CENTER      0.5f
#define FISH_GOOD_ZONE   0.16f
#define FISH_PERFECT_ZONE 0.07f

static float fish_random(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (float)((*seed >> 8) & 0xFFFFu) / 65535.0f;
}

static void next_fish(fish_game_t *game)
{
    game->fish_position = 0.32f + fish_random(&game->seed) * 0.36f;
    game->marker_speed =
        0.42f + fish_random(&game->seed) * 0.18f +
        (float)game->round * 0.025f;
    game->marker_direction = fish_random(&game->seed) > 0.5f ? 1 : -1;
    game->marker_position = game->marker_direction > 0 ? 0.06f : 0.94f;
}

void fish_game_start(fish_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (fish_game_t){
        .best = best_score,
        .seed = 0xF15A0001u + best_score,
    };
    next_fish(game);
}

void fish_game_update(fish_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->complete ||
        game->exit_requested) {
        return;
    }
    if (game->waiting) {
        game->wait_ms += elapsed_ms;
        if (game->wait_ms >= 750) {
            game->waiting = false;
            game->wait_ms = 0;
            ++game->round;
            if (game->round >= FISH_CAST_COUNT) {
                game->complete = true;
                if (game->score > game->best) {
                    game->best = game->score;
                    game->new_best = true;
                }
            } else {
                next_fish(game);
            }
        }
        return;
    }

    game->marker_position += game->marker_speed * game->marker_direction *
                             (float)elapsed_ms / 1000.0f;
    if (game->marker_position < 0.04f) {
        game->marker_position = 0.04f;
        game->marker_direction = 1;
    } else if (game->marker_position > 0.96f) {
        game->marker_position = 0.96f;
        game->marker_direction = -1;
    }
}

bool fish_game_handle_key(fish_game_t *game, input_key_t key)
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
    if (game->complete) {
        if (key == INPUT_KEY_A) {
            game->exit_requested = true;
        }
        return true;
    }
    if (key != INPUT_KEY_A || game->paused || game->waiting) {
        return false;
    }

    float distance = fabsf(game->marker_position - FISH_CENTER);
    game->last_catch = distance <= FISH_GOOD_ZONE;
    if (distance <= FISH_PERFECT_ZONE) {
        game->score += 1000u;
        ++game->catches;
        ++game->perfect_catches;
    } else if (distance <= FISH_GOOD_ZONE) {
        game->score += 550u;
        ++game->catches;
    }
    game->waiting = true;
    game->wait_ms = 0;
    return true;
}

static void draw_fish(int x, int y, uint16_t color)
{
    display_fill_circle(x, y, 8, color);
    display_fill_rect(x - 9, y - 3, 9, 7, color);
    display_line(x + 7, y, x + 13, y - 5, color);
    display_line(x + 7, y, x + 13, y + 5, color);
    display_fill_circle(x - 3, y - 2, 1, DISPLAY_NAVY);
}

void fish_game_draw(const fish_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(109, 211, 255));
    display_fill_circle(204, 51, 14, DISPLAY_YELLOW);
    display_fill_rect(0, 91, DISPLAY_WIDTH, 149, DISPLAY_BLUE);
    display_fill_rect(0, 91, DISPLAY_WIDTH, 3, DISPLAY_WHITE);
    for (int i = 0; i < 8; ++i) {
        int x = (i * 43 + (int)(now_ms / 90u)) % 240;
        int y = 104 + (i * 17) % 96;
        display_line(x, y, x + 12, y, DISPLAY_RGB565(150, 226, 255));
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_FISHING), DISPLAY_YELLOW, 1);
    char score[28];
    uint8_t shown_round =
        game->round < FISH_CAST_COUNT ? game->round + 1u : FISH_CAST_COUNT;
    snprintf(score, sizeof(score), "%s %lu  %u/%u", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score, shown_round, FISH_CAST_COUNT);
    display_text_right(232, 6, score, DISPLAY_WHITE, 1);

    int fish_x = 32 + (int)(game->fish_position * 176.0f);
    draw_fish(fish_x, 119, DISPLAY_YELLOW);

    display_round_rect(FISH_BAR_X - 7, FISH_BAR_Y - 5, FISH_BAR_WIDTH + 14,
                       24, 7, DISPLAY_NAVY);
    display_fill_rect(FISH_BAR_X, FISH_BAR_Y, FISH_BAR_WIDTH, 14,
                      DISPLAY_RGB565(40, 111, 178));
    int good_left =
        FISH_BAR_X + (int)((FISH_CENTER - FISH_GOOD_ZONE) * FISH_BAR_WIDTH);
    int good_width = (int)(FISH_GOOD_ZONE * 2.0f * FISH_BAR_WIDTH);
    display_fill_rect(good_left, FISH_BAR_Y, good_width, 14, DISPLAY_GREEN);
    int perfect_left =
        FISH_BAR_X + (int)((FISH_CENTER - FISH_PERFECT_ZONE) * FISH_BAR_WIDTH);
    int perfect_width = (int)(FISH_PERFECT_ZONE * 2.0f * FISH_BAR_WIDTH);
    display_fill_rect(perfect_left, FISH_BAR_Y, perfect_width, 14,
                      DISPLAY_YELLOW);
    int marker_x =
        FISH_BAR_X + (int)(game->marker_position * FISH_BAR_WIDTH);
    display_fill_rect(marker_x - 2, FISH_BAR_Y - 5, 5, 24, DISPLAY_WHITE);
    display_fill_rect(marker_x - 1, FISH_BAR_Y - 4, 3, 22, DISPLAY_CORAL);

    for (int i = 0; i < FISH_CAST_COUNT; ++i) {
        display_fill_circle(157 + i * 14, 45, 4,
                            i < game->round ? DISPLAY_GREEN : DISPLAY_WHITE);
    }
    if (game->paused && !game->complete) {
        display_round_rect(55, 82, 130, 38, 7, DISPLAY_NAVY);
        display_text_center(120, 94, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    } else if (game->waiting) {
        display_text_center(120, 181,
                            game->last_catch ? i18n_text(I18N_CATCH)
                                             : i18n_text(I18N_MISS),
                            game->last_catch ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
    } else if (!game->complete) {
        display_text_center(120, 181,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_FISH_TIMING_HINT_COMPACT
                                          : I18N_FISH_TIMING_HINT),
                            DISPLAY_WHITE, 1);
    }
    if (game->complete) {
        display_fill_rect(27, 72, 186, 94, DISPLAY_NAVY);
        display_text_center(120, 82, i18n_text(I18N_CATCH), DISPLAY_YELLOW, 1);
        snprintf(score, sizeof(score), "%s %lu", i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 106, score, DISPLAY_WHITE, 1);
        display_text_center(120, 130,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(APP_COMPACT_INPUT
                                                           ? I18N_GAME_RETRY_COMPACT
                                                           : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 150,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
    display_text_center(120, 218,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_GAME_EXIT_COMPACT
                                      : I18N_GAME_EXIT),
                        DISPLAY_WHITE, 1);
}

game_result_t fish_game_result(const fish_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = (int)(game->score / 220u),
        .happiness = 70 + game->perfect_catches * 35,
        .energy = -80,
        .strength = 0,
        .health = 10,
        .victory = game->catches >= 3,
    };
    return result;
}
