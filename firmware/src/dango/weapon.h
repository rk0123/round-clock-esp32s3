#pragma once

#include <stdbool.h>
#include <stdint.h>

/* 特殊武器耐久归零后的修复成本：500 金币和 6 个月光晶。 */
#define WEAPON_SPECIAL_REPAIR_COINS    500u
#define WEAPON_SPECIAL_REPAIR_CRYSTALS 6u

typedef enum {
    PET_WEAPON_NONE = 0,
    PET_WEAPON_BUBBLE_WAND,
    PET_WEAPON_STAR_HAMMER,
    PET_WEAPON_RAINBOW_BLADE,
    PET_WEAPON_ANCIENT_FANG,
    PET_WEAPON_COUNT,
} pet_weapon_t;

typedef enum {
    WEAPON_RESULT_OK = 0,
    WEAPON_RESULT_NOT_ENOUGH,
    WEAPON_RESULT_NOT_OWNED,
    WEAPON_RESULT_UNLOCK_ONLY,
    WEAPON_RESULT_BROKEN,
    WEAPON_RESULT_NOT_DAMAGED,
    WEAPON_RESULT_NO_MATERIAL,
} weapon_result_t;

typedef struct {
    uint8_t owned_mask;
    uint8_t equipped;
    uint8_t durability[PET_WEAPON_COUNT];
} weapon_state_t;

void weapon_state_default(weapon_state_t *state);
bool weapon_state_valid(const weapon_state_t *state);
bool weapon_is_owned(const weapon_state_t *state, pet_weapon_t weapon);
bool weapon_is_special(pet_weapon_t weapon);
uint8_t weapon_attack_bonus(pet_weapon_t weapon);
uint8_t weapon_max_durability(pet_weapon_t weapon);
uint16_t weapon_price(pet_weapon_t weapon);
weapon_result_t weapon_buy(weapon_state_t *state, pet_weapon_t weapon,
                           uint16_t *coins);
weapon_result_t weapon_equip(weapon_state_t *state, pet_weapon_t weapon);
pet_weapon_t weapon_unlock(weapon_state_t *state, pet_weapon_t weapon);
pet_weapon_t weapon_use_durability(weapon_state_t *state, uint8_t uses);
weapon_result_t weapon_repair(weapon_state_t *state, pet_weapon_t weapon,
                              uint16_t *coins, uint16_t *crystals);
