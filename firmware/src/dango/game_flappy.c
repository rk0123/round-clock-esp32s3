#include "game_flappy.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "audio.h"
#include "display.h"
#include "i18n.h"
#include "sprites.h"

#define FLAPPY_SKY_TOP          30
#define FLAPPY_GROUND_Y         211
#define FLAPPY_PLAYER_X         62.0f
#define FLAPPY_PLAYER_RADIUS    9.0f
#define FLAPPY_GATE_WIDTH       34.0f
#if APP_COMPACT_INPUT
/* Dango Boy has three keys and reports OK on release, so keep flights forgiving. */
#define FLAPPY_GRAVITY          210.0f
#define FLAPPY_FLAP_VELOCITY    (-112.0f)
#define FLAPPY_MAX_FALL_SPEED   128.0f
#define FLAPPY_BASE_SPEED       38.0f
#define FLAPPY_MAX_SPEED        54.0f
#define FLAPPY_SPAWN_MS         2400u
#define FLAPPY_GAP_START        96.0f
#define FLAPPY_GAP_MIN          82.0f
#else
#define FLAPPY_GRAVITY          240.0f
#define FLAPPY_FLAP_VELOCITY    (-118.0f)
#define FLAPPY_MAX_FALL_SPEED   160.0f
#define FLAPPY_BASE_SPEED       42.0f
#define FLAPPY_MAX_SPEED        62.0f
#define FLAPPY_SPAWN_MS         1750u
#define FLAPPY_GAP_START        98.0f
#define FLAPPY_GAP_MIN          82.0f
#endif
#define FLAPPY_GAP_VARIATION    16.0f
#define FLAPPY_GAP_FLOOR        76.0f
#define FLAPPY_MOVING_GATE_SCORE 2u
#define FLAPPY_PULSE_GATE_SCORE  3u
#define FLAPPY_LIGHTNING_CYCLE_MS   2600u
#define FLAPPY_LIGHTNING_IDLE_MS    1500u
#define FLAPPY_LIGHTNING_WARNING_MS 600u
#define FLAPPY_LIGHTNING_ACTIVE_MS  280u
#define FLAPPY_LIGHTNING_ACTIVE_START \
    (FLAPPY_LIGHTNING_IDLE_MS + FLAPPY_LIGHTNING_WARNING_MS)
#define FLAPPY_LIGHTNING_ACTIVE_END \
    (FLAPPY_LIGHTNING_ACTIVE_START + FLAPPY_LIGHTNING_ACTIVE_MS)
#define FLAPPY_LIGHTNING_GAP_MIN    86.0f
#define FLAPPY_LIGHTNING_COVERAGE   0.40f
#define FLAPPY_LIGHTNING_HALF_WIDTH 8.0f
#define FLAPPY_LIGHTNING_BLUE DISPLAY_RGB565(82, 205, 255)
#define FLAPPY_LIGHTNING_GLOW DISPLAY_RGB565(188, 239, 255)
#define FLAPPY_SCENE_SCORE_STEP  4u
#define FLAPPY_SCENE_COUNT       4u
#define FLAPPY_SCENE_FLASH_MS    900u
#define FLAPPY_HAZARD_MIN_SCORE  4u
#define FLAPPY_HAZARD_FIRST_MS   5200u
#define FLAPPY_HAZARD_SPAWN_MIN_MS 5200u
#define FLAPPY_HAZARD_SPAWN_RANGE_MS 2400u
#define FLAPPY_HAZARD_WARNING_MS 700u
#define FLAPPY_HAZARD_SPEED      76.0f
#define FLAPPY_HAZARD_BOOST_SPEED 12.0f
#define FLAPPY_HAZARD_RADIUS     7.0f
#define FLAPPY_BOOST_MULTIPLIER  1.45f
#define FLAPPY_BOOST_MAX_SPEED   76.0f
#define FLAPPY_DASH_MS            520u
#define FLAPPY_DASH_COOLDOWN_MS   3000u
#define FLAPPY_DASH_MULTIPLIER    3.2f
#define FLAPPY_DASH_MAX_SPEED     145.0f
#define FLAPPY_DASH_HAZARD_SPEED  55.0f
#define FLAPPY_DASH_RECHARGE_X    210.0f

typedef struct {
    uint16_t sky_top;
    uint16_t sky_middle;
    uint16_t sky_bottom;
    uint16_t cloud;
    uint16_t hill;
    uint16_t ground;
    uint16_t ground_edge;
    uint16_t ground_stripe;
} flappy_palette_t;

