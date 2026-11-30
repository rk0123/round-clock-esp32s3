#include "game_pinball.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "audio.h"
#include "display.h"
#include "esp_random.h"
#include "i18n.h"

#define PINBALL_LEFT_WALL          18.0f
#define PINBALL_RIGHT_WALL         222.0f
#define PINBALL_TOP_WALL           35.0f
#define PINBALL_DRAIN_Y            233.0f
#define PINBALL_BALL_RADIUS        4.0f
#define PINBALL_GRAVITY            72.0f
#define PINBALL_MAX_SPEED          235.0f
#define PINBALL_LAUNCH_X           211.0f
#define PINBALL_LAUNCH_Y           215.0f
#define PINBALL_LAUNCH_MAX_MS      1200u
#define PINBALL_NEXT_BALL_MS       1400u
#define PINBALL_BUMPER_SFX_MS      70u
#define PINBALL_PI                 3.14159265f

static const float s_bumper_x[PINBALL_BUMPER_COUNT] = {
    120.0f, 74.0f, 166.0f, 88.0f, 152.0f,
};
static const float s_bumper_y[PINBALL_BUMPER_COUNT] = {
    88.0f, 112.0f, 112.0f, 151.0f, 151.0f,
};
static const float s_bumper_radius[PINBALL_BUMPER_COUNT] = {
    10.0f, 9.0f, 9.0f, 8.0f, 8.0f,
};

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    return value > maximum ? maximum : value;
}

static uint32_t pinball_random(pinball_game_t *game)
{
    uint32_t value = game->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = value;
    return value;
}

static float target_x(uint8_t index)
{
    return 82.0f + (float)(index % PINBALL_TARGET_COUNT) * 38.0f;
}

static void rotate_trail(pinball_game_t *game)
{
    for (int i = PINBALL_TRAIL_COUNT - 1; i > 0; --i) {
        game->trail_x[i] = game->trail_x[i - 1];
        game->trail_y[i] = game->trail_y[i - 1];
    }
    game->trail_x[0] = game->ball_x;
    game->trail_y[0] = game->ball_y;
}

static void start_ball(pinball_game_t *game)
{
    game->phase = PINBALL_PHASE_READY;
    game->ball_x = PINBALL_LAUNCH_X;
    game->ball_y = PINBALL_LAUNCH_Y;
    game->ball_vx = 0.0f;
    game->ball_vy = 0.0f;
    game->launch_charge_ms = 0;
    game->ball_wait_ms = 0;
    game->targets_mask = 0;
    game->target_reset_ms = 0;
    game->launch_was_down = false;
    game->launch_entered_playfield = false;
    game->left_flipper_up = false;
    game->right_flipper_up = false;
    for (int i = 0; i < PINBALL_TRAIL_COUNT; ++i) {
        game->trail_x[i] = game->ball_x;
        game->trail_y[i] = game->ball_y;
    }
}

void pinball_game_start(pinball_game_t *game)
{
    if (game == NULL) {
        return;
    }
    *game = (pinball_game_t){
        .random_state = esp_random() | 1u,
        .balls_remaining = 3,
        .multiplier = 1,
    };
    for (int i = 0; i < PINBALL_BUMPER_COUNT; ++i) {
        game->bumpers[i] = (pinball_bumper_t){
            .x = s_bumper_x[i],
            .y = s_bumper_y[i],
            .radius = s_bumper_radius[i],
        };
    }
    start_ball(game);
}

static void launch_ball(pinball_game_t *game)
{
    float power = clamp_float(
        (float)game->launch_charge_ms / PINBALL_LAUNCH_MAX_MS,
        0.0f, 1.0f);
    game->phase = PINBALL_PHASE_PLAYING;
    game->ball_x = PINBALL_LAUNCH_X;
    game->ball_y = PINBALL_LAUNCH_Y;
    game->ball_vx = ((float)(pinball_random(game) % 9u) - 4.0f) * 1.5f;
    game->ball_vy = -(128.0f + power * 86.0f);
    game->launch_charge_ms = 0;
    game->launch_was_down = false;
    game->launch_entered_playfield = false;
    game->score += 50u * game->multiplier;
    rotate_trail(game);
    audio_play(AUDIO_FX_PINBALL_LAUNCH);
}

