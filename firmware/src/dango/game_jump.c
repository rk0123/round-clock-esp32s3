#include "game_jump.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "display.h"
#include "esp_random.h"
#include "i18n.h"
#include "sprites.h"

#define JUMP_CHARGE_MIN_MS       150u
#define JUMP_CHARGE_MAX_MS       1200u
#define JUMP_DISTANCE_MIN        55.0f
#define JUMP_DISTANCE_MAX        150.0f
#define JUMP_PLAYER_SCREEN_X     52.0f
#if APP_COMPACT_INPUT
#define JUMP_CAMERA_SPEED        600.0f
#define JUMP_ANIMATION_BASE_MS   360u
#define JUMP_ANIMATION_POWER_MS  360u
#else
#define JUMP_CAMERA_SPEED        480.0f
#define JUMP_ANIMATION_BASE_MS   450u
#define JUMP_ANIMATION_POWER_MS  500u
#endif
#define JUMP_FALL_SCREEN_Y       260.0f
#define JUMP_BOUNCY_BONUS        12.0f
#define JUMP_IDLE_BASE_MS        10000u
#define JUMP_IDLE_MIN_MS         6000u
#define JUMP_IDLE_REDUCTION_MS   80u
#define JUMP_FRAGILE_MS          2600u
#define PLAYER_SPRITE_WIDTH_PERCENT 60u
#define JUMP_PI                  3.14159265f

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    return value > maximum ? maximum : value;
}

static uint32_t random_next(jump_game_t *game)
{
    uint32_t value = game->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = value;
    return value;
}

static jump_platform_t *platform_for_sequence(jump_game_t *game,
                                               uint32_t sequence)
{
    jump_platform_t *platform =
        &game->platforms[sequence % JUMP_PLATFORM_POOL];
    return platform->active && platform->sequence == sequence
               ? platform : NULL;
}

static const jump_platform_t *platform_for_sequence_const(
    const jump_game_t *game, uint32_t sequence)
{
    const jump_platform_t *platform =
        &game->platforms[sequence % JUMP_PLATFORM_POOL];
    return platform->active && platform->sequence == sequence
               ? platform : NULL;
}

static float camera_target_x(const jump_game_t *game)
{
    return game->player_x - JUMP_PLAYER_SCREEN_X;
}

static bool camera_settled(const jump_game_t *game)
{
    return fabsf(camera_target_x(game) - game->camera_x) < 0.75f;
}

static uint32_t idle_limit_for_sequence(uint32_t sequence)
{
    uint32_t reduction = sequence * JUMP_IDLE_REDUCTION_MS;
    if (reduction > JUMP_IDLE_BASE_MS - JUMP_IDLE_MIN_MS) {
        reduction = JUMP_IDLE_BASE_MS - JUMP_IDLE_MIN_MS;
    }
    return JUMP_IDLE_BASE_MS - reduction;
}

static void reset_platform_timer(jump_game_t *game)
{
    game->platform_elapsed_ms = 0;
    game->platform_limit_ms =
        idle_limit_for_sequence(game->current_sequence);
    const jump_platform_t *platform =
        platform_for_sequence_const(game, game->current_sequence);
    if (platform != NULL &&
        platform->type == JUMP_PLATFORM_FRAGILE &&
        game->platform_limit_ms > JUMP_FRAGILE_MS) {
        game->platform_limit_ms = JUMP_FRAGILE_MS;
    }
}