static const flappy_palette_t s_palettes[FLAPPY_SCENE_COUNT] = {
    [0] = {
        .sky_top = DISPLAY_RGB565(126, 218, 255),
        .sky_middle = DISPLAY_RGB565(151, 228, 255),
        .sky_bottom = DISPLAY_RGB565(176, 238, 255),
        .cloud = DISPLAY_WHITE,
        .hill = DISPLAY_MINT,
        .ground = DISPLAY_GREEN,
        .ground_edge = DISPLAY_DARK_GREEN,
        .ground_stripe = DISPLAY_YELLOW,
    },
    [1] = {
        .sky_top = DISPLAY_RGB565(255, 137, 112),
        .sky_middle = DISPLAY_RGB565(255, 112, 126),
        .sky_bottom = DISPLAY_RGB565(255, 190, 125),
        .cloud = DISPLAY_RGB565(255, 235, 205),
        .hill = DISPLAY_RGB565(205, 112, 151),
        .ground = DISPLAY_RGB565(111, 154, 94),
        .ground_edge = DISPLAY_RGB565(62, 97, 72),
        .ground_stripe = DISPLAY_YELLOW,
    },
    [2] = {
        .sky_top = DISPLAY_RGB565(25, 37, 82),
        .sky_middle = DISPLAY_RGB565(39, 54, 112),
        .sky_bottom = DISPLAY_RGB565(56, 76, 132),
        .cloud = DISPLAY_RGB565(210, 221, 255),
        .hill = DISPLAY_RGB565(72, 83, 125),
        .ground = DISPLAY_RGB565(39, 102, 91),
        .ground_edge = DISPLAY_RGB565(27, 62, 67),
        .ground_stripe = DISPLAY_RGB565(255, 208, 91),
    },
    [3] = {
        .sky_top = DISPLAY_RGB565(255, 188, 219),
        .sky_middle = DISPLAY_RGB565(255, 215, 236),
        .sky_bottom = DISPLAY_RGB565(255, 235, 218),
        .cloud = DISPLAY_WHITE,
        .hill = DISPLAY_RGB565(229, 145, 188),
        .ground = DISPLAY_RGB565(92, 181, 119),
        .ground_edge = DISPLAY_DARK_GREEN,
        .ground_stripe = DISPLAY_CREAM,
    },
};

static uint32_t flappy_random(flappy_game_t *game)
{
    uint32_t value = game->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = value;
    return value;
}

static float flappy_gap_size(const flappy_game_t *game);
static void finish_game(flappy_game_t *game);

static float flappy_gap_center(flappy_game_t *game, float gap)
{
    int min_center = FLAPPY_SKY_TOP + (int)(gap * 0.5f) + 4;
    int max_center = FLAPPY_GROUND_Y - (int)(gap * 0.5f) - 4;
    return (float)(min_center +
                   flappy_random(game) %
                       (uint32_t)(max_center - min_center + 1));
}

static float flappy_gap_size(const flappy_game_t *game)
{
    float reduction = (float)game->score * 0.8f;
    float gap = FLAPPY_GAP_START - reduction;
    return gap < FLAPPY_GAP_MIN ? FLAPPY_GAP_MIN : gap;
}

static float flappy_random_gap_size(flappy_game_t *game)
{
    float maximum = flappy_gap_size(game);
    float minimum = maximum - FLAPPY_GAP_VARIATION;
    if (minimum < FLAPPY_GAP_FLOOR) {
        minimum = FLAPPY_GAP_FLOOR;
    }
    int min_gap = (int)minimum;
    int max_gap = (int)maximum;
    return (float)(min_gap +
                   flappy_random(game) %
                       (uint32_t)(max_gap - min_gap + 1));
}

static void flappy_gap_limits(const flappy_game_t *game,
                              float *minimum, float *maximum)
{
    float margin = flappy_gap_size(game) * 0.5f + 4.0f;
    *minimum = (float)FLAPPY_SKY_TOP + margin;
    *maximum = (float)FLAPPY_GROUND_Y - margin;
}

static flappy_gate_t *free_gate(flappy_game_t *game)
{
    for (size_t i = 0; i < FLAPPY_GATE_COUNT; ++i) {
        if (!game->gates[i].active) {
            return &game->gates[i];
        }
    }
    return NULL;
}

static void spawn_gate(flappy_game_t *game, float x)
{
    flappy_gate_t *gate = free_gate(game);
    if (gate == NULL) {
        return;
    }
    float open_gap = flappy_random_gap_size(game);
    float center = flappy_gap_center(game, open_gap);
    bool moving =
        game->score >= FLAPPY_MOVING_GATE_SCORE &&
        flappy_random(game) % 100u < 38u;
    bool pulsing =
        !moving && game->score >= FLAPPY_PULSE_GATE_SCORE &&
        flappy_random(game) % 100u < 28u;
    if (pulsing && open_gap < FLAPPY_LIGHTNING_GAP_MIN) {
        open_gap = FLAPPY_LIGHTNING_GAP_MIN;
        center = flappy_gap_center(game, open_gap);
    }
    *gate = (flappy_gate_t){
        .x = x,
        .gap_center = center,
        .base_gap_center = center,
        .gap_size = open_gap,
        .motion_phase =
            (float)(flappy_random(game) % 6283u) * 0.001f,
        .motion_speed =
            1.0f + (float)(flappy_random(game) % 51u) * 0.01f,
        .pulse_timer_ms =
            (uint16_t)(flappy_random(game) %
                       FLAPPY_LIGHTNING_CYCLE_MS),
        .variant = (uint8_t)(flappy_random(game) % 3u),
        .moving = moving,
        .pulsing = pulsing,
        .active = true,
    };
}

