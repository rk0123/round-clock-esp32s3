#pragma once

#include <stdint.h>

#include "dango_pet.h"

/* 连续互动计数窗口：12 秒内重复同类动作才累计连击。 */
#define PET_INTERACTION_REPEAT_WINDOW_MS 12000u
/* 单次互动后的输入冷却，防止同一按键被重复消费。 */
#define PET_INTERACTION_COOLDOWN_MS 350u

typedef enum {
    PET_INTERACTION_HEAD = 0,
    PET_INTERACTION_CHIN,
    PET_INTERACTION_BELLY,
    PET_INTERACTION_TOY,
    PET_INTERACTION_HUG,
    PET_INTERACTION_COUNT,
} pet_interaction_type_t;

typedef enum {
    PET_INTERACTION_OK = 0,
    PET_INTERACTION_ASLEEP,
    PET_INTERACTION_HOSPITALIZED,
    PET_INTERACTION_REFUSED,
    PET_INTERACTION_NEED_FOOD,
    PET_INTERACTION_FULL,
    PET_INTERACTION_TOO_TIRED,
    PET_INTERACTION_OVERSTIMULATED,
    PET_INTERACTION_COOLDOWN,
} pet_interaction_result_t;

typedef struct {
    uint32_t last_ms;
    uint8_t last_type;
    uint8_t repeat_count;
} pet_interaction_runtime_t;

pet_interaction_result_t pet_interaction_apply(
    pet_state_t *pet, pet_interaction_type_t type,
    pet_interaction_runtime_t *runtime, uint32_t now_ms);
uint8_t pet_interaction_combo(const pet_interaction_runtime_t *runtime,
                              uint32_t now_ms);
void pet_interaction_runtime_reset(pet_interaction_runtime_t *runtime);
