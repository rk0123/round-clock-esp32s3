#include "rpg_combat.h"

static uint8_t safe_map(uint8_t map)
{
    return map < RPG_MAP_COUNT ? map : 0;
}

static uint8_t safe_stage(uint8_t stage)
{
    return stage <= PET_STAGE_ADULT ? stage : PET_STAGE_BABY;
}

static uint8_t safe_camp_rank(uint8_t cleared_camps)
{
    return cleared_camps > 5 ? 5 : cleared_camps;
}

static uint8_t skill_value(uint8_t level)
{
    return level < 1 ? 1 : level > 5 ? 5 : level;
}

static uint16_t after_defense(int raw, uint16_t defense)
{
    int damage = raw - (int)defense;
    if (damage < 1) {
        damage = 1;
    } else if (damage > UINT16_MAX) {
        damage = UINT16_MAX;
    }
    return (uint16_t)damage;
}

uint16_t rpg_combat_player_max_hp(const pet_state_t *pet)
{
    if (pet == NULL) {
        return 1;
    }
    uint32_t hp = 150u + pet->health / 5u + pet->strength / 14u;
    return hp > UINT16_MAX ? UINT16_MAX : (uint16_t)hp;
}

uint16_t rpg_combat_player_max_mana(const pet_state_t *pet)
{
    if (pet == NULL) {
        return 1;
    }
    int perception = pet->profile.personality.perception;
    uint32_t mana = 45u + pet->happiness / 24u +
                    (perception > 0 ? (uint16_t)perception / 80u : 0u);
    return mana > UINT16_MAX ? UINT16_MAX : (uint16_t)mana;
}

uint16_t rpg_combat_enemy_max_hp(uint8_t map, uint8_t pet_stage,
                                 bool boss, uint8_t cleared_camps)
{
    uint8_t current_map = safe_map(map);
    uint8_t stage = safe_stage(pet_stage);
    uint8_t rank = boss ? 0 : safe_camp_rank(cleared_camps);
    uint32_t hp = boss
                      ? 220u + current_map * 52u + stage * 58u
                      : 75u + current_map * 28u + stage * 20u +
                            rank * 15u;
    return hp > UINT16_MAX ? UINT16_MAX : (uint16_t)hp;
}

uint16_t rpg_combat_enemy_attack(uint8_t map, uint8_t pet_stage,
                                 bool boss, uint8_t cleared_camps)
{
    uint8_t current_map = safe_map(map);
    uint8_t stage = safe_stage(pet_stage);
    uint8_t rank = boss ? 0 : safe_camp_rank(cleared_camps);
    uint32_t attack = boss
                          ? 32u + current_map * 7u + stage * 9u
                          : 12u + current_map * 4u + stage * 4u +
                                rank * 2u;
    return attack > UINT16_MAX ? UINT16_MAX : (uint16_t)attack;
}

uint16_t rpg_combat_enemy_defense(uint8_t map, bool boss,
                                  uint8_t cleared_camps)
{
    uint8_t rank = boss ? 0 : safe_camp_rank(cleared_camps);
    return (uint16_t)(4u + safe_map(map) * 3u / 2u +
                      (boss ? 8u : rank / 2u));
}

uint16_t rpg_combat_player_atb_rate(const pet_state_t *pet)
{
    if (pet == NULL) {
        return 100;
    }
    int perception = pet->profile.personality.perception;
    uint32_t rate = 135u + safe_stage(pet->stage) * 15u +
                    pet->strength / 24u +
                    (perception > 0 ? (uint16_t)perception / 240u : 0u);
    return rate > UINT16_MAX ? UINT16_MAX : (uint16_t)rate;
}

uint16_t rpg_combat_enemy_atb_rate(uint8_t map, bool boss)
{
    return (uint16_t)(120u + safe_map(map) * 8u + (boss ? 30u : 0u));
}

uint16_t rpg_combat_basic_damage(const pet_state_t *pet, pet_weapon_t weapon,
                                 uint16_t enemy_defense, uint8_t variance)
{
    if (pet == NULL) {
        return 1;
    }
    int raw = 12 + pet->strength / 36 +
              safe_stage(pet->stage) * 3 +
              weapon_attack_bonus(weapon) + variance % 7u;
    return after_defense(raw, enemy_defense);
}

uint16_t rpg_combat_wind_damage(const pet_state_t *pet, pet_weapon_t weapon,
                                uint8_t skill_level, bool spell_charm,
                                uint16_t enemy_defense)
{
    if (pet == NULL) {
        return 1;
    }
    int perception = pet->profile.personality.perception;
    int focus = pet->strength;
    if (perception > focus) {
        focus = perception;
    }
    int raw = 18 + skill_value(skill_level) * 7 +
              safe_stage(pet->stage) * 4 + focus / 24 +
              weapon_attack_bonus(weapon) +
              (spell_charm ? 6 : 0);
    return after_defense(raw, enemy_defense / 2u);
}

uint16_t rpg_combat_thunder_damage(const pet_state_t *pet,
                                   pet_weapon_t weapon,
                                   uint8_t skill_level, bool spell_charm,
                                   uint16_t enemy_defense)
{
    if (pet == NULL) {
        return 1;
    }
    int raw = 30 + skill_value(skill_level) * 9 +
              pet->strength / 24 + safe_stage(pet->stage) * 4 +
              weapon_attack_bonus(weapon) +
              (spell_charm ? 6 : 0);
    return after_defense(raw, enemy_defense / 2u);
}

uint16_t rpg_combat_enemy_damage(uint16_t base_attack, bool boss,
                                 uint8_t boss_phase, bool charged,
                                 uint8_t armor, bool guarding)
{
    int damage = base_attack;
    if (boss) {
        uint8_t phase = boss_phase < 1 ? 1u : boss_phase > 3 ? 3u : boss_phase;
        damage += (int)(phase - 1u) * 8;
        if (charged) {
            damage = phase >= 3 ? damage * 5 / 2 : damage * 2;
        }
    }
    if (armor == 1) {
        damage = damage * 4 / 5;
    } else if (armor == 2) {
        damage = damage * 2 / 3;
    } else if (armor == 3) {
        damage /= 2;
    }
    if (guarding) {
        damage /= 2;
    }
    return damage < 1 ? 1u :
           damage > UINT16_MAX ? UINT16_MAX : (uint16_t)damage;
}
