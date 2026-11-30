#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

typedef enum {
    WORLD_BOSS_CHARGE = 0,
    WORLD_BOSS_PLAYER_HIT,
    WORLD_BOSS_TELEGRAPH,
    WORLD_BOSS_ENEMY_HIT,
    WORLD_BOSS_FINISHED,
} world_boss_phase_t;

typedef struct {
    world_boss_phase_t phase;
    float marker;
    float marker_speed;
    float target_center;
    float target_width;
    uint16_t boss_hp;
    uint16_t boss_max_hp;
    uint16_t player_hp;
    uint16_t player_max_hp;
    uint16_t player_damage;
    uint16_t ally_damage;
    uint16_t strength;
    uint16_t stage;
    uint32_t battle_ms;
    uint32_t phase_ms;
    uint32_t ally_ms;
    uint16_t ally_fx_ms;
    uint16_t ally_impact_ms;
    uint16_t ally_pending_damage;
    uint16_t boss_attack_pending_damage;
    uint16_t guard_cooldown_ms;
    uint32_t best;
    uint32_t seed;
    uint8_t weapon_kind;
    uint8_t weapon_uses;
    uint8_t ally_shot_index;
    bool ally_projectile_active;
    bool ally_impact_active;
    bool boss_attack_damage_applied;
    bool guarding;
    bool paused;
    bool complete;
    bool victory;
    bool exit_requested;
    bool new_best;
} world_boss_game_t;

void world_boss_game_start(world_boss_game_t *game, uint16_t stage,
                           uint16_t strength, uint8_t weapon_kind,
                           uint8_t weapon_bonus, uint32_t best_score);
void world_boss_game_update(world_boss_game_t *game, uint32_t elapsed_ms);
bool world_boss_game_handle_key(world_boss_game_t *game, input_key_t key);
void world_boss_game_draw(const world_boss_game_t *game, uint32_t now_ms);
game_result_t world_boss_game_result(const world_boss_game_t *game);