static void drain_ball(pinball_game_t *game)
{
    audio_play(AUDIO_FX_PINBALL_DRAIN);
    if (game->balls_remaining > 0) {
        --game->balls_remaining;
    }
    if (game->balls_remaining == 0) {
        game->phase = PINBALL_PHASE_GAME_OVER;
        game->game_over = true;
        game->left_flipper_up = false;
        game->right_flipper_up = false;
        return;
    }
    game->phase = PINBALL_PHASE_BALL_WAIT;
    game->ball_wait_ms = PINBALL_NEXT_BALL_MS;
    game->ball_vx = 0.0f;
    game->ball_vy = 0.0f;
}

static void limit_ball_speed(pinball_game_t *game)
{
    float speed_sq = game->ball_vx * game->ball_vx +
                     game->ball_vy * game->ball_vy;
    if (speed_sq <= PINBALL_MAX_SPEED * PINBALL_MAX_SPEED) {
        return;
    }
    float scale = PINBALL_MAX_SPEED / sqrtf(speed_sq);
    game->ball_vx *= scale;
    game->ball_vy *= scale;
}

static bool bounce_from_circle(pinball_game_t *game, float x, float y,
                               float radius, float boost)
{
    float dx = game->ball_x - x;
    float dy = game->ball_y - y;
    float distance_sq = dx * dx + dy * dy;
    float minimum = radius + PINBALL_BALL_RADIUS;
    if (distance_sq >= minimum * minimum) {
        return false;
    }
    float distance = sqrtf(distance_sq);
    float nx = distance > 0.001f ? dx / distance : 0.0f;
    float ny = distance > 0.001f ? dy / distance : -1.0f;
    game->ball_x = x + nx * (minimum + 0.5f);
    game->ball_y = y + ny * (minimum + 0.5f);
    float dot = game->ball_vx * nx + game->ball_vy * ny;
    if (dot < 0.0f) {
        game->ball_vx -= 1.8f * dot * nx;
        game->ball_vy -= 1.8f * dot * ny;
    }
    game->ball_vx += nx * boost;
    game->ball_vy += ny * boost;
    limit_ball_speed(game);
    return true;
}

static bool bounce_from_guide(pinball_game_t *game, float x1, float y1,
                              float x2, float y2)
{
    float vx = x2 - x1;
    float vy = y2 - y1;
    float length_sq = vx * vx + vy * vy;
    float t = length_sq > 0.0f
                  ? ((game->ball_x - x1) * vx +
                     (game->ball_y - y1) * vy) / length_sq
                  : 0.0f;
    t = clamp_float(t, 0.0f, 1.0f);
    float closest_x = x1 + vx * t;
    float closest_y = y1 + vy * t;
    float dx = game->ball_x - closest_x;
    float dy = game->ball_y - closest_y;
    float radius = PINBALL_BALL_RADIUS + 2.0f;
    float distance_sq = dx * dx + dy * dy;
    if (distance_sq >= radius * radius) {
        return false;
    }
    float distance = sqrtf(distance_sq);
    float nx = distance > 0.001f ? dx / distance : 0.0f;
    float ny = distance > 0.001f ? dy / distance : -1.0f;
    game->ball_x = closest_x + nx * (radius + 0.4f);
    game->ball_y = closest_y + ny * (radius + 0.4f);
    float dot = game->ball_vx * nx + game->ball_vy * ny;
    if (dot < 0.0f) {
        game->ball_vx -= 1.45f * dot * nx;
        game->ball_vy -= 1.45f * dot * ny;
    }
    game->ball_vx += nx * 16.0f;
    game->ball_vy += ny * 16.0f;
    limit_ball_speed(game);
    return true;
}

static void flipper_points(bool right, bool up, float *x1, float *y1,
                           float *x2, float *y2)
{
    float pivot_x = right ? 170.0f : 70.0f;
    float pivot_y = 207.0f;
    float angle = right
                      ? (up ? PINBALL_PI + 0.72f : PINBALL_PI - 0.28f)
                      : (up ? -0.72f : 0.28f);
    *x1 = pivot_x;
    *y1 = pivot_y;
    *x2 = pivot_x + cosf(angle) * 38.0f;
    *y2 = pivot_y + sinf(angle) * 38.0f;
}