static void update_gate_motion(flappy_game_t *game, flappy_gate_t *gate,
                               uint32_t elapsed_ms, float dt)
{
    if (gate->pulsing) {
        gate->pulse_timer_ms =
            (uint16_t)((gate->pulse_timer_ms + elapsed_ms) %
                       FLAPPY_LIGHTNING_CYCLE_MS);
    }
    if (gate->moving) {
        gate->motion_phase += gate->motion_speed * dt;
        float amplitude = 12.0f + (float)game->scene * 2.0f;
        float center =
            gate->base_gap_center +
            sinf(gate->motion_phase) * amplitude;
        float minimum;
        float maximum;
        flappy_gap_limits(game, &minimum, &maximum);
        gate->gap_center = fminf(maximum, fmaxf(minimum, center));
    }
}

static bool spawn_horizontal_hazard(flappy_game_t *game)
{
    flappy_hazard_t *hazard = NULL;
    for (size_t i = 0; i < FLAPPY_HAZARD_COUNT; ++i) {
        if (!game->hazards[i].active) {
            hazard = &game->hazards[i];
            break;
        }
    }
    if (hazard == NULL) {
        return false;
    }
    for (size_t i = 0; i < FLAPPY_GATE_COUNT; ++i) {
        const flappy_gate_t *gate = &game->gates[i];
        if (gate->active && gate->x > 110.0f && gate->x < 222.0f) {
            return false;
        }
    }
    int min_y = FLAPPY_SKY_TOP + 38;
    int max_y = FLAPPY_GROUND_Y - 38;
    *hazard = (flappy_hazard_t){
        .x = DISPLAY_WIDTH - 8.0f,
        .y = (float)(min_y +
                     flappy_random(game) %
                         (uint32_t)(max_y - min_y + 1)),
        .warning_ms = FLAPPY_HAZARD_WARNING_MS,
        .variant = (uint8_t)(flappy_random(game) % 2u),
        .active = true,
    };
    return true;
}

static void update_horizontal_hazards(flappy_game_t *game,
                                      uint32_t elapsed_ms, float dt)
{
    float speed =
        FLAPPY_HAZARD_SPEED +
        (game->boost_active ? FLAPPY_HAZARD_BOOST_SPEED : 0.0f) +
        (game->dash_active ? FLAPPY_DASH_HAZARD_SPEED : 0.0f);
    for (size_t i = 0; i < FLAPPY_HAZARD_COUNT; ++i) {
        flappy_hazard_t *hazard = &game->hazards[i];
        if (!hazard->active) {
            continue;
        }
        if (hazard->warning_ms > elapsed_ms) {
            hazard->warning_ms =
                (uint16_t)(hazard->warning_ms - elapsed_ms);
            continue;
        }
        hazard->warning_ms = 0;
        hazard->x -= speed * dt;
        float dx = hazard->x - FLAPPY_PLAYER_X;
        float dy = hazard->y - game->player_y;
        float collision_radius =
            FLAPPY_HAZARD_RADIUS + FLAPPY_PLAYER_RADIUS;
        if (dx * dx + dy * dy <
            collision_radius * collision_radius) {
            finish_game(game);
            return;
        }
        if (hazard->x < -16.0f) {
            hazard->active = false;
        }
    }
}

static void update_scene(flappy_game_t *game)
{
    uint8_t scene =
        (uint8_t)((game->score / FLAPPY_SCENE_SCORE_STEP) %
                  FLAPPY_SCENE_COUNT);
    if (scene != game->scene) {
        game->scene = scene;
        game->scene_flash_ms = FLAPPY_SCENE_FLASH_MS;
    }
}

static void finish_game(flappy_game_t *game)
{
    if (game->complete) {
        return;
    }
    game->complete = true;
    game->running = false;
    game->paused = false;
    game->boost_active = false;
    game->dash_active = false;
    game->dash_ms = 0;
    game->victory = game->score >= 5u;
    if (game->score > game->best) {
        game->best = game->score;
    }
    audio_play(AUDIO_FX_FLAPPY_CRASH);
}

static void flap(flappy_game_t *game)
{
    if (!game->running) {
        game->running = true;
        spawn_gate(game, 250.0f);
    }
    game->velocity = FLAPPY_FLAP_VELOCITY;
    audio_play(AUDIO_FX_FLAPPY_FLAP);
}

