#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 环形平台池让玩法逻辑无限延伸，同时保持固定内存占用。 */
#define JUMP_PLATFORM_POOL    16
/* 始终在当前平台前方预生成 6 台，给玩家足够观察空间。 */
#define JUMP_GENERATED_AHEAD  6

typedef enum {
    JUMP_PLATFORM_STANDARD = 0,
    JUMP_PLATFORM_MOVING,
    JUMP_PLATFORM_FRAGILE,
    JUMP_PLATFORM_BOUNCY,
} jump_platform_type_t;

typedef struct {
    float x;
    float y;
    float width;
    float base_x;
    float phase;
    float movement_amplitude;
    uint32_t sequence;
    uint8_t type;
    bool active;
    bool has_coin;
    bool coin_collected;
} jump_platform_t;

typedef struct {
    jump_platform_t platforms[JUMP_PLATFORM_POOL];
    float player_x;
    float player_y;
    float jump_start_x;
    float jump_start_y;
    float jump_end_x;
    float jump_end_y;
    float camera_x;
    float aim_distance;
    float jump_power;
    float bouncy_bonus;
    uint32_t current_sequence;
    uint32_t landing_sequence;
    uint32_t generated_through;
    uint32_t random_state;
    uint32_t elapsed_ms;
    uint32_t charge_ms;
    uint32_t jump_elapsed_ms;
    uint32_t jump_duration_ms;
    uint32_t platform_elapsed_ms;
    uint32_t platform_limit_ms;
    uint32_t score;
    uint32_t best;
    uint32_t coins_collected;
    uint32_t perfect_combo;
    uint32_t best_combo;
    uint8_t avatar_path;
    uint8_t avatar_stage;
    uint8_t lives;
    uint8_t respawns;
    bool grounded;
    bool charging;
    bool jumping;
    bool paused;
    bool game_over;
    bool exit_requested;
    bool new_best;
} jump_game_t;

typedef struct {
    bool charge;
} jump_controls_t;

void jump_game_start(jump_game_t *game, uint32_t best_score,
                     uint8_t avatar_path, uint8_t avatar_stage);
void jump_game_update(jump_game_t *game, uint32_t elapsed_ms);
void jump_game_update_controls(jump_game_t *game, uint32_t elapsed_ms,
                               jump_controls_t controls);
bool jump_game_handle_key(jump_game_t *game, input_key_t key);
void jump_game_draw(const jump_game_t *game, uint32_t now_ms);
game_result_t jump_game_result(const jump_game_t *game);
