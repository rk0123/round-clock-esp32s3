#include "weapon.h"

#include <stddef.h>

static const uint8_t s_max_durability[PET_WEAPON_COUNT] = {
    0, 12, 20, 30, 45,
};

static const uint8_t s_attack_bonus[PET_WEAPON_COUNT] = {
    0, 5, 10, 17, 25,
};

static const uint16_t s_price[PET_WEAPON_COUNT] = {
    0, 30, 80, 180, 0,
};

static uint8_t weapon_bit(pet_weapon_t weapon)
{
    return weapon > PET_WEAPON_NONE && weapon < PET_WEAPON_COUNT
               ? (uint8_t)(1u << weapon) : 0;
}

void weapon_state_default(weapon_state_t *state)
{
    if (state == NULL) {
        return;
    }
    *state = (weapon_state_t){0};
}

bool weapon_state_valid(const weapon_state_t *state)
{
    if (state == NULL || state->equipped >= PET_WEAPON_COUNT ||
        (state->owned_mask & (uint8_t)~0x1Eu) != 0) {
        return false;
    }
    for (uint8_t weapon = PET_WEAPON_BUBBLE_WAND;
         weapon < PET_WEAPON_COUNT; ++weapon) {
        uint8_t bit = weapon_bit((pet_weapon_t)weapon);
        if (state->durability[weapon] > weapon_max_durability((pet_weapon_t)weapon)) {
            return false;
        }
        bool owned = (state->owned_mask & bit) != 0;
        if (!owned && state->durability[weapon] != 0) {
            return false;
        }
        if (owned && state->durability[weapon] == 0 &&
            (pet_weapon_t)weapon != PET_WEAPON_ANCIENT_FANG) {
            return false;
        }
    }
    if (state->equipped != PET_WEAPON_NONE &&
        (!weapon_is_owned(state, (pet_weapon_t)state->equipped) ||
         state->durability[state->equipped] == 0)) {
        return false;
    }
    return true;
}

bool weapon_is_special(pet_weapon_t weapon)
{
    return weapon == PET_WEAPON_ANCIENT_FANG;
}

bool weapon_is_owned(const weapon_state_t *state, pet_weapon_t weapon)
{
    return state != NULL && weapon > PET_WEAPON_NONE &&
           weapon < PET_WEAPON_COUNT &&
           (state->owned_mask & weapon_bit(weapon)) != 0;
}

uint8_t weapon_attack_bonus(pet_weapon_t weapon)
{
    return weapon < PET_WEAPON_COUNT ? s_attack_bonus[weapon] : 0;
}

uint8_t weapon_max_durability(pet_weapon_t weapon)
{
    return weapon < PET_WEAPON_COUNT ? s_max_durability[weapon] : 0;
}

uint16_t weapon_price(pet_weapon_t weapon)
{
    return weapon < PET_WEAPON_COUNT ? s_price[weapon] : 0;
}

weapon_result_t weapon_buy(weapon_state_t *state, pet_weapon_t weapon,
                           uint16_t *coins)
{
    if (state == NULL || coins == NULL || weapon <= PET_WEAPON_NONE ||
        weapon >= PET_WEAPON_COUNT) {
        return WEAPON_RESULT_UNLOCK_ONLY;
    }
    if (weapon == PET_WEAPON_ANCIENT_FANG) {
        return WEAPON_RESULT_UNLOCK_ONLY;
    }
    if (weapon_is_owned(state, weapon)) {
        return weapon_equip(state, weapon);
    }
    uint16_t price = weapon_price(weapon);
    if (*coins < price) {
        return WEAPON_RESULT_NOT_ENOUGH;
    }
    *coins -= price;
    state->owned_mask |= weapon_bit(weapon);
    state->durability[weapon] = weapon_max_durability(weapon);
    state->equipped = (uint8_t)weapon;
    return WEAPON_RESULT_OK;
}

weapon_result_t weapon_equip(weapon_state_t *state, pet_weapon_t weapon)
{
    if (!weapon_is_owned(state, weapon)) {
        return WEAPON_RESULT_NOT_OWNED;
    }
    if (state->durability[weapon] == 0) {
        return WEAPON_RESULT_BROKEN;
    }
    state->equipped = (uint8_t)weapon;
    return WEAPON_RESULT_OK;
}

pet_weapon_t weapon_unlock(weapon_state_t *state, pet_weapon_t weapon)
{
    if (state == NULL || weapon <= PET_WEAPON_NONE ||
        weapon >= PET_WEAPON_COUNT || weapon_is_owned(state, weapon)) {
        return PET_WEAPON_NONE;
    }
    state->owned_mask |= weapon_bit(weapon);
    state->durability[weapon] = weapon_max_durability(weapon);
    if (state->equipped == PET_WEAPON_NONE) {
        state->equipped = (uint8_t)weapon;
    }
    return weapon;
}

pet_weapon_t weapon_use_durability(weapon_state_t *state, uint8_t uses)
{
    if (state == NULL || state->equipped <= PET_WEAPON_NONE ||
        state->equipped >= PET_WEAPON_COUNT || uses == 0) {
        return PET_WEAPON_NONE;
    }
    pet_weapon_t weapon = (pet_weapon_t)state->equipped;
    uint8_t durability = state->durability[weapon];
    durability = durability > uses ? (uint8_t)(durability - uses) : 0;
    state->durability[weapon] = durability;
    if (durability > 0) {
        return PET_WEAPON_NONE;
    }
    state->equipped = PET_WEAPON_NONE;
    if (!weapon_is_special(weapon)) {
        state->owned_mask &= (uint8_t)~weapon_bit(weapon);
    }
    return weapon;
}

weapon_result_t weapon_repair(weapon_state_t *state, pet_weapon_t weapon,
                              uint16_t *coins, uint16_t *crystals)
{
    if (state == NULL || coins == NULL || crystals == NULL ||
        !weapon_is_special(weapon)) {
        return WEAPON_RESULT_UNLOCK_ONLY;
    }
    if (!weapon_is_owned(state, weapon)) {
        return WEAPON_RESULT_NOT_OWNED;
    }
    if (state->durability[weapon] > 0) {
        return WEAPON_RESULT_NOT_DAMAGED;
    }
    if (*coins < WEAPON_SPECIAL_REPAIR_COINS) {
        return WEAPON_RESULT_NOT_ENOUGH;
    }
    if (*crystals < WEAPON_SPECIAL_REPAIR_CRYSTALS) {
        return WEAPON_RESULT_NO_MATERIAL;
    }
    *coins = (uint16_t)(*coins - WEAPON_SPECIAL_REPAIR_COINS);
    *crystals =
        (uint16_t)(*crystals - WEAPON_SPECIAL_REPAIR_CRYSTALS);
    state->durability[weapon] = weapon_max_durability(weapon);
    return WEAPON_RESULT_OK;
}
