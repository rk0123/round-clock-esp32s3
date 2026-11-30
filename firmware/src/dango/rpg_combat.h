#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"
#include "weapon.h"

uint16_t rpg_combat_player_max_hp(const pet_state_t *pet);
uint16_t rpg_combat_player_max_mana(const pet_state_t *pet);
uint16_t rpg_combat_enemy_max_hp(uint8_t map, uint8_t pet_stage,
                                 bool boss, uint8_t cleared_camps);
uint16_t rpg_combat_enemy_attack(uint8_t map, uint8_t pet_stage,
                                 bool boss, uint8_t cleared_camps);
uint16_t rpg_combat_enemy_defense(uint8_t map, bool boss,
                                  uint8_t cleared_camps);
uint16_t rpg_combat_player_atb_rate(const pet_state_t *pet);
uint16_t rpg_combat_enemy_atb_rate(uint8_t map, bool boss);
uint16_t rpg_combat_basic_damage(const pet_state_t *pet, pet_weapon_t weapon,
                                 uint16_t enemy_defense, uint8_t variance);
uint16_t rpg_combat_wind_damage(const pet_state_t *pet, pet_weapon_t weapon,
                                uint8_t skill_level, bool spell_charm,
                                uint16_t enemy_defense);
uint16_t rpg_combat_thunder_damage(const pet_state_t *pet,
                                   pet_weapon_t weapon,
                                   uint8_t skill_level, bool spell_charm,
                                   uint16_t enemy_defense);
uint16_t rpg_combat_enemy_damage(uint16_t base_attack, bool boss,
                                 uint8_t boss_phase, bool charged,
                                 uint8_t armor, bool guarding);