static float point_segment_distance_sq(float point_x, float point_y,
                                       float x1, float y1,
                                       float x2, float y2)
{
    float vx = x2 - x1;
    float vy = y2 - y1;
    float length_sq = vx * vx + vy * vy;
    float t = length_sq > 0.0f
                  ? ((point_x - x1) * vx + (point_y - y1) * vy) /
                        length_sq
                  : 0.0f;
    t = clamp_float(t, 0.0f, 1.0f);
    float dx = point_x - (x1 + vx * t);
    float dy = point_y - (y1 + vy * t);
    return dx * dx + dy * dy;
}

static bool flipper_sweep_hits(const pinball_game_t *game, bool right,
                               bool was_up, bool now_up)
{
    float old_x1;
    float old_y1;
    float old_x2;
    float old_y2;
    float new_x1;
    float new_y1;
    float new_x2;
    float new_y2;
    flipper_points(right, was_up, &old_x1, &old_y1, &old_x2, &old_y2);
    flipper_points(right, now_up, &new_x1, &new_y1, &new_x2, &new_y2);
    float contact_radius = PINBALL_BALL_RADIUS + 7.0f;
    float limit_sq = contact_radius * contact_radius;
    float old_distance = point_segment_distance_sq(
        game->ball_x, game->ball_y, old_x1, old_y1, old_x2, old_y2);
    float new_distance = point_segment_distance_sq(
        game->ball_x, game->ball_y, new_x1, new_y1, new_x2, new_y2);
    return old_distance <= limit_sq || new_distance <= limit_sq;
}

static void bounce_from_flipper(pinball_game_t *game, float x1, float y1,
                                float x2, float y2, bool up)
{
    float vx = x2 - x1;
    float vy = y2 - y1;
    float length_sq = vx * vx + vy * vy;
    float t = length_sq > 0.0f
                  ? ((game->ball_x - x1) * vx +
                     (game->ball_y - y1) * vy) / length_sq
                  : 0.0f;
    t = clamp_float(t, 0.0f, 1.0f);
    float closest_x = x1 + vx * t;
    float closest_y = y1 + vy * t;
    float dx = game->ball_x - closest_x;
    float dy = game->ball_y - closest_y;
    float radius = PINBALL_BALL_RADIUS + 3.0f;
    float distance_sq = dx * dx + dy * dy;
    if (distance_sq >= radius * radius) {
        return;
    }
    float distance = sqrtf(distance_sq);
    float nx = distance > 0.001f ? dx / distance : 0.0f;
    float ny = distance > 0.001f ? dy / distance : -1.0f;
    game->ball_x = closest_x + nx * (radius + 0.4f);
    game->ball_y = closest_y + ny * (radius + 0.4f);
    float dot = game->ball_vx * nx + game->ball_vy * ny;
    if (dot < 0.0f) {
        game->ball_vx -= 1.3f * dot * nx;
        game->ball_vy -= 1.3f * dot * ny;
    }
    if (up) {
        game->ball_vy -= 125.0f;
        game->ball_vx += x1 < 120.0f ? 34.0f : -34.0f;
    }
    limit_ball_speed(game);
}

static void update_targets(pinball_game_t *game)
{
    if (game->target_reset_ms > 0) {
        return;
    }
    for (uint8_t i = 0; i < PINBALL_TARGET_COUNT; ++i) {
        uint16_t bit = (uint16_t)(1u << i);
        if ((game->targets_mask & bit) != 0) {
            continue;
        }
        float dx = game->ball_x - target_x(i);
        float dy = game->ball_y - 56.0f;
        if (dx * dx + dy * dy > 12.0f * 12.0f) {
            continue;
        }
        game->targets_mask |= bit;
        game->ball_y = 68.0f;
        game->ball_vy = fabsf(game->ball_vy) * 0.55f + 18.0f;
        game->score += 300u * game->multiplier;
        audio_play(AUDIO_FX_PINBALL_TARGET);
        if (game->targets_mask ==
            (uint16_t)((1u << PINBALL_TARGET_COUNT) - 1u)) {
            game->score += 1800u * game->multiplier;
            ++game->banks_completed;
            if (game->multiplier < 5) {
                ++game->multiplier;
            }
            game->target_reset_ms = 1100;
        }
        break;
    }
}

