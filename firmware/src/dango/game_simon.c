#include "game_simon.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define SIMON_STEP_MS 850u
#define SIMON_LIT_MS  520u

static uint32_t simon_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static void start_sequence(simon_game_t *game)
{
    game->showing = true;
    game->shown = 0;
    game->input_index = 0;
    game->phase_timer_ms = 0;
}

void simon_game_start(simon_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (simon_game_t){
        .length = 3,
        .lives = 3,
        .best = best_score,
        .seed = 0x51A00001u + best_score,
    };
    for (int i = 0; i < SIMON_MAX_SEQUENCE; ++i) {
        game->sequence[i] = simon_random(&game->seed) % 4;
    }
    start_sequence(game);
}

void simon_game_update(simon_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->complete || game->exit_requested) {
        return;
    }
    if (!game->showing) {
        return;
    }
    game->phase_timer_ms += elapsed_ms;
    if (game->phase_timer_ms < SIMON_STEP_MS) {
        return;
    }
    game->phase_timer_ms = 0;
    ++game->shown;
    if (game->shown >= game->length) {
        game->showing = false;
    }
}

static int simon_lane(input_key_t key)
{
    switch (key) {
    case INPUT_KEY_B:
        return 0;
    case INPUT_KEY_A:
        return 1;
    case INPUT_KEY_LEFT:
        return 2;
    case INPUT_KEY_RIGHT:
        return 3;
    default:
        return -1;
    }
}

static void complete_simon(simon_game_t *game, bool victory)
{
    game->complete = true;
    game->victory = victory;
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

bool simon_game_handle_key(simon_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_MENU) {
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
    if (key == INPUT_KEY_B && game->complete) {
        game->exit_requested = true;
        return true;
    }
    if (game->complete) {
        return true;
    }
    int lane = simon_lane(key);
    if (lane < 0 || game->showing || game->paused) {
        return false;
    }
    if (lane != game->sequence[game->input_index]) {
        if (game->lives > 0) {
            --game->lives;
        }
        if (game->lives == 0) {
            complete_simon(game, false);
        } else {
            start_sequence(game);
        }
        return true;
    }
    ++game->input_index;
    if (game->input_index >= game->length) {
        game->score += (uint32_t)game->length * 150u;
        ++game->length;
        if (game->length > SIMON_MAX_SEQUENCE) {
            complete_simon(game, true);
        } else {
            start_sequence(game);
        }
    }
    return true;
}

static uint16_t lane_color(uint8_t lane, bool lit)
{
    static const uint16_t colors[] = { DISPLAY_CORAL, DISPLAY_YELLOW, DISPLAY_GREEN, DISPLAY_BLUE };
    return lit ? DISPLAY_WHITE : colors[lane % 4];
}

void simon_game_draw(const simon_game_t *game, uint32_t now_ms)
{
    (void)now_ms;
    display_clear(DISPLAY_RGB565(45, 43, 78));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    /* 本地改动：同 memory，顶栏标签缩短（序列/生命 -> 序/命）。 */
    display_text(8, 7, "记序", DISPLAY_YELLOW, 1);
    char info[32];
    snprintf(info, sizeof(info), "序%u 命%u", game->length, game->lives);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    uint8_t lit_lane = 255;
    if (game->showing && game->shown < game->length &&
        game->phase_timer_ms < SIMON_LIT_MS) {
        lit_lane = game->sequence[game->shown];
    }
    static const int xs[4] = {16, 124, 16, 124};
    static const int ys[4] = {48, 48, 154, 154};
    for (int lane = 0; lane < 4; ++lane) {
        bool lit = lane == lit_lane;
        display_round_rect(xs[lane], ys[lane], 100, 96, 10,
                           lane_color(lane, lit));
        display_text_center(xs[lane] + 50, ys[lane] + 37,
                            lane == 0 ? "B" : lane == 1 ? "A" :
                            lane == 2 ? "<" : ">",
                            lit ? DISPLAY_CORAL : DISPLAY_WHITE, 1);
    }
    /* 本地改动：上游把操作提示放在 y=222，可四块面板正好占到 250，
       提示会压在两块色板上（本机是触摸，本来也没有 A/B 键）。
       这块屏上提示没地方放，删掉；操作含义由色块上的 B/A/</> 标签自带。 */
    if (game->paused) {
        display_round_rect(47, 86, 146, 42, 7, DISPLAY_NAVY);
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
        display_text_center(120, 127, i18n_text(I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 148, i18n_text(I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t simon_game_result(const simon_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = (int)game->score / 200u,
        .happiness = game->victory ? 170 : 40,
        .energy = -65,
        .strength = 8,
        .health = 4,
        .victory = game->victory,
    };
    return result;
}