static void finish_if_better(jump_game_t *game)
{
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

static void end_run(jump_game_t *game)
{
    game->lives = 0;
    game->charging = false;
    game->jumping = false;
    game->game_over = true;
    finish_if_better(game);
    audio_play(AUDIO_FX_LOSE);
}

static void generate_platform(jump_game_t *game, uint32_t sequence)
{
    jump_platform_t *platform =
        &game->platforms[sequence % JUMP_PLATFORM_POOL];
    if (sequence == 0) {
        *platform = (jump_platform_t){
            .x = 80.0f,
            .y = 178.0f,
            .width = 72.0f,
            .base_x = 80.0f,
            .phase = 0.4f,
            .sequence = sequence,
            .type = JUMP_PLATFORM_STANDARD,
            .active = true,
        };
        return;
    }

    const jump_platform_t *previous =
        platform_for_sequence_const(game, sequence - 1u);
    float previous_x = previous != NULL ? previous->base_x : 80.0f;
    float previous_y = previous != NULL ? previous->y : 178.0f;
    uint32_t random = random_next(game);
    uint32_t width_random = random_next(game);
    uint32_t gap_random = random_next(game);
    float width;
    float gap;

    if (sequence <= 5u) {
        width = 70.0f + (float)(width_random % 17u);
        gap = 78.0f + (float)(gap_random % 28u);
    } else if (sequence <= 15u) {
        width = 60.0f + (float)(width_random % 17u);
        gap = 90.0f + (float)(gap_random % 31u);
    } else if (sequence <= 30u) {
        width = 48.0f + (float)(width_random % 19u);
        gap = 102.0f + (float)(gap_random % 34u);
    } else {
        width = 38.0f + (float)(width_random % 21u);
        gap = 112.0f + (float)(gap_random % 34u);
    }

    uint8_t type = JUMP_PLATFORM_STANDARD;
    uint32_t type_roll = random % 100u;
    if (sequence >= 16u && type_roll < 10u) {
        type = JUMP_PLATFORM_FRAGILE;
    } else if (sequence >= 12u && type_roll < 20u) {
        type = JUMP_PLATFORM_BOUNCY;
    } else if (sequence >= 8u && type_roll < 33u) {
        type = JUMP_PLATFORM_MOVING;
    }

    float y_delta = (float)((int)(random_next(game) % 35u) - 17);
    float y = clamp_float(previous_y + y_delta, 126.0f, 185.0f);
    float x = previous_x + gap;
    *platform = (jump_platform_t){
        .x = x,
        .y = y,
        .width = width,
        .base_x = x,
        .phase = (float)(random_next(game) % 628u) / 100.0f,
        .movement_amplitude =
            type == JUMP_PLATFORM_MOVING
                ? 7.0f + (float)(random_next(game) % 8u) : 0.0f,
        .sequence = sequence,
        .type = type,
        .active = true,
        .has_coin = (random_next(game) % 100u) < 35u,
        .coin_collected = false,
    };
}

static void ensure_generated(jump_game_t *game)
{
    uint32_t target = game->current_sequence + JUMP_GENERATED_AHEAD;
    while (game->generated_through < target) {
        ++game->generated_through;
        generate_platform(game, game->generated_through);
    }
}

static void update_platforms(jump_game_t *game)
{
    for (uint8_t i = 0; i < JUMP_PLATFORM_POOL; ++i) {
        jump_platform_t *platform = &game->platforms[i];
        if (!platform->active ||
            (game->jumping &&
             platform->sequence == game->landing_sequence)) {
            continue;
        }
        float previous_x = platform->x;
        if (platform->type == JUMP_PLATFORM_MOVING) {
            platform->x =
                platform->base_x +
                sinf((float)game->elapsed_ms / 620.0f +
                     platform->phase) *
                    platform->movement_amplitude;
        } else {
            platform->x = platform->base_x;
        }
        if (game->grounded &&
            platform->sequence == game->current_sequence) {
            game->player_x += platform->x - previous_x;
            game->player_y = platform->y;
        }
    }
}

static void update_camera(jump_game_t *game, uint32_t elapsed_ms)
{
    if (game->jumping || game->charging) {
        return;
    }
    float target = camera_target_x(game);
    float delta = target - game->camera_x;
    float step = JUMP_CAMERA_SPEED * (float)elapsed_ms / 1000.0f;
    if (fabsf(delta) <= step) {
        game->camera_x = target;
    } else {
        game->camera_x += delta > 0.0f ? step : -step;
    }
}

static void collect_coin_on_current(jump_game_t *game)
{
    jump_platform_t *platform =
        platform_for_sequence(game, game->current_sequence);
    if (platform != NULL && platform->has_coin &&
        !platform->coin_collected) {
        platform->coin_collected = true;
        ++game->coins_collected;
        game->score += 150u;
        audio_play(AUDIO_FX_COIN);
    }
}

void jump_game_start(jump_game_t *game, uint32_t best_score,
                     uint8_t avatar_path, uint8_t avatar_stage)
{
    if (game == NULL) {
        return;
    }
    *game = (jump_game_t){
        .current_sequence = 0,
        .landing_sequence = UINT32_MAX,
        .generated_through = 0,
        .random_state = esp_random() | 1u,
        .lives = 3,
        .best = best_score,
        .avatar_path = avatar_path < 3 ? avatar_path : 0,
        .avatar_stage = avatar_stage < 4 ? avatar_stage : 0,
        .grounded = true,
        .aim_distance = JUMP_DISTANCE_MIN,
    };
    generate_platform(game, 0);
    ensure_generated(game);
    const jump_platform_t *start = platform_for_sequence_const(game, 0);
    game->player_x = start->x;
    game->player_y = start->y;
    game->camera_x = camera_target_x(game);
    reset_platform_timer(game);
    collect_coin_on_current(game);
}

static void respawn(jump_game_t *game)
{
    if (game->lives > 0) {
        --game->lives;
    }
    ++game->respawns;
    audio_play(AUDIO_FX_HIT);
    if (game->lives == 0) {
        end_run(game);
        return;
    }
    jump_platform_t *platform =
        platform_for_sequence(game, game->current_sequence);
    if (platform == NULL) {
        end_run(game);
        return;
    }
    game->player_x = platform->x;
    game->player_y = platform->y;
    game->grounded = true;
    game->charging = false;
    game->jumping = false;
    game->charge_ms = 0;
    game->aim_distance = JUMP_DISTANCE_MIN;
    reset_platform_timer(game);
}

static float charge_power(const jump_game_t *game)
{
    uint32_t charge = game->charge_ms;
    if (charge <= JUMP_CHARGE_MIN_MS) {
        return 0.0f;
    }
    charge -= JUMP_CHARGE_MIN_MS;
    uint32_t range = JUMP_CHARGE_MAX_MS - JUMP_CHARGE_MIN_MS;
    return clamp_float((float)charge / (float)range, 0.0f, 1.0f);
}

static void begin_jump(jump_game_t *game)
{
    game->jump_power = charge_power(game);
    game->aim_distance =
        JUMP_DISTANCE_MIN +
        game->jump_power * (JUMP_DISTANCE_MAX - JUMP_DISTANCE_MIN) +
        game->bouncy_bonus;
    uint32_t next_sequence = game->current_sequence + 1u;
    jump_platform_t *next_platform =
        platform_for_sequence(game, next_sequence);
    float target_x = game->player_x + game->aim_distance;
    bool lands = next_platform != NULL &&
        target_x >= next_platform->x - next_platform->width * 0.5f + 3.0f &&
        target_x <= next_platform->x + next_platform->width * 0.5f - 3.0f;

    game->jump_start_x = game->player_x;
    game->jump_start_y = game->player_y;
    game->jump_end_x = target_x;
    game->landing_sequence = lands ? next_sequence : UINT32_MAX;
    game->jump_end_y =
        lands ? next_platform->y : JUMP_FALL_SCREEN_Y;
    game->jump_elapsed_ms = 0;
    game->jump_duration_ms =
        JUMP_ANIMATION_BASE_MS +
        (uint32_t)(game->jump_power * JUMP_ANIMATION_POWER_MS);
    game->charging = false;
    game->jumping = true;
    game->grounded = false;
    audio_play(AUDIO_FX_CONFIRM);
}

static void finish_jump(jump_game_t *game)
{
    game->jumping = false;
    jump_platform_t *platform =
        game->landing_sequence != UINT32_MAX
            ? platform_for_sequence(game, game->landing_sequence) : NULL;
    if (platform == NULL) {
        respawn(game);
        return;
    }

    float center_error = fabsf(game->jump_end_x - platform->x);
    bool perfect = center_error <= fmaxf(5.0f, platform->width * 0.10f);
    if (perfect) {
        ++game->perfect_combo;
        if (game->perfect_combo > game->best_combo) {
            game->best_combo = game->perfect_combo;
        }
        audio_play(AUDIO_FX_HAPPY);
    } else {
        game->perfect_combo = 0;
        audio_play(AUDIO_FX_CLICK);
    }

    float jump_distance = fabsf(game->jump_end_x - game->jump_start_x);
    game->score += 100u + (uint32_t)(jump_distance / 8.0f);
    if (perfect) {
        uint32_t combo = game->perfect_combo > 6u
                             ? 6u : game->perfect_combo;
        game->score += 80u + combo * 30u;
    }

    game->current_sequence = game->landing_sequence;
    game->player_x = game->jump_end_x;
    game->player_y = game->jump_end_y;
    game->grounded = true;
    game->charge_ms = 0;
    game->aim_distance = JUMP_DISTANCE_MIN;
    game->bouncy_bonus =
        platform->type == JUMP_PLATFORM_BOUNCY ? JUMP_BOUNCY_BONUS : 0.0f;
    ensure_generated(game);
    reset_platform_timer(game);
    collect_coin_on_current(game);
}

void jump_game_update_controls(jump_game_t *game, uint32_t elapsed_ms,
                               jump_controls_t controls)
{
    if (game == NULL || game->paused || game->game_over ||
        game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    update_platforms(game);

    if (game->jumping) {
        game->jump_elapsed_ms += elapsed_ms;
        float t = game->jump_duration_ms == 0
                      ? 1.0f
                      : (float)game->jump_elapsed_ms /
                            game->jump_duration_ms;
        t = clamp_float(t, 0.0f, 1.0f);
        game->player_x =
            game->jump_start_x +
            (game->jump_end_x - game->jump_start_x) * t;
        game->player_y =
            game->jump_start_y +
            (game->jump_end_y - game->jump_start_y) * t -
            sinf(t * JUMP_PI) * (30.0f + game->jump_power * 34.0f);
        if (t >= 1.0f) {
            finish_jump(game);
        }
        return;
    }

    if (game->grounded) {
        game->platform_elapsed_ms += elapsed_ms;
        if (game->platform_elapsed_ms >= game->platform_limit_ms) {
            end_run(game);
            return;
        }
    }

    update_camera(game, elapsed_ms);
    if (game->charging) {
        if (controls.charge) {
            game->charge_ms =
                game->charge_ms > JUMP_CHARGE_MAX_MS - elapsed_ms
                    ? JUMP_CHARGE_MAX_MS
                    : game->charge_ms + elapsed_ms;
            game->aim_distance =
                JUMP_DISTANCE_MIN +
                charge_power(game) *
                    (JUMP_DISTANCE_MAX - JUMP_DISTANCE_MIN) +
                game->bouncy_bonus;
        } else {
            begin_jump(game);
        }
    } else if (game->grounded && camera_settled(game) && controls.charge) {
        game->charging = true;
        game->charge_ms = 0;
        game->aim_distance =
            JUMP_DISTANCE_MIN + game->bouncy_bonus;
    }
}

void jump_game_update(jump_game_t *game, uint32_t elapsed_ms)
{
    jump_game_update_controls(
        game, elapsed_ms,
        (jump_controls_t){.charge = input_is_down(INPUT_KEY_A)});
}

bool jump_game_handle_key(jump_game_t *game, input_key_t key)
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
    if (key == INPUT_KEY_A && game->game_over) {
        jump_game_start(game, game->best,
                        game->avatar_path, game->avatar_stage);
        return true;
    }
    if (key == INPUT_KEY_A && game->grounded && !game->paused &&
        !game->jumping && !game->charging && camera_settled(game)) {
        game->charging = true;
        game->charge_ms = 0;
        game->aim_distance =
            JUMP_DISTANCE_MIN + game->bouncy_bonus;
        return true;
    }
    return false;
}

static int platform_screen_x(const jump_game_t *game,
                             const jump_platform_t *platform)
{
    return (int)(platform->x - game->camera_x);
}

static void draw_cloud(int x, int y, int scale, uint16_t color)
{
    display_fill_circle(x, y, 5 * scale, color);
    display_fill_circle(x + 8 * scale, y - 2 * scale, 7 * scale, color);
    display_fill_circle(x + 17 * scale, y, 5 * scale, color);
    display_fill_rect(x, y, 18 * scale, 6 * scale, color);
}

static void draw_background(const jump_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(91, 199, 255));
    display_fill_circle(205, 66, 17, DISPLAY_YELLOW);
    for (int i = 0; i < 4; ++i) {
        int x = (int)fmodf(35.0f + i * 92.0f -
                               game->camera_x * 0.16f +
                               now_ms / 170.0f,
                           320.0f) - 35;
        int y = 88 + (i & 1) * 30;
        draw_cloud(x, y, 1, DISPLAY_WHITE);
    }
    for (int x = 0; x < DISPLAY_WIDTH; x += 4) {
        float world_x = game->camera_x * 0.28f + x;
        int height =
            30 + (int)(sinf(world_x * 0.022f) * 12.0f) +
            (int)(sinf(world_x * 0.051f + 1.7f) * 6.0f);
        display_fill_rect(x, 178 - height, 4, height,
                          DISPLAY_RGB565(105, 202, 151));
    }
    display_fill_rect(0, 178, DISPLAY_WIDTH, 62,
                      DISPLAY_RGB565(151, 225, 174));
    for (int i = 0; i < 5; ++i) {
        int x = (int)fmodf(i * 67.0f - game->camera_x * 0.45f +
                               now_ms / 240.0f,
                           310.0f) - 35;
        draw_cloud(x, 192 + (i & 1) * 10, 1,
                   DISPLAY_RGB565(235, 252, 255));
    }
}