static void update_bumpers(pinball_game_t *game)
{
    for (int i = 0; i < PINBALL_BUMPER_COUNT; ++i) {
        pinball_bumper_t *bumper = &game->bumpers[i];
        if (!bounce_from_circle(game, bumper->x, bumper->y,
                                bumper->radius, 40.0f)) {
            continue;
        }
        bumper->flash_ms = 180;
        game->score += 150u * game->multiplier;
        if (game->bumper_sound_cooldown_ms == 0) {
            audio_play(AUDIO_FX_PINBALL_BUMPER);
            game->bumper_sound_cooldown_ms = PINBALL_BUMPER_SFX_MS;
        }
    }
}

static void update_slingshots(pinball_game_t *game)
{
    if (bounce_from_circle(game, 54.0f, 164.0f, 9.0f, 65.0f)) {
        game->ball_vx += 22.0f;
        game->score += 75u * game->multiplier;
        if (game->bumper_sound_cooldown_ms == 0) {
            audio_play(AUDIO_FX_PINBALL_BUMPER);
            game->bumper_sound_cooldown_ms = PINBALL_BUMPER_SFX_MS;
        }
    }
    if (bounce_from_circle(game, 186.0f, 164.0f, 9.0f, 65.0f)) {
        game->ball_vx -= 22.0f;
        game->score += 75u * game->multiplier;
        if (game->bumper_sound_cooldown_ms == 0) {
            audio_play(AUDIO_FX_PINBALL_BUMPER);
            game->bumper_sound_cooldown_ms = PINBALL_BUMPER_SFX_MS;
        }
    }
}

static bool physics_step(pinball_game_t *game, float dt)
{
    game->ball_vy += PINBALL_GRAVITY * dt;
    game->ball_vx *= 0.9985f;
    game->ball_vy *= 0.999f;

    /* Curve the launch lane into the playfield without teleporting the ball. */
    if (game->ball_y < 108.0f && game->ball_y > 68.0f &&
        game->ball_x > 184.0f && game->ball_vy < 0.0f) {
        float curve_vx = -fabsf(game->ball_vy) * 0.95f;
        if (game->ball_vx > curve_vx) {
            game->ball_vx = curve_vx;
        }
    }

    game->ball_x += game->ball_vx * dt;
    game->ball_y += game->ball_vy * dt;

    if (game->ball_x - PINBALL_BALL_RADIUS < PINBALL_LEFT_WALL) {
        game->ball_x = PINBALL_LEFT_WALL + PINBALL_BALL_RADIUS;
        game->ball_vx = fabsf(game->ball_vx) * 0.82f;
    } else if (game->ball_x + PINBALL_BALL_RADIUS > PINBALL_RIGHT_WALL) {
        game->ball_x = PINBALL_RIGHT_WALL - PINBALL_BALL_RADIUS;
        game->ball_vx = -fabsf(game->ball_vx) * 0.82f;
    }
    if (game->ball_y - PINBALL_BALL_RADIUS < PINBALL_TOP_WALL) {
        game->ball_y = PINBALL_TOP_WALL + PINBALL_BALL_RADIUS;
        game->ball_vy = fabsf(game->ball_vy) * 0.75f;
    }

    if (game->ball_x < 184.0f && game->ball_y < 120.0f) {
        game->launch_entered_playfield = true;
    }

    /* A one-way gate keeps a live ball from falling back into the launch lane. */
    if (game->launch_entered_playfield &&
        game->ball_x > 190.0f &&
        game->ball_y >= 102.0f && game->ball_y <= 116.0f &&
        game->ball_vy > 0.0f) {
        game->ball_y = 101.0f;
        game->ball_vy = -fabsf(game->ball_vy) * 0.65f;
        game->ball_vx -= 36.0f;
        limit_ball_speed(game);
    }

    /* The side separator is solid once the ball is live on the main playfield. */
    if (game->launch_entered_playfield &&
        game->ball_x < 197.0f &&
        game->ball_x + PINBALL_BALL_RADIUS > 197.0f &&
        game->ball_y >= 108.0f && game->ball_y <= 220.0f &&
        game->ball_vx > 0.0f) {
        game->ball_x = 197.0f - PINBALL_BALL_RADIUS;
        game->ball_vx = -fabsf(game->ball_vx) * 0.82f;
    }

    update_bumpers(game);
    update_slingshots(game);
    update_targets(game);
    bounce_from_guide(game, 22.0f, 170.0f, 64.0f, 203.0f);
    /* Keep the right guide inside the table so the launcher lane stays clear. */
    bounce_from_guide(game, 198.0f, 170.0f, 176.0f, 203.0f);

    float left_x1;
    float left_y1;
    float left_x2;
    float left_y2;
    float right_x1;
    float right_y1;
    float right_x2;
    float right_y2;
    flipper_points(false, game->left_flipper_up, &left_x1, &left_y1,
                   &left_x2, &left_y2);
    flipper_points(true, game->right_flipper_up, &right_x1, &right_y1,
                   &right_x2, &right_y2);
    bounce_from_flipper(game, left_x1, left_y1, left_x2, left_y2,
                        game->left_flipper_up);
    bounce_from_flipper(game, right_x1, right_y1, right_x2, right_y2,
                        game->right_flipper_up);
    limit_ball_speed(game);

    /* A weak launch returns to the plunger instead of draining through the lane. */
    if (game->ball_x > 197.0f && game->ball_y > 224.0f &&
        game->ball_vy > 0.0f) {
        game->ball_x = PINBALL_LAUNCH_X;
        game->ball_y = PINBALL_LAUNCH_Y;
        game->ball_vx = 0.0f;
        game->ball_vy = 0.0f;
        game->launch_charge_ms = 0;
        game->launch_was_down = false;
        game->launch_entered_playfield = false;
        game->phase = PINBALL_PHASE_READY;
        rotate_trail(game);
        return true;
    }

    if (game->ball_y > PINBALL_DRAIN_Y) {
        drain_ball(game);
        return true;
    }
    return false;
}

