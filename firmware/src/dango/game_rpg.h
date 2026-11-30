#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "input.h"
#include "dango_pet.h"
#include "weapon.h"

typedef enum {
    RPG_PHASE_WORLD = 0,
    RPG_PHASE_MESSAGE,
    RPG_PHASE_PACK,
    RPG_PHASE_BATTLE,
    RPG_PHASE_SKILLS,
    RPG_PHASE_ITEMS,
    RPG_PHASE_RESULT,
    RPG_PHASE_MAP_SELECT,
} rpg_phase_t;

typedef enum {
    RPG_COMMAND_ATTACK = 0,
    RPG_COMMAND_SKILL,
    RPG_COMMAND_ITEM,
    RPG_COMMAND_GUARD,
    RPG_COMMAND_ESCAPE,
    RPG_COMMAND_COUNT,
} rpg_command_t;

typedef enum {
    RPG_BATTLE_FX_NONE = 0,
    RPG_BATTLE_FX_START,
    RPG_BATTLE_FX_ATTACK,
    RPG_BATTLE_FX_WIND,
    RPG_BATTLE_FX_ICE,
    RPG_BATTLE_FX_THUNDER,
    RPG_BATTLE_FX_HEAL,
    RPG_BATTLE_FX_GUARD,
    RPG_BATTLE_FX_ENEMY_ATTACK,
    RPG_BATTLE_FX_BOSS_CHARGE,
    RPG_BATTLE_FX_VICTORY,
    RPG_BATTLE_FX_DEFEAT,
} rpg_battle_fx_t;

typedef struct {
    pet_rpg_state_t *save;
    pet_state_t *pet;
    weapon_state_t *weapon;
    uint32_t anim_ms;
    uint32_t battle_wait_ms;
    uint32_t battle_fx_ms;
    uint32_t rng;
    uint16_t player_atb;
    uint16_t enemy_atb;
    uint16_t player_atb_remainder;
    uint16_t enemy_atb_remainder;
    uint16_t player_atb_rate;
    uint16_t enemy_atb_rate;
    uint16_t player_hp;
    uint16_t player_max_hp;
    uint16_t player_mana;
    uint16_t player_max_mana;
    uint16_t enemy_hp;
    uint16_t enemy_max_hp;
    uint16_t enemy_attack;
    uint16_t enemy_defense;
    uint16_t battle_fx_value;
    uint8_t phase;
    uint8_t command_index;
    uint8_t pack_index;
    uint8_t skill_index;
    uint8_t map_select_index;
    uint8_t item_index;
    uint8_t battle_fx;
    uint8_t battle_target;
    uint8_t battle_is_boss;
    uint8_t battle_guarding;
    uint8_t battle_victory;
    uint8_t battle_escape;
    uint8_t enemy_pending_attack;
    uint8_t boss_phase;
    uint8_t boss_charge;
    uint8_t turn;
    uint8_t exit_requested;
    uint8_t intro_pending;
    uint8_t world_moving;
    int8_t world_facing_x;
    int8_t world_facing_y;
    float world_move_remainder_x;
    float world_move_remainder_y;
    uint16_t world_motion_ms;
    char message[96];
} rpg_game_t;

void rpg_game_start(rpg_game_t *game, pet_rpg_state_t *save, pet_state_t *pet,
                    weapon_state_t *weapon, uint32_t seed);
void rpg_game_update(rpg_game_t *game, uint32_t elapsed_ms);
bool rpg_game_handle_key(rpg_game_t *game, input_key_t key);
void rpg_game_draw(const rpg_game_t *game, uint32_t now_ms);
bool rpg_game_exit_requested(const rpg_game_t *game);