static uint16_t platform_color(const jump_platform_t *platform,
                               bool next)
{
    if (next) {
        return DISPLAY_RGB565(255, 242, 164);
    }
    switch (platform->type) {
    case JUMP_PLATFORM_MOVING:
        return DISPLAY_MINT;
    case JUMP_PLATFORM_FRAGILE:
        return DISPLAY_PINK;
    case JUMP_PLATFORM_BOUNCY:
        return DISPLAY_SKY;
    default:
        return DISPLAY_CREAM;
    }
}

static void draw_route_guides(const jump_game_t *game)
{
    for (uint32_t sequence = game->current_sequence;
         sequence < game->current_sequence + 4u; ++sequence) {
        const jump_platform_t *from =
            platform_for_sequence_const(game, sequence);
        const jump_platform_t *to =
            platform_for_sequence_const(game, sequence + 1u);
        if (from == NULL || to == NULL) {
            continue;
        }
        int from_x = platform_screen_x(game, from);
        int to_x = platform_screen_x(game, to);
        uint16_t color = sequence == game->current_sequence
                             ? DISPLAY_YELLOW
                             : DISPLAY_RGB565(224, 252, 255);
        float distance = fabsf(to->x - from->x);
        for (float travelled = 12.0f; travelled < distance - 8.0f;
             travelled += 16.0f) {
            float t = travelled / distance;
            int x = (int)(from_x + (to_x - from_x) * t);
            int y = (int)(from->y + (to->y - from->y) * t -
                          sinf(t * JUMP_PI) * 18.0f);
            if (x >= 0 && x < DISPLAY_WIDTH) {
                display_fill_circle(x, y, 1, color);
            }
        }
    }
}