void pinball_game_update(pinball_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->game_over ||
        game->exit_requested || game->phase == PINBALL_PHASE_GAME_OVER) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->bumper_sound_cooldown_ms > elapsed_ms) {
        game->bumper_sound_cooldown_ms -= elapsed_ms;
    } else {
        game->bumper_sound_cooldown_ms = 0;
    }
    for (int i = 0; i < PINBALL_BUMPER_COUNT; ++i) {
        uint16_t flash = game->bumpers[i].flash_ms;
        game->bumpers[i].flash_ms =
            flash > elapsed_ms ? (uint16_t)(flash - elapsed_ms) : 0;
    }
    if (game->target_reset_ms > elapsed_ms) {
        game->target_reset_ms = (uint16_t)(game->target_reset_ms - elapsed_ms);
    } else if (game->target_reset_ms > 0) {
        game->target_reset_ms = 0;
        game->targets_mask = 0;
    }

    bool a_down = input_is_down(INPUT_KEY_A);
    bool left_was_up = game->left_flipper_up;
    bool right_was_up = game->right_flipper_up;
    bool left_active =
        input_is_down(INPUT_KEY_LEFT) || a_down ||
        game->left_flip_requested;
    bool right_active =
        input_is_down(INPUT_KEY_RIGHT) || a_down ||
        game->right_flip_requested;
    bool left_rising = left_active && !left_was_up;
    bool right_rising = right_active && !right_was_up;
    game->left_flipper_up = left_active;
    game->right_flipper_up = right_active;
    game->left_flip_requested = false;
    game->right_flip_requested = false;

    if (game->phase == PINBALL_PHASE_BALL_WAIT) {
        if (game->ball_wait_ms > elapsed_ms) {
            game->ball_wait_ms -= elapsed_ms;
        } else {
            start_ball(game);
        }
        return;
    }
    if (game->phase == PINBALL_PHASE_READY) {
        if (a_down) {
            game->launch_was_down = true;
            game->launch_charge_ms =
                game->launch_charge_ms + elapsed_ms >
                        PINBALL_LAUNCH_MAX_MS
                    ? PINBALL_LAUNCH_MAX_MS
                    : game->launch_charge_ms + elapsed_ms;
        } else if (game->launch_was_down) {
            launch_ball(game);
        }
        return;
    }

    if (left_rising &&
        flipper_sweep_hits(game, false, left_was_up,
                           game->left_flipper_up)) {
        game->ball_vy = -fmaxf(132.0f, fabsf(game->ball_vy) * 0.7f + 86.0f);
        game->ball_vx += 36.0f;
    }
    if (right_rising &&
        flipper_sweep_hits(game, true, right_was_up,
                           game->right_flipper_up)) {
        game->ball_vy = -fmaxf(132.0f, fabsf(game->ball_vy) * 0.7f + 86.0f);
        game->ball_vx -= 36.0f;
    }

    rotate_trail(game);
    uint32_t steps = (elapsed_ms + 9u) / 10u;
    if (steps == 0) {
        steps = 1;
    } else if (steps > 6) {
        steps = 6;
    }
    float dt = ((float)elapsed_ms / 1000.0f) / (float)steps;
    for (uint32_t i = 0; i < steps; ++i) {
        if (physics_step(game, dt)) {
            break;
        }
    }
}

