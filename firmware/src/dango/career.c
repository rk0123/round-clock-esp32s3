#include "career.h"

#include <stddef.h>

pet_career_t pet_career_get(const pet_state_t *pet)
{
    if (pet == NULL) {
        return PET_CAREER_NONE;
    }
    uint8_t career =
        (pet->accessories & PET_CAREER_MASK) >> PET_CAREER_SHIFT;
    return career < PET_CAREER_COUNT
               ? (pet_career_t)career : PET_CAREER_NONE;
}

bool pet_career_available(const pet_state_t *pet)
{
    return pet != NULL && pet->stage >= PET_STAGE_CHILD;
}

bool pet_career_assign(pet_state_t *pet, pet_career_t career,
                       bool reset_mastery)
{
    if (pet == NULL || !pet_career_available(pet) ||
        career >= PET_CAREER_COUNT) {
        return false;
    }
    pet_career_t current = pet_career_get(pet);
    pet->accessories =
        (uint16_t)((pet->accessories & ~PET_CAREER_MASK) |
                   ((uint16_t)career << PET_CAREER_SHIFT));
    if (current != career || reset_mastery) {
        pet->accessories &= (uint16_t)~PET_CAREER_XP_MASK;
    }
    return true;
}

uint8_t pet_career_mastery(const pet_state_t *pet)
{
    if (pet == NULL || pet_career_get(pet) == PET_CAREER_NONE) {
        return 0;
    }
    return (uint8_t)((pet->accessories & PET_CAREER_XP_MASK) >>
                     PET_CAREER_XP_SHIFT);
}

uint8_t pet_career_level(const pet_state_t *pet)
{
    if (pet_career_get(pet) == PET_CAREER_NONE) {
        return 0;
    }
    uint8_t mastery = pet_career_mastery(pet);
    if (mastery >= 56) {
        return 5;
    }
    if (mastery >= 36) {
        return 4;
    }
    if (mastery >= 20) {
        return 3;
    }
    if (mastery >= 8) {
        return 2;
    }
    return 1;
}

uint8_t pet_career_next_level_mastery(const pet_state_t *pet)
{
    static const uint8_t thresholds[] = {8, 20, 36, 56};
    uint8_t mastery = pet_career_mastery(pet);
    for (size_t i = 0; i < sizeof(thresholds) / sizeof(thresholds[0]); ++i) {
        if (mastery < thresholds[i]) {
            return thresholds[i];
        }
    }
    return 0;
}

uint8_t pet_career_bonus_percent(const pet_state_t *pet)
{
    uint8_t level = pet_career_level(pet);
    return level == 0 ? 0 : (uint8_t)(4u + level * 4u);
}

void pet_career_add_mastery(pet_state_t *pet, uint8_t amount)
{
    if (pet == NULL || pet_career_get(pet) == PET_CAREER_NONE ||
        amount == 0) {
        return;
    }
    uint16_t mastery =
        pet_career_mastery(pet) + amount;
    if (mastery > PET_CAREER_XP_MAX) {
        mastery = PET_CAREER_XP_MAX;
    }
    pet->accessories =
        (uint16_t)((pet->accessories & ~PET_CAREER_XP_MASK) |
                   (mastery << PET_CAREER_XP_SHIFT));
}