static void draw_platform(const jump_game_t *game,
                          const jump_platform_t *platform, bool next,
                          uint32_t now_ms)
{
    int x = platform_screen_x(game, platform);
    int y = (int)platform->y;
    int width = (int)platform->width;
    if (x + width / 2 < -8 || x - width / 2 > DISPLAY_WIDTH + 8) {
        return;
    }
    uint16_t top_color = platform_color(platform, next);
    display_fill_rect(x - width / 2 + 6, y + 12, width - 12, 5,
                      DISPLAY_RGB565(74, 161, 125));
    display_fill_rect(x - width / 2 + 12, y + 17, width - 24, 4,
                      DISPLAY_RGB565(46, 128, 107));
    display_round_rect(x - width / 2, y, width, 11, 4, top_color);
    display_fill_rect(x - width / 2 + 3, y + 7, width - 6, 4,
                      DISPLAY_RGB565(194, 210, 204));
    display_line(x - width / 2 + 3, y, x + width / 2 - 3, y,
                 next ? DISPLAY_ORANGE : DISPLAY_WHITE);
    if (next) {
        display_rect(x - width / 2 - 2, y - 2, width + 4, 14,
                     DISPLAY_ORANGE);
    }

    if (platform->type == JUMP_PLATFORM_MOVING) {
        int arrow = (int)((now_ms / 240u) & 1u) * 4;
        display_line(x - 12 + arrow, y + 3, x - 7 + arrow, y + 5,
                     DISPLAY_NAVY);
        display_line(x - 7 + arrow, y + 5, x - 12 + arrow, y + 7,
                     DISPLAY_NAVY);
        display_line(x + 12 - arrow, y + 3, x + 7 - arrow, y + 5,
                     DISPLAY_NAVY);
        display_line(x + 7 - arrow, y + 5, x + 12 - arrow, y + 7,
                     DISPLAY_NAVY);
    } else if (platform->type == JUMP_PLATFORM_FRAGILE) {
        display_line(x - 4, y + 1, x, y + 5, DISPLAY_NAVY);
        display_line(x, y + 5, x - 3, y + 9, DISPLAY_NAVY);
        display_line(x + 7, y + 1, x + 3, y + 5, DISPLAY_NAVY);
    } else if (platform->type == JUMP_PLATFORM_BOUNCY) {
        display_line(x - 8, y + 7, x - 3, y + 2, DISPLAY_WHITE);
        display_line(x - 3, y + 2, x + 2, y + 7, DISPLAY_WHITE);
        display_line(x + 2, y + 7, x + 7, y + 2, DISPLAY_WHITE);
    }
}