bool pinball_game_handle_key(pinball_game_t *game, input_key_t key)
{
    if (game == NULL || game->game_over || game->exit_requested) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        game->paused = !game->paused;
        return true;
    }
    if (game->paused) {
        return false;
    }
    if (key == INPUT_KEY_A && game->phase == PINBALL_PHASE_READY) {
        game->launch_was_down = true;
        game->left_flip_requested = true;
        game->right_flip_requested = true;
        if (game->launch_charge_ms < 120u) {
            game->launch_charge_ms = 120u;
        }
        return true;
    }
    if (key == INPUT_KEY_A) {
        game->left_flip_requested = true;
        game->right_flip_requested = true;
        return game->phase == PINBALL_PHASE_PLAYING;
    }
    if (key == INPUT_KEY_LEFT) {
        game->left_flip_requested = true;
        return game->phase == PINBALL_PHASE_PLAYING;
    }
    if (key == INPUT_KEY_RIGHT) {
        game->right_flip_requested = true;
        return game->phase == PINBALL_PHASE_PLAYING;
    }
    return false;
}

static void draw_playfield(uint32_t now_ms)
{
    display_clear(DISPLAY_BLACK);
    for (int y = 30; y < 240; y += 4) {
        uint8_t amount = (uint8_t)(18 + (y - 30) / 2);
        display_fill_rect(0, y, DISPLAY_WIDTH, 4,
                          display_blend(DISPLAY_NAVY,
                                        DISPLAY_RGB565(69, 51, 126),
                                        amount));
    }
    display_round_rect(8, 30, 224, 207, 14, DISPLAY_PURPLE);
    display_round_rect(12, 33, 216, 201, 12, DISPLAY_RGB565(21, 30, 66));
    display_fill_rect(18, 38, 3, 190, DISPLAY_BLUE);
    display_fill_rect(219, 38, 3, 190, DISPLAY_BLUE);
    display_fill_rect(18, 35, 204, 3, DISPLAY_PURPLE);

    display_round_rect(199, 84, 22, 140, 7, DISPLAY_RGB565(37, 43, 77));
    display_fill_rect(201, 88, 18, 132, DISPLAY_RGB565(14, 20, 42));
    display_fill_rect(197, 94, 3, 124, DISPLAY_SKY);
    display_line(211, 108, 206, 97, DISPLAY_SKY);
    display_line(206, 97, 199, 87, DISPLAY_SKY);
    display_line(199, 87, 190, 80, DISPLAY_SKY);
    display_line(190, 80, 181, 76, DISPLAY_SKY);
    display_fill_rect(198, 103, 22, 3, DISPLAY_YELLOW);
    display_line(22, 170, 64, 203, DISPLAY_SKY);
    display_line(198, 170, 176, 203, DISPLAY_SKY);

    for (int i = 0; i < PINBALL_TARGET_COUNT; ++i) {
        display_fill_circle((int)target_x((uint8_t)i), 56, 8, DISPLAY_GRAY);
        display_fill_circle((int)target_x((uint8_t)i), 56, 5, DISPLAY_YELLOW);
    }

    display_fill_circle(54, 164, 12, DISPLAY_ORANGE);
    display_fill_circle(186, 164, 12, DISPLAY_ORANGE);
    display_line(44, 177, 64, 153, DISPLAY_YELLOW);
    display_line(176, 153, 196, 177, DISPLAY_YELLOW);

    int pulse = (int)((now_ms / 180u) & 1u);
    display_fill_circle(120, 225, 24 + pulse, DISPLAY_RGB565(43, 34, 73));
    display_fill_circle(120, 225, 20, DISPLAY_BLACK);
}