void flappy_game_start(flappy_game_t *game, uint8_t avatar_path,
                       uint8_t avatar_stage, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (flappy_game_t){
        .player_y = 112.0f,
        .speed = FLAPPY_BASE_SPEED,
        .best = best_score,
        .random_state = 0xF1A90001u ^ best_score,
        .next_hazard_spawn_ms = FLAPPY_HAZARD_FIRST_MS,
        .avatar_path = avatar_path < 3 ? avatar_path : 0,
        .avatar_stage = avatar_stage < 4 ? avatar_stage : 0,
    };
}

static bool gate_lightning_warning(const flappy_gate_t *gate)
{
    return gate->pulsing &&
           gate->pulse_timer_ms >= FLAPPY_LIGHTNING_IDLE_MS &&
           gate->pulse_timer_ms < FLAPPY_LIGHTNING_ACTIVE_START;
}

static bool gate_lightning_active(const flappy_gate_t *gate)
{
    return gate->pulsing &&
           gate->pulse_timer_ms >= FLAPPY_LIGHTNING_ACTIVE_START &&
           gate->pulse_timer_ms < FLAPPY_LIGHTNING_ACTIVE_END;
}

static void gate_lightning_bounds(const flappy_gate_t *gate,
                                  float *top, float *bottom)
{
    float height = gate->gap_size * FLAPPY_LIGHTNING_COVERAGE;
    *top = gate->gap_center - height * 0.5f;
    *bottom = gate->gap_center + height * 0.5f;
}

static bool gate_lightning_collision(const flappy_game_t *game,
                                     const flappy_gate_t *gate)
{
    float top;
    float bottom;
    gate_lightning_bounds(gate, &top, &bottom);
    float lightning_x = gate->x + FLAPPY_GATE_WIDTH * 0.5f;
    bool horizontal_overlap =
        fabsf(FLAPPY_PLAYER_X - lightning_x) <
        FLAPPY_PLAYER_RADIUS + FLAPPY_LIGHTNING_HALF_WIDTH;
    bool vertical_overlap =
        game->player_y + FLAPPY_PLAYER_RADIUS > top &&
        game->player_y - FLAPPY_PLAYER_RADIUS < bottom;
    return horizontal_overlap && vertical_overlap;
}

static bool gate_collision(const flappy_game_t *game,
                           const flappy_gate_t *gate)
{
    if (!gate->active ||
        FLAPPY_PLAYER_X + FLAPPY_PLAYER_RADIUS <= gate->x ||
        FLAPPY_PLAYER_X - FLAPPY_PLAYER_RADIUS >=
            gate->x + FLAPPY_GATE_WIDTH) {
        return false;
    }
    if (gate_lightning_active(gate) &&
        gate_lightning_collision(game, gate)) {
        return true;
    }
    float gap = gate->gap_size;
    float gap_top = (float)gate->gap_center - gap * 0.5f;
    float gap_bottom = (float)gate->gap_center + gap * 0.5f;
    return game->player_y - FLAPPY_PLAYER_RADIUS < gap_top ||
           game->player_y + FLAPPY_PLAYER_RADIUS > gap_bottom;
}

void flappy_game_update(flappy_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return;
    }
    if (game->paused) {
        game->boost_active = false;
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->dash_cooldown_ms > elapsed_ms) {
        game->dash_cooldown_ms =
            (uint16_t)(game->dash_cooldown_ms - elapsed_ms);
    } else {
        game->dash_cooldown_ms = 0;
    }
    if (game->dash_active) {
        if (game->dash_ms > elapsed_ms) {
            game->dash_ms =
                (uint16_t)(game->dash_ms - elapsed_ms);
        } else {
            game->dash_active = false;
            game->dash_ms = 0;
            game->dash_cooldown_ms = FLAPPY_DASH_COOLDOWN_MS;
        }
    }
    if (game->scene_flash_ms > elapsed_ms) {
        game->scene_flash_ms =
            (uint16_t)(game->scene_flash_ms - elapsed_ms);
    } else {
        game->scene_flash_ms = 0;
    }
#if APP_COMPACT_INPUT
    bool flap_down = input_is_down(INPUT_KEY_A);
    if (!game->dash_active && !game->paused && flap_down &&
        !game->flap_button_was_down) {
        flap(game);
        game->suppress_flap_release = true;
    }
    game->flap_button_was_down = flap_down;
