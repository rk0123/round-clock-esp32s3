#include "game_dino.h"

#include <math.h>
#include <stddef.h>

#include "display.h"
#include "i18n.h"

#define DINO_GROUND_Y   186
#define DINO_PLAYER_X   42
#define DINO_GRAVITY    430.0f
#define DINO_JUMP_SPEED 205.0f

static uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void reset_obstacle(dino_game_t *game)
{
    game->obstacle_x = DISPLAY_WIDTH + 24.0f;
    game->obstacle_kind = next_random(&game->rng) % 2u;
}

static void reset_collectible(dino_game_t *game)
{
    game->collectible_x = DISPLAY_WIDTH + 80.0f + (float)(next_random(&game->rng) % 100u);
    game->collectible_y = 35.0f + (float)(next_random(&game->rng) % 45u);
}

void dino_game_start(dino_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (dino_game_t){
        .obstacle_speed = 78.0f,
        .cloud_x = 210.0f,
        .best = best_score,
        .rng = 0xC0FFEEu + (uint32_t)(best_score * 17u),
        .lives = 1,
    };
    reset_obstacle(game);
    reset_collectible(game);
}

static void finish_if_better(dino_game_t *game)
{
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

void dino_game_update(dino_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->exit_requested) {
        return;
    }
    float dt = (float)elapsed_ms / 1000.0f;
    game->animation_ms += elapsed_ms;

    if (game->game_over) {
        return;
    }

    if (game->jumping || game->player_y > 0.0f) {
        game->player_y += game->player_vy * dt;
        game->player_vy -= DINO_GRAVITY * dt;
        if (game->player_y <= 0.0f) {
            game->player_y = 0.0f;
            game->player_vy = 0.0f;
            game->jumping = false;
        }
    }

    game->obstacle_x -= game->obstacle_speed * dt;
    game->cloud_x -= 12.0f * dt;
    if (game->cloud_x < -40.0f) {
        game->cloud_x = DISPLAY_WIDTH + 30.0f;
    }
    if (game->obstacle_x < -30.0f) {
        game->distance++;
        game->score += 10u;
        game->obstacle_speed = 78.0f + (float)(game->distance % 40u) * 2.2f;
        reset_obstacle(game);
    }

    game->collectible_x -= game->obstacle_speed * dt;
    if (game->collectible_x < -20.0f) {
        reset_collectible(game);
    }

    float player_left = DINO_PLAYER_X - 12.0f;
    float player_right = DINO_PLAYER_X + 12.0f;
    float player_bottom = DINO_GROUND_Y - game->player_y;
    float player_top = player_bottom - 28.0f;
    float obstacle_left = game->obstacle_x - 8.0f;
    float obstacle_right = game->obstacle_x + 8.0f;
    float obstacle_top = DINO_GROUND_Y - (game->obstacle_kind == 0 ? 27.0f : 18.0f);
    if (player_right > obstacle_left && player_left < obstacle_right &&
        player_bottom > obstacle_top) {
        game->game_over = true;
        game->lives = 0;
        finish_if_better(game);
        return;
    }

    if (game->collectible_x > player_left && game->collectible_x < player_right &&
        game->collectible_y > player_top && game->collectible_y < player_bottom) {
        game->score += 25u;
        reset_collectible(game);
    }
}

bool dino_game_handle_key(dino_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        finish_if_better(game);
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (!game->game_over) {
            game->paused = !game->paused;
        }
        return true;
    }
    if ((key == INPUT_KEY_A || key == INPUT_KEY_UP) && !game->paused) {
        if (game->game_over) {
            uint32_t best = game->best;
            dino_game_start(game, best);
        } else if (!game->jumping) {
            game->jumping = true;
            game->player_vy = DINO_JUMP_SPEED;
        }
        return true;
    }
    return false;
}