static void draw_bumpers(const pinball_game_t *game)
{
    for (int i = 0; i < PINBALL_BUMPER_COUNT; ++i) {
        const pinball_bumper_t *bumper = &game->bumpers[i];
        int x = (int)bumper->x;
        int y = (int)bumper->y;
        int radius = (int)bumper->radius;
        uint16_t outer = bumper->flash_ms > 0
                             ? DISPLAY_WHITE : DISPLAY_CORAL;
        uint16_t inner = bumper->flash_ms > 0
                             ? DISPLAY_YELLOW : DISPLAY_PINK;
        display_fill_circle(x + 2, y + 3, radius + 2,
                            DISPLAY_RGB565(16, 17, 35));
        display_fill_circle(x, y, radius + 2, outer);
        display_fill_circle(x, y, radius - 1, inner);
        display_fill_circle(x - 3, y - 4, 3, DISPLAY_WHITE);
        display_circle(x, y, radius / 2, DISPLAY_YELLOW);
    }
}

static void draw_targets(const pinball_game_t *game)
{
    for (uint8_t i = 0; i < PINBALL_TARGET_COUNT; ++i) {
        bool down = (game->targets_mask & (1u << i)) != 0;
        int x = (int)target_x(i);
        display_round_rect(x - 8, 49, 16, 13, 4,
                           down ? DISPLAY_GRAY : DISPLAY_MINT);
        display_fill_rect(x - 5, 53, 10, 5,
                          down ? DISPLAY_NAVY : DISPLAY_WHITE);
    }
}

static void draw_thick_line(int x1, int y1, int x2, int y2,
                            uint16_t color)
{
    for (int offset = -2; offset <= 2; ++offset) {
        display_line(x1, y1 + offset, x2, y2 + offset, color);
    }
}

static void draw_flippers(const pinball_game_t *game)
{
    float x1;
    float y1;
    float x2;
    float y2;
    flipper_points(false, game->left_flipper_up, &x1, &y1, &x2, &y2);
    draw_thick_line((int)x1, (int)y1, (int)x2, (int)y2, DISPLAY_SKY);
    flipper_points(true, game->right_flipper_up, &x1, &y1, &x2, &y2);
    draw_thick_line((int)x1, (int)y1, (int)x2, (int)y2, DISPLAY_SKY);
    display_fill_circle(70, 207, 4, DISPLAY_WHITE);
    display_fill_circle(170, 207, 4, DISPLAY_WHITE);
}

static void draw_launcher(const pinball_game_t *game)
{
    uint32_t charge = game->launch_charge_ms;
    int lift = (int)(charge * 18u / PINBALL_LAUNCH_MAX_MS);
    display_fill_rect(207, 205 - lift, 8, 13,
                      charge > 0 ? DISPLAY_YELLOW : DISPLAY_CORAL);
    display_line(211, 218 - lift, 211, 229, DISPLAY_WHITE);
    if (game->phase == PINBALL_PHASE_READY) {
        display_round_rect(44, 135, 152, 58, 7,
                           DISPLAY_RGB565(27, 34, 62));
        display_text_center(120, 145,
                            i18n_text(I18N_PINBALL_READY),
                            DISPLAY_YELLOW, 1);
        display_text_center(120, 164,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_PINBALL_LAUNCH_COMPACT
                                          : I18N_PINBALL_LAUNCH),
                            DISPLAY_WHITE, 1);
        int width = (int)(charge * 100u / PINBALL_LAUNCH_MAX_MS);
        display_round_rect(80, 181, 80, 7, 3, DISPLAY_NAVY);
        display_fill_rect(82, 183, width * 76u / 100u, 3,
                          charge > 800u ? DISPLAY_CORAL : DISPLAY_MINT);
    }
}