#endif
    if (!game->running) {
        game->boost_active = false;
        return;
    }

    game->boost_active = input_is_down(INPUT_KEY_LEFT);
    float dt = (float)elapsed_ms / 1000.0f;
    if (game->dash_active) {
        game->velocity = 0.0f;
    } else {
        game->velocity += FLAPPY_GRAVITY * dt;
        if (game->velocity > FLAPPY_MAX_FALL_SPEED) {
            game->velocity = FLAPPY_MAX_FALL_SPEED;
        }
        game->player_y += game->velocity * dt;
    }
    float base_speed =
        fminf(FLAPPY_BASE_SPEED + (float)game->score * 1.0f,
              FLAPPY_MAX_SPEED);
    game->speed =
        game->boost_active
            ? fminf(base_speed * FLAPPY_BOOST_MULTIPLIER,
                    FLAPPY_BOOST_MAX_SPEED)
            : base_speed;
    if (game->dash_active) {
        game->speed =
            fminf(fmaxf(game->speed,
                        base_speed * FLAPPY_DASH_MULTIPLIER),
                  FLAPPY_DASH_MAX_SPEED);
    }
    game->world_distance += game->speed * dt;

    if (game->player_y - FLAPPY_PLAYER_RADIUS <= FLAPPY_SKY_TOP ||
        game->player_y + FLAPPY_PLAYER_RADIUS >= FLAPPY_GROUND_Y) {
        finish_game(game);
        return;
    }

    game->spawn_elapsed_ms += elapsed_ms;
    if (game->spawn_elapsed_ms >= FLAPPY_SPAWN_MS) {
        game->spawn_elapsed_ms = 0;
        spawn_gate(game, 250.0f);
    }

    for (size_t i = 0; i < FLAPPY_GATE_COUNT; ++i) {
        flappy_gate_t *gate = &game->gates[i];
        if (!gate->active) {
            continue;
        }
        gate->x -= game->speed * dt;
        if (gate->pulsing && !gate->dash_recharge_checked &&
            gate->x <= FLAPPY_DASH_RECHARGE_X &&
            gate->x > FLAPPY_PLAYER_X) {
            gate->dash_recharge_checked = true;
            if (game->dash_cooldown_ms > 0) {
                game->dash_cooldown_ms = 0;
            }
        }
        if (!gate->scored &&
            gate->x + FLAPPY_GATE_WIDTH <
                FLAPPY_PLAYER_X - FLAPPY_PLAYER_RADIUS) {
            gate->scored = true;
            ++game->score;
            update_scene(game);
            audio_play(AUDIO_FX_FLAPPY_SCORE);
        }
        update_gate_motion(game, gate, elapsed_ms, dt);
        if (gate_collision(game, gate)) {
            finish_game(game);
            return;
        }
        if (gate->x + FLAPPY_GATE_WIDTH < -4.0f) {
            gate->active = false;
        }
    }

    if (game->score >= FLAPPY_HAZARD_MIN_SCORE) {
        game->hazard_spawn_elapsed_ms += elapsed_ms;
        if (game->hazard_spawn_elapsed_ms >=
            game->next_hazard_spawn_ms) {
            if (spawn_horizontal_hazard(game)) {
                game->hazard_spawn_elapsed_ms = 0;
                game->next_hazard_spawn_ms =
                    FLAPPY_HAZARD_SPAWN_MIN_MS +
                    flappy_random(game) %
                        FLAPPY_HAZARD_SPAWN_RANGE_MS;
            } else {
                game->hazard_spawn_elapsed_ms =
                    game->next_hazard_spawn_ms - 500u;
            }
        }
    } else {
        game->hazard_spawn_elapsed_ms = 0;
    }
    update_horizontal_hazards(game, elapsed_ms, dt);
}

bool flappy_game_handle_key(flappy_game_t *game, input_key_t key)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (game->running) {
            game->paused = !game->paused;
        }
        return true;
    }
    if (game->paused) {
        return false;
    }
    if (key == INPUT_KEY_RIGHT) {
        if (game->running && !game->dash_active &&
            game->dash_cooldown_ms == 0) {
            game->dash_active = true;
            game->dash_ms = FLAPPY_DASH_MS;
            game->velocity = 0.0f;
            audio_play(AUDIO_FX_FLAPPY_FLAP);
        }
        return true;
    }
    if (key == INPUT_KEY_A || key == INPUT_KEY_UP) {
        if (game->dash_active) {
            return true;
        }
#if APP_COMPACT_INPUT
        if (key == INPUT_KEY_A && game->suppress_flap_release) {
            game->suppress_flap_release = false;
            return true;
        }
#endif
        flap(game);
        return true;
    }
    return false;
}

static uint16_t gate_color(uint8_t variant)
{
    return variant == 1 ? DISPLAY_CORAL :
           variant == 2 ? DISPLAY_PURPLE : DISPLAY_GREEN;
}

