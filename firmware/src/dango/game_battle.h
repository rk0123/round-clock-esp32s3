#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

typedef enum {
    BATTLE_PHASE_CHARGE = 0,
    BATTLE_PHASE_PLAYER_ATTACK,
    BATTLE_PHASE_ENEMY_WINDUP,
    BATTLE_PHASE_ENEMY_ATTACK,
    BATTLE_PHASE_FINISHED,
} battle_phase_t;

typedef struct {
    battle_phase_t phase;
    float marker;
    float marker_speed;
    float target_center;
    float target_width;
    uint16_t player_hp;
    uint16_t enemy_hp;
    uint16_t max_player_hp;
    uint16_t max_enemy_hp;
    uint16_t strength_bonus;
    uint16_t turn;
    uint16_t total_damage;
    uint8_t weapon_kind;
    uint8_t weapon_uses;
    uint32_t phase_timer_ms;
    uint32_t best;
    uint8_t enemy_kind;
    bool guarding;
    bool victory;
    bool complete;
    bool exit_requested;
    bool new_best;
} battle_game_t;

void battle_game_start(battle_game_t *game, uint16_t strength,
                       uint8_t weapon_kind, uint8_t weapon_bonus,
                       uint32_t best_score);
void battle_game_update(battle_game_t *game, uint32_t elapsed_ms);
bool battle_game_handle_key(battle_game_t *game, input_key_t key);
void battle_game_draw(const battle_game_t *game, uint32_t now_ms);
game_result_t battle_game_result(const battle_game_t *game);
