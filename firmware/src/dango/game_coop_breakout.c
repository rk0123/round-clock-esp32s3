#include "game_coop_breakout.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "audio.h"
#include "display.h"
#include "i18n.h"

#define COOP_BREAKOUT_FIELD_LEFT       8.0f
#define COOP_BREAKOUT_FIELD_RIGHT      232.0f
#define COOP_BREAKOUT_FIELD_TOP        42.0f
#define COOP_BREAKOUT_FIELD_BOTTOM     214.0f
#define COOP_BREAKOUT_PADDLE_HALF      23.0f
#define COOP_BREAKOUT_PADDLE_Y_PLAYER0 210.0f
#define COOP_BREAKOUT_PADDLE_Y_PLAYER1 46.0f
#define COOP_BREAKOUT_PADDLE_HEIGHT    5.0f
#define COOP_BREAKOUT_BALL_RADIUS      3.5f
#define COOP_BREAKOUT_PADDLE_SPEED     135.0f
#define COOP_BREAKOUT_BALL_SPEED       66.0f
#define COOP_BREAKOUT_MAX_BALL_SPEED   90.0f
#define COOP_BREAKOUT_SPEED_PER_RALLY  0.24f
#define COOP_BREAKOUT_PLAYER_NONE      0xFFu

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    return value > maximum ? maximum : value;
}

static uint32_t next_random(coop_breakout_game_t *game)
{
    uint32_t value = game->rng;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->rng = value;
    return value;
}

static int16_t clamp_i16_float(float value)
{
    if (value < (float)INT16_MIN) {
        return INT16_MIN;
    }
    if (value > (float)INT16_MAX) {
        return INT16_MAX;
    }
    return (int16_t)lroundf(value);
}

static float paddle_y(const coop_breakout_game_t *game, uint8_t player)
{
    (void)game;
    return player == 0
               ? COOP_BREAKOUT_PADDLE_Y_PLAYER0
               : COOP_BREAKOUT_PADDLE_Y_PLAYER1;
}

static float render_y(const coop_breakout_game_t *game, float world_y)
{
    return game->local_player == 0
               ? world_y
               : COOP_BREAKOUT_FIELD_TOP + COOP_BREAKOUT_FIELD_BOTTOM -
                     world_y;
}

static float paddle_min_x(void)
{
    return COOP_BREAKOUT_FIELD_LEFT + COOP_BREAKOUT_PADDLE_HALF;
}

static float paddle_max_x(void)
{
    return COOP_BREAKOUT_FIELD_RIGHT - COOP_BREAKOUT_PADDLE_HALF;
}

static void reset_ball(coop_breakout_game_t *game)
{
    game->ball_x = 120.0f;
    game->ball_y = 172.0f;
    game->ball_vx = 0.0f;
    game->ball_vy = 0.0f;
    game->phase = COOP_BREAKOUT_PHASE_SERVE;
}

static void launch_ball(coop_breakout_game_t *game)
{
    float horizontal = (next_random(game) & 1u) != 0 ? 18.0f : -18.0f;
    game->ball_vx = horizontal;
    game->ball_vy = -COOP_BREAKOUT_BALL_SPEED;
    game->phase = COOP_BREAKOUT_PHASE_RUNNING;
    game->feedback_ms = 220u;
    audio_play(AUDIO_FX_PINBALL_LAUNCH);
}

static void finish_game(coop_breakout_game_t *game, bool victory)
{
    if (game->complete) {
        return;
    }
    game->complete = true;
    game->victory = victory;
    game->phase = COOP_BREAKOUT_PHASE_COMPLETE;
    if (victory) {
        game->score += game->lives * 250u;
        audio_play(AUDIO_FX_WIN);
    } else {
        audio_play(AUDIO_FX_LOSE);
    }
}

static void apply_rally_ball_speed(coop_breakout_game_t *game)
{
    float speed = hypotf(game->ball_vx, game->ball_vy);
    if (speed <= 0.0f) {
        return;
    }
    float target = COOP_BREAKOUT_BALL_SPEED +
                   (float)game->combo * COOP_BREAKOUT_SPEED_PER_RALLY;
    target = clamp_float(target, COOP_BREAKOUT_BALL_SPEED,
                         COOP_BREAKOUT_MAX_BALL_SPEED);
    float scale = target / speed;
    game->ball_vx *= scale;
    game->ball_vy *= scale;
}

static void lose_life(coop_breakout_game_t *game)
{
    if (game->lives > 0) {
        --game->lives;
    }
    game->combo = 0;
    game->last_hitter = COOP_BREAKOUT_PLAYER_NONE;
    audio_play(AUDIO_FX_PINBALL_DRAIN);
    if (game->lives == 0) {
        finish_game(game, false);
    } else {
        reset_ball(game);
    }
}