static void draw_dino(int x, int ground_y, int lift, uint32_t animation_ms, bool dead)
{
    int y = ground_y - lift;
    int bounce = (animation_ms / 120u) % 2u == 0 ? 0 : 1;
    display_fill_circle(x, y - 16 - bounce, 15, DISPLAY_PINK);
    display_fill_rect(x - 13, y - 22 - bounce, 6, 11, DISPLAY_CORAL);
    display_fill_rect(x + 7, y - 22 - bounce, 6, 11, DISPLAY_CORAL);
    display_fill_circle(x + 5, y - 18 - bounce, 4, DISPLAY_WHITE);
    display_fill_circle(x + 7, y - 18 - bounce, 2, DISPLAY_NAVY);
    display_fill_circle(x - 6, y - 12 - bounce, 2, DISPLAY_CORAL);
    display_fill_rect(x - 9, y - 6 - bounce, 5, 6, DISPLAY_CORAL);
    display_fill_rect(x + 4, y - 6 - bounce, 5, 6, DISPLAY_CORAL);
    if (!dead) {
        display_fill_rect(x + 4, y - 20 - bounce, 2, 2, DISPLAY_WHITE);
    } else {
        display_line(x + 2, y - 21 - bounce, x + 9, y - 15 - bounce, DISPLAY_BLACK);
        display_line(x + 9, y - 21 - bounce, x + 2, y - 15 - bounce, DISPLAY_BLACK);
    }
    display_fill_rect(x - 2, y - 15 - bounce, 3, 2, DISPLAY_NAVY);
}

static void draw_cactus(int x, int kind)
{
    if (kind == 0) {
        display_fill_rect(x - 4, DINO_GROUND_Y - 26, 8, 26, DISPLAY_DARK_GREEN);
        display_fill_rect(x - 10, DINO_GROUND_Y - 19, 7, 5, DISPLAY_GREEN);
        display_fill_rect(x - 11, DINO_GROUND_Y - 24, 5, 8, DISPLAY_GREEN);
        display_fill_rect(x + 9, DINO_GROUND_Y - 15, 7, 5, DISPLAY_GREEN);
    } else {
        display_fill_rect(x - 7, DINO_GROUND_Y - 16, 14, 16, DISPLAY_DARK_GREEN);
        display_fill_rect(x - 3, DINO_GROUND_Y - 22, 6, 6, DISPLAY_GREEN);
        display_fill_rect(x + 3, DINO_GROUND_Y - 12, 6, 4, DISPLAY_GREEN);
    }
}

void dino_game_draw(const dino_game_t *game, uint32_t now_ms)
{
    (void)now_ms;
    display_clear(DISPLAY_SKY);
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_DINO_DASH), DISPLAY_YELLOW, 1);
    char score[24];
    snprintf(score, sizeof(score), "%s %lu", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score);
    display_text_right(232, 6, score, DISPLAY_WHITE, 1);

    display_fill_circle(201, 49, 13, DISPLAY_YELLOW);
    display_fill_rect((int)game->cloud_x, 47, 20, 6, DISPLAY_WHITE);
    display_fill_rect((int)game->cloud_x + 5, 42, 10, 10, DISPLAY_WHITE);
    display_fill_rect(0, DINO_GROUND_Y, DISPLAY_WIDTH, DISPLAY_HEIGHT - DINO_GROUND_Y,
                      DISPLAY_YELLOW);
    display_fill_rect(0, DINO_GROUND_Y, DISPLAY_WIDTH, 3, DISPLAY_ORANGE);

    draw_cactus((int)game->obstacle_x, game->obstacle_kind);
    display_fill_circle((int)game->collectible_x, (int)game->collectible_y, 6, DISPLAY_PINK);
    display_fill_circle((int)game->collectible_x, (int)game->collectible_y, 3, DISPLAY_YELLOW);
    draw_dino(DINO_PLAYER_X, DINO_GROUND_Y, (int)game->player_y, game->animation_ms,
              game->game_over);

    if (game->paused) {
        display_fill_rect(45, 84, 150, 42, DISPLAY_NAVY);
        display_text_center(120, 98, i18n_text(I18N_GAME_PAUSED), DISPLAY_YELLOW, 1);
    }
    if (game->game_over) {
        display_fill_rect(35, 70, 170, 76, DISPLAY_NAVY);
        display_text_center(120, 82, i18n_text(I18N_GAME_OVER), DISPLAY_CORAL, 1);
        display_text_center(120, 105,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(APP_COMPACT_INPUT
                                                           ? I18N_GAME_RETRY_COMPACT
                                                           : I18N_GAME_RETRY),
                            DISPLAY_YELLOW, 1);
        display_text_center(120, 124,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_WHITE, 1);
    } else {
        display_text_center(120, 211,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_JUMP_COMPACT
                                          : I18N_GAME_JUMP),
                            DISPLAY_NAVY, 1);
        display_text_center(120, 226,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_NAVY, 1);
    }
}

game_result_t dino_game_result(const dino_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = (int)(game->score / 25u + game->distance / 8u),
        .happiness = 80,
        .energy = -120,
        .strength = game->distance / 2u > 40u ? 40 : (int)(game->distance / 2u),
        .health = 5,
        .victory = !game->game_over,
    };
    return result;
}