static void draw_lightning_bolt(int center_x, int top, int bottom,
                                uint16_t color, uint32_t seed)
{
    static const int8_t offsets[8] = {
        -3, 5, -6, 2, 7, -4, 1, -2,
    };
    int previous_x = center_x;
    int previous_y = top;
    for (int segment = 1; segment <= 7; ++segment) {
        int y = top + (bottom - top) * segment / 7;
        int x = center_x +
                offsets[(segment + seed) %
                        (sizeof(offsets) / sizeof(offsets[0]))];
        display_line(previous_x, previous_y, x, y, color);
        previous_x = x;
        previous_y = y;
    }
}

static void draw_lightning_pulse(const flappy_gate_t *gate, int x,
                                 uint32_t now_ms)
{
    if (!gate->pulsing) {
        return;
    }
    int center_x = x + (int)FLAPPY_GATE_WIDTH / 2;
    float lightning_top_f;
    float lightning_bottom_f;
    gate_lightning_bounds(gate, &lightning_top_f, &lightning_bottom_f);
    int lightning_top = (int)lightning_top_f;
    int lightning_bottom = (int)lightning_bottom_f;
    if (gate_lightning_warning(gate)) {
        if ((now_ms / 70u) % 2u == 0) {
            display_line(center_x - 7, lightning_top,
                         center_x - 3, lightning_top - 5,
                         DISPLAY_YELLOW);
            display_line(center_x + 7, lightning_top,
                         center_x + 4, lightning_top - 4,
                         DISPLAY_YELLOW);
            display_line(center_x - 7, lightning_bottom,
                         center_x - 3, lightning_bottom + 4,
                         DISPLAY_YELLOW);
            display_line(center_x + 7, lightning_bottom,
                         center_x + 4, lightning_bottom + 5,
                         DISPLAY_YELLOW);
        }
        display_fill_circle(center_x, lightning_top, 2, DISPLAY_CREAM);
        display_fill_circle(center_x, lightning_bottom, 2, DISPLAY_CREAM);
        return;
    }
    if (!gate_lightning_active(gate)) {
        return;
    }

    uint32_t seed = (now_ms / 32u) % 8u;
    draw_lightning_bolt(center_x - 1, lightning_top, lightning_bottom,
                        FLAPPY_LIGHTNING_BLUE, seed);
    draw_lightning_bolt(center_x + 1, lightning_top, lightning_bottom,
                        FLAPPY_LIGHTNING_BLUE, seed + 2u);
    draw_lightning_bolt(center_x, lightning_top, lightning_bottom,
                        DISPLAY_WHITE, seed + 4u);

    int middle = (lightning_top + lightning_bottom) / 2;
    display_line(center_x, middle, center_x - 7, middle - 4,
                 FLAPPY_LIGHTNING_GLOW);
    display_line(center_x, middle, center_x + 7, middle + 4,
                 FLAPPY_LIGHTNING_GLOW);
    display_fill_circle(center_x, lightning_top + 2, 3, DISPLAY_WHITE);
    display_fill_circle(center_x, lightning_bottom - 2, 3, DISPLAY_WHITE);
}

static void draw_gate(const flappy_gate_t *gate, uint32_t now_ms)
{
    int x = (int)gate->x;
    float gap = gate->gap_size;
    int gap_top = (int)(gate->gap_center - gap * 0.5f);
    int gap_bottom = (int)(gate->gap_center + gap * 0.5f);
    uint16_t color = gate_color(gate->variant);
    uint16_t lip_color =
        gate_lightning_active(gate) ? DISPLAY_WHITE :
        gate_lightning_warning(gate) ? DISPLAY_YELLOW :
        gate->pulsing ? FLAPPY_LIGHTNING_BLUE : DISPLAY_YELLOW;
    display_round_rect(x, FLAPPY_SKY_TOP, (int)FLAPPY_GATE_WIDTH,
                       gap_top - FLAPPY_SKY_TOP, 4, DISPLAY_NAVY);
    display_round_rect(x + 3, FLAPPY_SKY_TOP + 3,
                       (int)FLAPPY_GATE_WIDTH - 6,
                       gap_top - FLAPPY_SKY_TOP - 3, 3, color);
    display_round_rect(x - 4, gap_top - 10, (int)FLAPPY_GATE_WIDTH + 8,
                       12, 3, DISPLAY_NAVY);
    display_fill_rect(x - 1, gap_top - 8, (int)FLAPPY_GATE_WIDTH + 2,
                      7, lip_color);

    display_round_rect(x, gap_bottom, (int)FLAPPY_GATE_WIDTH,
                       FLAPPY_GROUND_Y - gap_bottom, 4, DISPLAY_NAVY);
    display_round_rect(x + 3, gap_bottom + 4,
                       (int)FLAPPY_GATE_WIDTH - 6,
                       FLAPPY_GROUND_Y - gap_bottom - 4, 3, color);
    display_round_rect(x - 4, gap_bottom - 2, (int)FLAPPY_GATE_WIDTH + 8,
                       12, 3, DISPLAY_NAVY);
    display_fill_rect(x - 1, gap_bottom + 1, (int)FLAPPY_GATE_WIDTH + 2,
                      7, lip_color);
    if (gate->moving) {
        for (int y = FLAPPY_SKY_TOP + 18; y < gap_top - 16; y += 16) {
            display_fill_rect(x + 14, y, 6, 3, DISPLAY_YELLOW);
        }
        for (int y = gap_bottom + 18; y < FLAPPY_GROUND_Y - 8; y += 16) {
            display_fill_rect(x + 14, y, 6, 3, DISPLAY_YELLOW);
        }
    } else if (gate->pulsing) {
        for (int y = FLAPPY_SKY_TOP + 18; y < gap_top - 8; y += 14) {
            display_fill_rect(x + 8, y, 18, 2,
                              FLAPPY_LIGHTNING_BLUE);
        }
        for (int y = gap_bottom + 10; y < FLAPPY_GROUND_Y - 8; y += 14) {
            display_fill_rect(x + 8, y, 18, 2,
                              FLAPPY_LIGHTNING_BLUE);
        }
    }
    draw_lightning_pulse(gate, x, now_ms);
}