static void register_paddle_hit(coop_breakout_game_t *game, uint8_t player)
{
    if (game->last_hitter != COOP_BREAKOUT_PLAYER_NONE &&
        game->last_hitter != player) {
        if (game->combo < UINT16_MAX) {
            ++game->combo;
        }
    } else {
        game->combo = 1;
    }
    game->last_hitter = player;
    game->score += 20u + game->combo * 5u;
    apply_rally_ball_speed(game);
    game->feedback_ms = 160u;
    audio_play(AUDIO_FX_PINBALL_BUMPER);
    if (game->combo >= COOP_BREAKOUT_RALLY_TARGET) {
        finish_game(game, true);
    }
}

static void update_authority_ball(coop_breakout_game_t *game, float dt)
{
    float previous_y = game->ball_y;
    game->ball_x += game->ball_vx * dt;
    game->ball_y += game->ball_vy * dt;

    if (game->ball_x - COOP_BREAKOUT_BALL_RADIUS <
        COOP_BREAKOUT_FIELD_LEFT) {
        game->ball_x =
            COOP_BREAKOUT_FIELD_LEFT + COOP_BREAKOUT_BALL_RADIUS;
        game->ball_vx = fabsf(game->ball_vx);
    } else if (game->ball_x + COOP_BREAKOUT_BALL_RADIUS >
               COOP_BREAKOUT_FIELD_RIGHT) {
        game->ball_x =
            COOP_BREAKOUT_FIELD_RIGHT - COOP_BREAKOUT_BALL_RADIUS;
        game->ball_vx = -fabsf(game->ball_vx);
    }

    float player0_contact =
        COOP_BREAKOUT_PADDLE_Y_PLAYER0 -
        COOP_BREAKOUT_PADDLE_HEIGHT * 0.5f;
    if (game->ball_vy > 0.0f &&
        previous_y + COOP_BREAKOUT_BALL_RADIUS <= player0_contact &&
        game->ball_y + COOP_BREAKOUT_BALL_RADIUS >= player0_contact &&
        fabsf(game->ball_x - game->paddle_x[0]) <=
            COOP_BREAKOUT_PADDLE_HALF + COOP_BREAKOUT_BALL_RADIUS) {
        float offset =
            (game->ball_x - game->paddle_x[0]) /
            COOP_BREAKOUT_PADDLE_HALF;
        game->ball_y =
            player0_contact - COOP_BREAKOUT_BALL_RADIUS;
        game->ball_vy = -fabsf(game->ball_vy);
        game->ball_vx = clamp_float(game->ball_vx + offset * 24.0f,
                                    -46.0f, 46.0f);
        register_paddle_hit(game, 0);
    } else if (game->ball_y - COOP_BREAKOUT_BALL_RADIUS >
               COOP_BREAKOUT_FIELD_BOTTOM) {
        lose_life(game);
        return;
    }

    float player1_contact =
        COOP_BREAKOUT_PADDLE_Y_PLAYER1 +
        COOP_BREAKOUT_PADDLE_HEIGHT * 0.5f;
    if (game->ball_vy < 0.0f &&
        previous_y - COOP_BREAKOUT_BALL_RADIUS >= player1_contact &&
        game->ball_y - COOP_BREAKOUT_BALL_RADIUS <= player1_contact &&
        fabsf(game->ball_x - game->paddle_x[1]) <=
            COOP_BREAKOUT_PADDLE_HALF + COOP_BREAKOUT_BALL_RADIUS) {
        float offset =
            (game->ball_x - game->paddle_x[1]) /
            COOP_BREAKOUT_PADDLE_HALF;
        game->ball_y =
            player1_contact + COOP_BREAKOUT_BALL_RADIUS;
        game->ball_vy = fabsf(game->ball_vy);
        game->ball_vx = clamp_float(game->ball_vx + offset * 24.0f,
                                    -46.0f, 46.0f);
        register_paddle_hit(game, 1);
    } else if (game->ball_y + COOP_BREAKOUT_BALL_RADIUS <
               COOP_BREAKOUT_FIELD_TOP) {
        lose_life(game);
        return;
    }

    apply_rally_ball_speed(game);
}

void coop_breakout_game_start(coop_breakout_game_t *game, uint32_t seed,
                              uint8_t local_player, bool authority)
{
    if (game == NULL) {
        return;
    }
    local_player = local_player == 0 ? 0u : 1u;
    *game = (coop_breakout_game_t){
        .paddle_x = {120.0f, 120.0f},
        .rng = seed != 0 ? seed : 1u,
        .local_player = local_player,
        .lives = 3,
        .phase = COOP_BREAKOUT_PHASE_SERVE,
        .last_hitter = COOP_BREAKOUT_PLAYER_NONE,
        .authority = authority,
    };
    reset_ball(game);
}