static void draw_ball(const pinball_game_t *game)
{
    if (game->phase == PINBALL_PHASE_BALL_WAIT ||
        game->phase == PINBALL_PHASE_GAME_OVER) {
        return;
    }
    for (int i = PINBALL_TRAIL_COUNT - 1; i >= 1; --i) {
        int radius = i > 2 ? 1 : 2;
        display_fill_circle((int)game->trail_x[i],
                            (int)game->trail_y[i], radius,
                            i > 2 ? DISPLAY_PURPLE : DISPLAY_SKY);
    }
    display_fill_circle((int)game->ball_x + 1,
                        (int)game->ball_y + 2, 4,
                        DISPLAY_RGB565(20, 21, 38));
    display_fill_circle((int)game->ball_x, (int)game->ball_y, 4,
                        DISPLAY_WHITE);
    display_fill_circle((int)game->ball_x - 1,
                        (int)game->ball_y - 1, 1, DISPLAY_SKY);
}

static void draw_hud(const pinball_game_t *game)
{
    char text[32];
    display_fill_rect(0, 0, DISPLAY_WIDTH, 29, DISPLAY_NAVY);
    display_text(7, 6, i18n_text(I18N_PINBALL), DISPLAY_YELLOW, 1);
    snprintf(text, sizeof(text), "%lu", (unsigned long)game->score);
    display_text_right(232, 6, text, DISPLAY_WHITE, 1);

    display_round_rect(20, 32, 74, 18, 4, DISPLAY_RGB565(30, 42, 75));
    snprintf(text, sizeof(text), "%s %u",
             i18n_text(I18N_PINBALL_BALLS), game->balls_remaining);
    display_text(25, 35, text, DISPLAY_MINT, 1);
    display_round_rect(174, 32, 45, 18, 4, DISPLAY_RGB565(30, 42, 75));
    snprintf(text, sizeof(text), "x%u", game->multiplier);
    display_text_center(196, 35, text, DISPLAY_YELLOW, 1);
    display_text_center(120, 230,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_PINBALL_HINT_COMPACT
                                      : I18N_PINBALL_HINT),
                        DISPLAY_WHITE, 1);
}

void pinball_game_draw(const pinball_game_t *game, uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    draw_playfield(now_ms);
    draw_targets(game);
    draw_bumpers(game);
    draw_flippers(game);
    draw_launcher(game);
    draw_ball(game);
    draw_hud(game);

    if (game->paused && !game->game_over) {
        display_round_rect(47, 82, 146, 45, 7, DISPLAY_NAVY);
        display_text_center(120, 96, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    }
    if (game->phase == PINBALL_PHASE_BALL_WAIT) {
        display_round_rect(47, 105, 146, 40, 7, DISPLAY_NAVY);
        display_text_center(120, 119, i18n_text(I18N_PINBALL_NEXT_BALL),
                            DISPLAY_WHITE, 1);
    }
    if (game->game_over) {
        char text[40];
        display_fill_rect(28, 72, 184, 101, DISPLAY_NAVY);
        display_rect(31, 75, 178, 95, DISPLAY_CORAL);
        display_text_center(120, 84, i18n_text(I18N_GAME_OVER),
                            DISPLAY_CORAL, 1);
        snprintf(text, sizeof(text), "%s %lu",
                 i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 107, text, DISPLAY_WHITE, 1);
        snprintf(text, sizeof(text), "x%u  %u",
                 game->multiplier, game->banks_completed);
        display_text_center(120, 127, text, DISPLAY_YELLOW, 1);
        display_text_center(120, 145,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 161,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t pinball_game_result(const pinball_game_t *game)
{
    if (game == NULL) {
        return (game_result_t){0};
    }
    uint32_t score = game->score;
    int result_score = score > (uint32_t)INT_MAX ? INT_MAX : (int)score;
    int happiness = 65 + (int)fminf((float)score / 260.0f, 135.0f);
    int strength = 15 + (int)fminf((float)game->banks_completed * 18.0f,
                                   75.0f);
    game_result_t result = {
        .score = result_score,
        .coins = (int)(score / 260u) +
                 (int)game->banks_completed * 2,
        .happiness = happiness,
        .energy = -190,
        .strength = strength,
        .health = 4,
        .victory = score >= 3000u || game->banks_completed >= 2u,
    };
    return result;
}
