#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BATTLE_AI_ATTACK = 0,
    BATTLE_AI_SKILL,
    BATTLE_AI_ITEM,
    BATTLE_AI_GUARD,
    BATTLE_AI_ESCAPE,
    BATTLE_AI_ACTION_COUNT,
} battle_ai_action_t;

typedef struct {
    uint16_t player_hp;
    uint16_t player_max_hp;
    uint16_t player_mana;
    uint16_t player_max_mana;
    uint16_t enemy_hp;
    uint16_t enemy_max_hp;
    uint16_t player_atb;
    uint16_t enemy_atb;
    uint8_t boss_phase;
    uint8_t turn;
    uint8_t potions;
    uint8_t ethers;
    bool boss_charge;
    bool boss_battle;
    bool can_skill;
} battle_ai_context_t;

battle_ai_action_t battle_ai_advise(const battle_ai_context_t *context);
const char *battle_ai_action_name(battle_ai_action_t action);