static void draw_platforms(const jump_game_t *game, uint32_t now_ms)
{
    uint32_t next = game->current_sequence + 1u;
    for (uint32_t sequence = game->current_sequence;
         sequence <= game->current_sequence + 5u; ++sequence) {
        const jump_platform_t *platform =
            platform_for_sequence_const(game, sequence);
        if (platform != NULL) {
            draw_platform(game, platform, sequence == next, now_ms);
        }
    }
}

static void draw_coins(const jump_game_t *game, uint32_t now_ms)
{
    for (uint32_t sequence = game->current_sequence;
         sequence <= game->current_sequence + 5u; ++sequence) {
        const jump_platform_t *platform =
            platform_for_sequence_const(game, sequence);
        if (platform == NULL || !platform->has_coin ||
            platform->coin_collected) {
            continue;
        }
        int x = platform_screen_x(game, platform);
        int y = (int)platform->y - 22 -
                (int)((now_ms / 260u + sequence) % 2u);
        if (x >= -8 && x < DISPLAY_WIDTH + 8) {
            display_fill_circle(x, y, 5, DISPLAY_ORANGE);
            display_fill_circle(x, y, 3, DISPLAY_YELLOW);
        }
    }
}

static void draw_player(const jump_game_t *game, uint32_t now_ms)
{
    const sprite_image_t *sprite =
        &g_sprites_dino[game->avatar_path][game->avatar_stage];
    uint8_t height_percent = PLAYER_SPRITE_WIDTH_PERCENT;
    if (game->charging) {
        float charge = clamp_float(
            (float)game->charge_ms / JUMP_CHARGE_MAX_MS, 0.0f, 1.0f);
        height_percent =
            (uint8_t)(44.0f + 16.0f * (1.0f - charge));
    }
    int x = (int)(game->player_x - game->camera_x);
    int y = (int)game->player_y;
    if (game->grounded) {
        display_fill_rect(x - 10, y + 3, 20, 2,
                          DISPLAY_RGB565(55, 163, 126));
    }
    int sprite_width = sprite->width * PLAYER_SPRITE_WIDTH_PERCENT / 100;
    int sprite_y = y - 51 * height_percent / 100;
    display_sprite_sized(sprite, x - sprite_width / 2, sprite_y,
                         PLAYER_SPRITE_WIDTH_PERCENT, height_percent);

    static const int8_t gaze_steps[] = {
        0, 0, 1, 1, 0, -1, -1, 0,
    };
    int gaze = gaze_steps[(now_ms / 900u) %
                          (sizeof(gaze_steps) / sizeof(gaze_steps[0]))];
    uint32_t blink = now_ms % 4200u;
    int eye_height = blink < 90u ? 2 : blink < 150u ? 6 : 12;
    if (game->charging) {
        eye_height = eye_height > 7 ? 7 : eye_height;
    }
    eye_height = eye_height * height_percent / 100;
    if (eye_height < 1) {
        eye_height = 1;
    }
    int eye_y = sprite_y + 29 * height_percent / 100;
    int eye_offset = 7 * PLAYER_SPRITE_WIDTH_PERCENT / 100;
    display_fill_rect(x - eye_offset + gaze, eye_y, 2, eye_height,
                      DISPLAY_NAVY);
    display_fill_rect(x + eye_offset - 1 + gaze, eye_y, 2, eye_height,
                      DISPLAY_NAVY);
    if (game->jumping) {
        display_fill_circle(x - 15, y - 15, 2, DISPLAY_YELLOW);
        display_fill_circle(x + 15, y - 9, 2, DISPLAY_MINT);
    }
}