void coop_breakout_set_remote_paddle(coop_breakout_game_t *game, float x)
{
    if (game == NULL) {
        return;
    }
    uint8_t remote = game->local_player == 0 ? 1u : 0u;
    game->paddle_x[remote] = clamp_float(x, paddle_min_x(), paddle_max_x());
}

void coop_breakout_set_remote_input(coop_breakout_game_t *game, uint8_t input)
{
    if (game != NULL) {
        game->remote_input = input;
    }
}

void coop_breakout_game_update(coop_breakout_game_t *game,
                               uint32_t elapsed_ms, uint8_t input)
{
    if (game == NULL || game->exit_requested || game->complete) {
        return;
    }
    float dt = clamp_float((float)elapsed_ms / 1000.0f, 0.0f, 0.05f);
    if (game->feedback_ms > elapsed_ms) {
        game->feedback_ms -= elapsed_ms;
    } else {
        game->feedback_ms = 0;
    }

    float move = 0.0f;
    if ((input & COOP_BREAKOUT_INPUT_LEFT) != 0) {
        move -= 1.0f;
    }
    if ((input & COOP_BREAKOUT_INPUT_RIGHT) != 0) {
        move += 1.0f;
    }
    game->paddle_x[game->local_player] = clamp_float(
        game->paddle_x[game->local_player] +
            move * COOP_BREAKOUT_PADDLE_SPEED * dt,
        paddle_min_x(), paddle_max_x());

    if (game->phase == COOP_BREAKOUT_PHASE_SERVE) {
        if (game->authority &&
            ((input | game->remote_input) &
             COOP_BREAKOUT_INPUT_ACTION) != 0) {
            launch_ball(game);
        }
        return;
    }
    if (game->phase != COOP_BREAKOUT_PHASE_RUNNING) {
        return;
    }
    if (game->authority) {
        update_authority_ball(game, dt);
    } else {
        game->ball_x += game->ball_vx * dt;
        game->ball_y += game->ball_vy * dt;
    }
}

static bool snapshot_valid(const coop_breakout_game_t *game,
                           const coop_breakout_snapshot_t *snapshot)
{
    if (game == NULL || snapshot == NULL ||
        snapshot->phase > COOP_BREAKOUT_PHASE_COMPLETE ||
        snapshot->lives > 3 ||
        (snapshot->flags & (uint8_t)~COOP_BREAKOUT_FLAG_VICTORY) != 0) {
        return false;
    }
    for (uint8_t i = 0; i < 2; ++i) {
        if (snapshot->paddle_x[i] < (int16_t)paddle_min_x() ||
            snapshot->paddle_x[i] > (int16_t)paddle_max_x()) {
            return false;
        }
    }
    return true;
}

bool coop_breakout_export_snapshot(const coop_breakout_game_t *game,
                                   coop_breakout_snapshot_t *snapshot)
{
    if (game == NULL || snapshot == NULL) {
        return false;
    }
    *snapshot = (coop_breakout_snapshot_t){
        .score = game->score,
        .paddle_x = {
            clamp_i16_float(game->paddle_x[0]),
            clamp_i16_float(game->paddle_x[1]),
        },
        .ball_x = clamp_i16_float(game->ball_x),
        .ball_y = clamp_i16_float(game->ball_y),
        .ball_vx = clamp_i16_float(game->ball_vx),
        .ball_vy = clamp_i16_float(game->ball_vy),
        .combo = game->combo,
        .phase = game->phase,
        .lives = game->lives,
        .flags = game->victory ? COOP_BREAKOUT_FLAG_VICTORY : 0,
    };
    return true;
}

bool coop_breakout_apply_snapshot(coop_breakout_game_t *game,
                                  const coop_breakout_snapshot_t *snapshot)
{
    if (!snapshot_valid(game, snapshot)) {
        return false;
    }
    uint8_t remote = game->local_player == 0 ? 1u : 0u;
    game->paddle_x[remote] = snapshot->paddle_x[remote];
    game->ball_x = snapshot->ball_x;
    game->ball_y = snapshot->ball_y;
    game->ball_vx = snapshot->ball_vx;
    game->ball_vy = snapshot->ball_vy;
    game->score = snapshot->score;
    game->combo = snapshot->combo;
    game->lives = snapshot->lives;
    game->phase = snapshot->phase;
    game->complete = snapshot->phase == COOP_BREAKOUT_PHASE_COMPLETE;
    game->victory =
        (snapshot->flags & COOP_BREAKOUT_FLAG_VICTORY) != 0;
    return true;
}

bool coop_breakout_game_handle_key(coop_breakout_game_t *game,
                                   input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    return false;
}

