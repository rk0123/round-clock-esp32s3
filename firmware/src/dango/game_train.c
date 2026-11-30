#include "game_train.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define TRAIN_VICTORY_SCORE 2100u

static float frandom(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return (float)((*state >> 8) & 0xFFFFu) / 65535.0f;
}

static void next_round(train_game_t *game)
{
    uint32_t seed = game->elapsed_ms ^ (uint32_t)(game->round * 977u) ^ 0x51A7u;
    game->marker = 0.0f;
    game->marker_speed = 0.72f + (float)game->round * 0.12f;
    game->target_center = 0.22f + frandom(&seed) * 0.56f;
    game->target_width = 0.20f - (float)game->round * 0.025f;
    game->waiting_for_next = false;
    game->wait_ms = 0;
}

void train_game_start(train_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (train_game_t){
        .best = best_score,
        .target_width = 0.2f,
    };
    next_round(game);
}

void train_game_update(train_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->waiting_for_next) {
        game->wait_ms += elapsed_ms;
        if (game->wait_ms >= 750) {
            ++game->round;
            if (game->round >= 3) {
                game->complete = true;
                if (game->total_score > game->best) {
                    game->best = game->total_score;
                    game->new_best = true;
                }
            } else {
                next_round(game);
            }
        }
        return;
    }

    float dt = (float)elapsed_ms / 1000.0f;
    game->marker += game->marker_speed * dt;
    if (game->marker > 1.0f) {
        game->marker = 2.0f - game->marker;
        game->marker_speed = -game->marker_speed;
    } else if (game->marker < 0.0f) {
        game->marker = -game->marker;
        game->marker_speed = -game->marker_speed;
    }
}

static uint32_t score_marker(const train_game_t *game)
{
    float distance = fabsf(game->marker - game->target_center);
    float half_width = game->target_width * 0.5f;
    if (distance > half_width) {
        float outside = distance - half_width;
        int score = 500 - (int)(outside * 950.0f);
        return score < 50 ? 50u : (uint32_t)score;
    }
    float accuracy = 1.0f - distance / (half_width + 0.001f);
    return 650u + (uint32_t)(accuracy * 350.0f);
}

bool train_game_handle_key(train_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
        if (game->complete) {
            game->exit_requested = true;
            return true;
        }
        if (!game->waiting_for_next) {
            uint32_t score = score_marker(game);
            game->round_score[game->round] = score;
            game->total_score += score;
            if (score >= 900) {
                ++game->perfect_rounds;
            }
            game->waiting_for_next = true;
            game->wait_ms = 0;
            return true;
        }
    }
    return false;
}

static void draw_dumbbell(int x, int y, uint16_t color)
{
    display_fill_rect(x - 18, y - 4, 36, 8, DISPLAY_LIGHT_GRAY);
    display_fill_rect(x - 24, y - 12, 9, 24, DISPLAY_NAVY);
    display_fill_rect(x + 15, y - 12, 9, 24, DISPLAY_NAVY);
    display_fill_rect(x - 20, y - 7, 4, 14, color);
    display_fill_rect(x + 17, y - 7, 4, 14, color);
}

void train_game_draw(const train_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(255, 224, 159));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_TRAINING), DISPLAY_YELLOW, 1);
    char progress[24];
    snprintf(progress, sizeof(progress), "%s %u/3", i18n_text(I18N_ROUND),
             game->round >= 3 ? 3u : game->round + 1u);
    display_text_right(232, 7, progress, DISPLAY_WHITE, 1);

    draw_dumbbell(57, 66 + (int)(sinf(now_ms / 170.0f) * 3.0f), DISPLAY_ORANGE);
    draw_dumbbell(183, 66 - (int)(sinf(now_ms / 170.0f) * 3.0f), DISPLAY_CORAL);

    display_round_rect(20, 103, 200, 42, 8, DISPLAY_NAVY);
    display_fill_rect(25, 108, 190, 32, DISPLAY_LIGHT_GRAY);
    int target_x = 25 + (int)((game->target_center - game->target_width * 0.5f) * 190.0f);
    int target_w = (int)(game->target_width * 190.0f);
    display_fill_rect(target_x, 108, target_w, 32, DISPLAY_GREEN);
    display_fill_rect(target_x + target_w / 2 - 2, 108, 4, 32, DISPLAY_YELLOW);
    int marker_x = 25 + (int)(game->marker * 190.0f);
    display_fill_rect(marker_x - 2, 104, 5, 40, DISPLAY_CORAL);

    if (game->waiting_for_next && game->round < 3) {
        uint32_t score = game->round_score[game->round];
        display_text_center(120, 156,
                            score >= 900 ? i18n_text(I18N_PERFECT) :
                            score >= 650 ? i18n_text(I18N_GOOD) :
                                           i18n_text(I18N_MISS),
                            DISPLAY_DARK_GREEN, 1);
    } else if (!game->complete) {
        display_text_center(120, 156,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_JUMP_COMPACT
                                          : I18N_GAME_JUMP),
                            DISPLAY_NAVY, 1);
    }

    char score[32];
    snprintf(score, sizeof(score), "%s %lu", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->total_score);
    display_text_center(120, 178, score, DISPLAY_NAVY, 1);

    if (game->complete) {
        display_fill_rect(34, 145, 172, 65, DISPLAY_NAVY);
        bool victory = game->total_score >= TRAIN_VICTORY_SCORE;
        display_text_center(120, 156,
                            i18n_text(victory ? I18N_WIN : I18N_LOSE),
                            victory ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        display_text_center(120, 176, score, DISPLAY_WHITE, 1);
        display_text_center(120, 196,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(APP_COMPACT_INPUT
                                                           ? I18N_GAME_RETRY_COMPACT
                                                           : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
    }
    display_text_center(120, 222,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_GAME_EXIT_COMPACT
                                      : I18N_GAME_EXIT),
                        DISPLAY_NAVY, 1);
}

game_result_t train_game_result(const train_game_t *game)
{
    int score = (int)game->total_score;
    game_result_t result = {
        .score = score,
        .coins = score / 90,
        .happiness = 45 + game->perfect_rounds * 20,
        .energy = -150,
        .strength = score / 14,
        .health = 15,
        .victory = score >= TRAIN_VICTORY_SCORE,
    };
    return result;
}