static void draw_timer(const jump_game_t *game)
{
    uint32_t remaining =
        game->platform_elapsed_ms < game->platform_limit_ms
            ? game->platform_limit_ms - game->platform_elapsed_ms : 0;
    uint32_t seconds = (remaining + 999u) / 1000u;
    int width = (int)(remaining * 156u /
                      (game->platform_limit_ms == 0
                           ? 1u : game->platform_limit_ms));
    uint16_t color = remaining * 100u >
                             game->platform_limit_ms * 50u
                         ? DISPLAY_GREEN
                         : remaining * 100u >
                                   game->platform_limit_ms * 25u
                               ? DISPLAY_ORANGE : DISPLAY_CORAL;
    char text[24];
    snprintf(text, sizeof(text), "%s %lus",
             i18n_text(I18N_JUMP_TIME), (unsigned long)seconds);
    display_text(9, 58, text, color, 1);
    display_round_rect(62, 61, 164, 7, 3, DISPLAY_NAVY);
    display_fill_rect(64, 63, width, 3, color);
}

static void draw_text_limited_center(int y, const char *text,
                                     uint16_t color)
{
    if (display_text_width(text, 1) <= 224) {
        display_text_center(120, y, text, color, 1);
        return;
    }
    char limited[48];
    size_t used = 0;
    size_t cursor = 0;
    while (text[cursor] != '\0' && used + 5 < sizeof(limited)) {
        uint8_t first = (uint8_t)text[cursor];
        size_t bytes =
            (first & 0x80u) == 0 ? 1 :
            (first & 0xE0u) == 0xC0u ? 2 :
            (first & 0xF0u) == 0xE0u ? 3 : 4;
        if (cursor + bytes >= sizeof(limited)) {
            break;
        }
        memcpy(&limited[used], &text[cursor], bytes);
        limited[used + bytes] = '\0';
        if (display_text_width(limited, 1) > 212) {
            limited[used] = '\0';
            break;
        }
        used += bytes;
        cursor += bytes;
    }
    snprintf(&limited[used], sizeof(limited) - used, "...");
    display_text_center(120, y, limited, color, 1);
}