static void draw_horizontal_hazard(const flappy_hazard_t *hazard,
                                   uint32_t now_ms)
{
    int x = (int)hazard->x;
    int y = (int)hazard->y;
    int wing = (int)(sinf((float)now_ms / 48.0f) * 4.0f);
    if (hazard->warning_ms > 0) {
        if ((now_ms / 90u) % 2u == 0) {
            display_circle(x, y, 12, DISPLAY_YELLOW);
        }
        display_fill_circle(x, y, 3, DISPLAY_WHITE);
        return;
    }
    uint16_t body =
        hazard->variant ? DISPLAY_PURPLE : DISPLAY_CORAL;
    display_fill_circle(x + 2, y, 7, body);
    display_fill_circle(x + 8, y - 1, 4, DISPLAY_ORANGE);
    display_fill_rect(x - 5, y + wing, 8, 3, DISPLAY_YELLOW);
    display_pixel(x + 9, y - 2, DISPLAY_WHITE);
    display_pixel(x + 10, y - 2, DISPLAY_NAVY);
}

static void draw_scene_details(const flappy_game_t *game,
                               const flappy_palette_t *palette)
{
    if (game->scene == 1) {
        display_fill_circle(190, 67, 15, DISPLAY_ORANGE);
        display_fill_circle(190, 67, 11, DISPLAY_YELLOW);
    } else if (game->scene == 2) {
        for (uint8_t i = 0; i < 16; ++i) {
            int x = (i * 53 - (int)(game->world_distance * 0.08f)) % 240;
            x = x < 0 ? x + 240 : x;
            int y = 40 + (i * 29) % 104;
            uint16_t color = i % 3 == 0 ? DISPLAY_YELLOW : DISPLAY_CREAM;
            display_fill_rect(x, y, i % 4 == 0 ? 2 : 1,
                              i % 4 == 0 ? 2 : 1, color);
        }
        display_fill_circle(195, 62, 13, DISPLAY_CREAM);
        display_fill_circle(201, 57, 12, palette->sky_middle);
    } else if (game->scene == 3) {
        for (uint8_t i = 0; i < 9; ++i) {
            int x = (i * 41 + (int)(game->world_distance * 0.45f)) % 260 - 10;
            int y = 45 + (i * 23) % 108;
            display_fill_rect(x, y, 3, 2, DISPLAY_PINK);
            display_pixel(x + 3, y - 1, DISPLAY_CREAM);
        }
    }
}

static void draw_background(const flappy_game_t *game, uint32_t now_ms)
{
    const flappy_palette_t *palette =
        &s_palettes[game->scene % FLAPPY_SCENE_COUNT];
    display_clear(palette->sky_top);
    display_fill_rect(0, FLAPPY_SKY_TOP, DISPLAY_WIDTH, 48,
                      palette->sky_middle);
    display_fill_rect(0, 78, DISPLAY_WIDTH, 62,
                      palette->sky_bottom);
    draw_scene_details(game, palette);
    int cloud = (int)(game->world_distance * 0.25f) % 280;
    for (int i = 0; i < 4; ++i) {
        int x = 230 - cloud + i * 74;
        x %= 280;
        if (x < 0) {
            x += 280;
        }
        x -= 20;
        int y = 56 + (i % 2) * 24;
        display_fill_rect(x, y, 35, 7, palette->cloud);
        display_fill_circle(x + 10, y + 3, 6, palette->cloud);
        display_fill_circle(x + 23, y + 2, 5, palette->cloud);
    }
    for (int i = 0; i < 5; ++i) {
        int x = 260 - ((int)game->world_distance / 3 + i * 58) % 310;
        display_fill_circle(x, 151, 34 + i * 3, palette->hill);
    }
    display_fill_rect(0, FLAPPY_GROUND_Y, DISPLAY_WIDTH,
                      DISPLAY_HEIGHT - FLAPPY_GROUND_Y, palette->ground);
    display_fill_rect(0, FLAPPY_GROUND_Y, DISPLAY_WIDTH, 4,
                      palette->ground_edge);
    int stripe = (int)game->world_distance % 22;
    for (int x = -stripe; x < DISPLAY_WIDTH; x += 22) {
        display_fill_rect(x, FLAPPY_GROUND_Y + 9, 11, 3,
                          palette->ground_stripe);
    }
    (void)now_ms;
}

