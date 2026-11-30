#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

#define FLAPPY_GATE_COUNT 4
#define FLAPPY_HAZARD_COUNT 1

typedef struct {
    float x;
    float gap_center;
    float base_gap_center;
    float gap_size;
    float motion_phase;
    float motion_speed;
    uint16_t pulse_timer_ms;
    uint8_t variant;
    bool moving;
    bool pulsing;
    bool dash_recharge_checked;
    bool scored;
    bool active;
} flappy_gate_t;

typedef struct {
    float x;
    float y;
    uint16_t warning_ms;
    uint8_t variant;
    bool active;
} flappy_hazard_t;

typedef struct {
    flappy_gate_t gates[FLAPPY_GATE_COUNT];
    flappy_hazard_t hazards[FLAPPY_HAZARD_COUNT];
    float player_y;
    float velocity;
    float speed;
    float world_distance;
    uint32_t elapsed_ms;
    uint32_t spawn_elapsed_ms;
    uint32_t hazard_spawn_elapsed_ms;
    uint32_t next_hazard_spawn_ms;
    uint32_t score;
    uint32_t best;
    uint32_t random_state;
    uint16_t scene_flash_ms;
    uint16_t dash_ms;
    uint16_t dash_cooldown_ms;
    uint8_t avatar_path;
    uint8_t avatar_stage;
    uint8_t scene;
    bool running;
    bool paused;
    bool complete;
    bool victory;
    bool exit_requested;
    bool flap_button_was_down;
    bool suppress_flap_release;
    bool boost_active;
    bool dash_active;
} flappy_game_t;

void flappy_game_start(flappy_game_t *game, uint8_t avatar_path,
                       uint8_t avatar_stage, uint32_t best_score);
void flappy_game_update(flappy_game_t *game, uint32_t elapsed_ms);
bool flappy_game_handle_key(flappy_game_t *game, input_key_t key);
void flappy_game_draw(const flappy_game_t *game, uint32_t now_ms);
game_result_t flappy_game_result(const flappy_game_t *game);