void jump_game_draw(const jump_game_t *game, uint32_t now_ms)
{
    draw_background(game, now_ms);
    draw_route_guides(game);
    draw_platforms(game, now_ms);
    draw_coins(game, now_ms);
    draw_player(game, now_ms);

    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(7, 6, i18n_text(I18N_JUMP_PUZZLE),
                 DISPLAY_YELLOW, 1);
    char info[48];
    snprintf(info, sizeof(info), "%lu", (unsigned long)game->score);
    display_text_center(120, 6, info, DISPLAY_WHITE, 1);
    snprintf(info, sizeof(info), "%s %u", i18n_text(I18N_LIVES),
             game->lives);
    display_text_right(232, 6, info, DISPLAY_WHITE, 1);

    uint32_t next_sequence = game->current_sequence + 1u;
    const jump_platform_t *next =
        platform_for_sequence_const(game, next_sequence);
    float next_distance = next != NULL
                              ? fabsf(next->x - game->player_x) / 10.0f
                              : 0.0f;
    snprintf(info, sizeof(info), "%s %.1fm  %s %lu",
             i18n_text(I18N_JUMP_NEXT), next_distance,
             i18n_text(I18N_JUMP_COMBO),
             (unsigned long)game->perfect_combo);
    display_round_rect(8, 31, 224, 18, 4, DISPLAY_NAVY);
    display_text_center(120, 33, info, DISPLAY_WHITE, 1);
    draw_timer(game);

    uint8_t charge =
        (uint8_t)(game->charge_ms * 100u / JUMP_CHARGE_MAX_MS);
    snprintf(info, sizeof(info), "%s %u%%",
             i18n_text(I18N_JUMP_CHARGE), charge);
    display_text_center(120, 199, info, DISPLAY_NAVY, 1);
    display_round_rect(35, 217, 170, 8, 4, DISPLAY_NAVY);
    display_fill_rect(38, 220, charge * 164u / 100u, 2,
                      game->charging ? DISPLAY_CORAL : DISPLAY_GREEN);

    if (game->paused && !game->game_over) {
        display_round_rect(46, 86, 148, 44, 7, DISPLAY_NAVY);
        display_text_center(120, 100, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    }
    if (game->game_over) {
        display_fill_rect(28, 68, 184, 100, DISPLAY_NAVY);
        display_text_center(120, 80, i18n_text(I18N_GAME_OVER),
                            DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %lu",
                 i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 101, info, DISPLAY_WHITE, 1);
        snprintf(info, sizeof(info), "%s %lu",
                 i18n_text(I18N_JUMP_COMBO),
                 (unsigned long)game->best_combo);
        display_text_center(120, 121, info, DISPLAY_SKY, 1);
        display_text_center(120, 139,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 156,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    } else {
        draw_text_limited_center(
            228,
            i18n_text(APP_COMPACT_INPUT ? I18N_JUMP_HINT_COMPACT
                                        : I18N_JUMP_HINT),
                                 DISPLAY_NAVY);
    }
}

game_result_t jump_game_result(const jump_game_t *game)
{
    uint32_t score = game->score;
    int happiness = 50 + (int)(score / 15u);
    if (happiness > 220) {
        happiness = 220;
    }
    int strength = 20 + (int)(game->best_combo * 8u);
    if (strength > 100) {
        strength = 100;
    }
    game_result_t result = {
        .score = (int)score,
        .coins = (int)(game->coins_collected * 3u +
                       game->current_sequence / 3u),
        .happiness = happiness,
        .energy = -160,
        .strength = strength,
        .health = 5,
        .victory = game->new_best || game->current_sequence >= 20u,
    };
    return result;
}
