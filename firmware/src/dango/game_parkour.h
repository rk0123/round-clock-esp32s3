#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* A small fixed pool keeps the endless runner deterministic in RAM use. */
#define PARKOUR_ENTITY_POOL 18

typedef enum {
    PARKOUR_PHASE_MAP_SELECT = 0,
    PARKOUR_PHASE_RUNNING,
} parkour_phase_t;

typedef enum {
    PARKOUR_MAP_BAMBOO = 0,
    PARKOUR_MAP_DESERT,
    PARKOUR_MAP_FROST,
    PARKOUR_MAP_RUINS,
    PARKOUR_MAP_COUNT,
} parkour_map_t;

typedef enum {
    PARKOUR_ENTITY_ROCK = 0,
    PARKOUR_ENTITY_HURDLE,
    PARKOUR_ENTITY_ARCH,
    PARKOUR_ENTITY_COIN,
} parkour_entity_type_t;

typedef enum {
    PARKOUR_ACTION_NONE = 0,
    PARKOUR_ACTION_JUMP,
    PARKOUR_ACTION_SLIDE,
} parkour_action_t;

typedef struct {
    float y;
    uint8_t lane;
    uint8_t type;
    uint8_t variant;
    bool active;
} parkour_entity_t;

typedef struct {
    parkour_entity_t entities[PARKOUR_ENTITY_POOL];
    float player_x;
    float speed;
    float distance_remainder;
    uint32_t random_state;
    uint32_t elapsed_ms;
    uint32_t distance_units;
    uint32_t score;
    uint32_t coins_collected;
    uint32_t spawn_elapsed_ms;
    uint32_t next_spawn_ms;
    uint32_t action_elapsed_ms;
    uint32_t invulnerable_ms;
    uint32_t coin_sound_cooldown_ms;
    uint32_t jump_grace_ms;
    uint8_t phase;
    uint8_t map_index;
    uint8_t lane;
    uint8_t lives;
    uint8_t action;
    uint8_t avatar_path;
    uint8_t avatar_stage;
    bool paused;
    bool game_over;
    bool exit_requested;
    bool jump_button_was_down;
    bool suppress_jump_release;
    bool first_pattern_spawned;
} parkour_game_t;

void parkour_game_start(parkour_game_t *game, uint8_t avatar_path,
                        uint8_t avatar_stage);
void parkour_game_update(parkour_game_t *game, uint32_t elapsed_ms);
bool parkour_game_handle_key(parkour_game_t *game, input_key_t key);
void parkour_game_draw(const parkour_game_t *game, uint32_t now_ms);
game_result_t parkour_game_result(const parkour_game_t *game);
