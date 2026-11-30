#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

typedef enum {
    PET_CAREER_NONE = 0,
    PET_CAREER_EXPLORER,
    PET_CAREER_CHEF,
    PET_CAREER_ARTIST,
    PET_CAREER_MEDIC,
    PET_CAREER_ATHLETE,
    PET_CAREER_SCHOLAR,
    PET_CAREER_COUNT,
} pet_career_t;

/* 职业和熟练度打包在 pet->accessories 高位，避免升级宠物主存档结构。 */
/* 职业类型从 bit7 开始，占 3 位。 */
#define PET_CAREER_SHIFT      7u
#define PET_CAREER_MASK       0x0380u
/* 职业熟练度从 bit10 开始，占 6 位。 */
#define PET_CAREER_XP_SHIFT   10u
#define PET_CAREER_XP_MASK    0xFC00u
/* 6 位熟练度计数器的最大值。 */
#define PET_CAREER_XP_MAX     63u

pet_career_t pet_career_get(const pet_state_t *pet);
bool pet_career_available(const pet_state_t *pet);
bool pet_career_assign(pet_state_t *pet, pet_career_t career,
                       bool reset_mastery);
uint8_t pet_career_mastery(const pet_state_t *pet);
uint8_t pet_career_level(const pet_state_t *pet);
uint8_t pet_career_next_level_mastery(const pet_state_t *pet);
uint8_t pet_career_bonus_percent(const pet_state_t *pet);
void pet_career_add_mastery(pet_state_t *pet, uint8_t amount);
