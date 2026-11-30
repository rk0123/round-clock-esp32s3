#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* The compact table uses fixed geometry so physics and rendering stay cheap. */
#define PINBALL_BUMPER_COUNT 5
#define PINBALL_TARGET_COUNT 3
#define PINBALL_TRAIL_COUNT 5

typedef enum {
    PINBALL_PHASE_READY = 0,
    PINBALL_PHASE_PLAYING,
    PINBALL_PHASE_BALL_WAIT,
    PINBALL_PHASE_GAME_OVER,
} pinball_phase_t;

typedef struct {
    float x;
    float y;
    float radius;
    uint16_t flash_ms;
} pinball_bumper_t;

typedef struct {
    float ball_x;
    float ball_y;
    float ball_vx;
    float ball_vy;
    float trail_x[PINBALL_TRAIL_COUNT];
    float trail_y[PINBALL_TRAIL_COUNT];
    pinball_bumper_t bumpers[PINBALL_BUMPER_COUNT];
    uint32_t random_state;
    uint32_t elapsed_ms;
    uint32_t score;
    uint32_t launch_charge_ms;
    uint32_t ball_wait_ms;
    uint32_t bumper_sound_cooldown_ms;
    uint16_t target_reset_ms;
    uint16_t targets_mask;
    uint16_t multiplier;
    uint16_t banks_completed;
    uint8_t phase;
    uint8_t balls_remaining;
    bool launch_was_down;
    bool launch_entered_playfield;
    bool left_flipper_up;
    bool right_flipper_up;
    bool left_flip_requested;
    bool right_flip_requested;
    bool paused;
    bool game_over;
    bool exit_requested;
} pinball_game_t;

void pinball_game_start(pinball_game_t *game);
void pinball_game_update(pinball_game_t *game, uint32_t elapsed_ms);
bool pinball_game_handle_key(pinball_game_t *game, input_key_t key);
void pinball_game_draw(const pinball_game_t *game, uint32_t now_ms);
game_result_t pinball_game_result(const pinball_game_t *game);