static void draw_paddle(const coop_breakout_game_t *game, uint8_t player,
                        bool local, uint32_t now_ms)
{
    float world_x = game->paddle_x[player];
    float world_y = paddle_y(game, player);
    int x = (int)lroundf(world_x);
    int y = (int)lroundf(render_y(game, world_y));
    uint16_t color = local ? DISPLAY_MINT : DISPLAY_CORAL;
    if (game->feedback_ms > 0 && local &&
        (now_ms / 80u) % 2u == 0) {
        color = DISPLAY_WHITE;
    }
    display_fill_rect(x - 25, y - 3, 50, 7, DISPLAY_BLACK);
    display_fill_rect(x - 23, y - 2, 46, 5, color);
    display_fill_rect(x - 17, y - 1, 34, 2, DISPLAY_WHITE);
}

void coop_breakout_game_draw(const coop_breakout_game_t *game,
                             uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    char text[40];
    display_clear(DISPLAY_BLACK);
    display_fill_rect(0, 0, DISPLAY_WIDTH, 39, DISPLAY_NAVY);
    display_text(6, 2, i18n_text(I18N_BREAKOUT_TITLE),
                 DISPLAY_YELLOW, 1);
    snprintf(text, sizeof(text), "%s %lu", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score);
    display_text_right(233, 2, text, DISPLAY_WHITE, 1);

    display_fill_rect(0, 39, DISPLAY_WIDTH, DISPLAY_HEIGHT - 39,
                      DISPLAY_RGB565(22, 32, 58));
    display_fill_rect(4, 42, 3, 172, DISPLAY_BLUE);
    display_fill_rect(233, 42, 3, 172, DISPLAY_BLUE);
    for (int x = 24; x < 220; x += 20) {
        display_fill_rect(x, 127, 9, 2, DISPLAY_BLUE);
    }
    display_circle(120, 128, 18, DISPLAY_RGB565(48, 71, 115));

    draw_paddle(game, 0, game->local_player == 0, now_ms);
    draw_paddle(game, 1, game->local_player == 1, now_ms);

    int ball_x = (int)lroundf(game->ball_x);
    int ball_y = (int)lroundf(render_y(game, game->ball_y));
    display_fill_circle(ball_x + 1, ball_y + 2, 4, DISPLAY_BLACK);
    display_fill_circle(ball_x, ball_y, 4, DISPLAY_WHITE);
    display_fill_circle(ball_x - 1, ball_y - 1, 1, DISPLAY_SKY);

    snprintf(text, sizeof(text), "%s %u",
             i18n_text(I18N_BREAKOUT_LIVES), game->lives);
    display_text(8, 20, text, DISPLAY_CORAL, 1);
    snprintf(text, sizeof(text), "%s %u/%u",
             i18n_text(I18N_BREAKOUT_COMBO), game->combo,
             COOP_BREAKOUT_RALLY_TARGET);
    display_text_right(232, 20, text, DISPLAY_YELLOW, 1);

    if (game->phase == COOP_BREAKOUT_PHASE_SERVE) {
        display_round_rect(57, 113, 126, 38, 6, DISPLAY_NAVY);
        display_rect(59, 115, 122, 34, DISPLAY_MINT);
        display_text_center(120, 126,
                            i18n_text(I18N_BREAKOUT_SERVE),
                            DISPLAY_WHITE, 1);
    } else if (game->complete) {
        display_round_rect(40, 89, 160, 67, 7, DISPLAY_NAVY);
        display_rect(42, 91, 156, 63,
                     game->victory ? DISPLAY_MINT : DISPLAY_CORAL);
        display_text_center(
            120, 103,
            i18n_text(game->victory ? I18N_BREAKOUT_WIN
                                    : I18N_BREAKOUT_LOSE),
            game->victory ? DISPLAY_MINT : DISPLAY_CORAL, 1);
        snprintf(text, sizeof(text), "%s %lu",
                 i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 124, text, DISPLAY_WHITE, 1);
        display_text_center(120, 159,
                            i18n_text(I18N_BREAKOUT_FINISH_HINT),
                            DISPLAY_YELLOW, 1);
    }

    display_text_center(120, 230,
                        i18n_text(I18N_BREAKOUT_HINT_COMPACT),
                        DISPLAY_LIGHT_GRAY, 1);
}

game_result_t coop_breakout_game_result(const coop_breakout_game_t *game)
{
    if (game == NULL) {
        return (game_result_t){0};
    }
    uint32_t score = game->score;
    int result_score =
        score > (uint32_t)INT_MAX ? INT_MAX : (int)score;
    return (game_result_t){
        .score = result_score,
        .coins = (int)(score / 350u),
        .happiness = 72 + (int)fminf((float)score / 300.0f, 96.0f),
        .energy = -150,
        .strength = 18 + (int)fminf((float)game->combo * 2.0f, 42.0f),
        .health = 5,
        .victory = game->victory,
    };
}