static void draw_player(const flappy_game_t *game, uint32_t now_ms)
{
    const sprite_image_t *sprite =
        &g_sprites_dino[game->avatar_path][game->avatar_stage];
    int x = (int)FLAPPY_PLAYER_X;
    int y = (int)game->player_y;
    int wing = (int)(sinf((float)now_ms / 65.0f) * 4.0f);
    if (game->boost_active) {
        for (int i = 0; i < 3; ++i) {
            display_fill_rect(x - 22 - i * 8, y - 4 + i * 6,
                              7, 2,
                              i == 0 ? DISPLAY_YELLOW : DISPLAY_CREAM);
        }
    }
    if (game->dash_active) {
        for (int i = 0; i < 6; ++i) {
            display_fill_rect(x - 20 - i * 7, y - 8 + (i % 3) * 8,
                              11, 2,
                              i % 2 == 0 ? DISPLAY_WHITE : DISPLAY_YELLOW);
        }
    }
    display_fill_circle(x - 8, y + wing, 5, DISPLAY_CREAM);
    display_line(x - 12, y + wing, x - 17, y - 4 + wing,
                 DISPLAY_ORANGE);
    display_sprite_sized(sprite, x - 12, y - 13, 27, 27);
    if (game->velocity < -30.0f) {
        display_fill_circle(x - 16, y + 11, 2, DISPLAY_YELLOW);
        display_fill_circle(x - 12, y + 14, 1, DISPLAY_MINT);
    }
}

void flappy_game_draw(const flappy_game_t *game, uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    draw_background(game, now_ms);
    for (size_t i = 0; i < FLAPPY_GATE_COUNT; ++i) {
        if (game->gates[i].active) {
            draw_gate(&game->gates[i], now_ms);
        }
    }
    for (size_t i = 0; i < FLAPPY_HAZARD_COUNT; ++i) {
        if (game->hazards[i].active) {
            draw_horizontal_hazard(&game->hazards[i], now_ms);
        }
    }
    draw_player(game, now_ms);

    display_fill_rect(0, 0, DISPLAY_WIDTH, FLAPPY_SKY_TOP, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_FLAPPY), DISPLAY_YELLOW, 1);
    char text[32];
    snprintf(text, sizeof(text), "%s %lu", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score);
    display_text_right(231, 7, text, DISPLAY_WHITE, 1);
    if (game->scene_flash_ms > 0) {
        display_fill_rect(0, FLAPPY_SKY_TOP, DISPLAY_WIDTH, 3,
                          DISPLAY_WHITE);
    }

    if (!game->running && !game->complete) {
        display_round_rect(38, 73, 164, 53, 7, DISPLAY_NAVY);
        display_text_center(120, 87, i18n_text(I18N_FLAPPY_READY),
                            DISPLAY_YELLOW, 1);
        display_text_center(
            120, 107,
            i18n_text(APP_COMPACT_INPUT ? I18N_FLAPPY_READY_COMPACT
                                        : I18N_FLAPPY_READY_NORMAL),
            DISPLAY_WHITE, 1);
    }
    if (game->paused && !game->complete) {
        display_round_rect(47, 86, 146, 42, 7, DISPLAY_NAVY);
        display_text_center(120, 99, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    }
    if (game->complete) {
        display_fill_rect(28, 68, 184, 101, DISPLAY_NAVY);
        display_rect(31, 71, 178, 95, DISPLAY_CORAL);
        display_text_center(120, 81,
                            i18n_text(game->victory ? I18N_WIN : I18N_LOSE),
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL,
                            1);
        snprintf(text, sizeof(text), "%s %lu", i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 104, text, DISPLAY_WHITE, 1);
        display_text_center(120, 126,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 147,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t flappy_game_result(const flappy_game_t *game)
{
    if (game == NULL) {
        return (game_result_t){0};
    }
    int score = (int)game->score * 180 +
                (int)(game->elapsed_ms / 250u);
    return (game_result_t){
        .score = score,
        .coins = 1 + (int)(game->score / 2u),
        .happiness = 45 + (int)(game->score * 8u),
        .energy = -105,
        .strength = 8 + (int)(game->score / 2u),
        .health = 3,
        .victory = game->victory,
    };
}
