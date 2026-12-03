#include "pet_interaction.h"

#include <stddef.h>

static uint16_t clamp_value(int value)
{
    if (value < 0) {
        return 0;
    }
    return value > (int)PET_STAT_MAX ? PET_STAT_MAX : (uint16_t)value;
}

static uint8_t comfort_limit(const pet_state_t *pet)
{
    int16_t energy_axis = pet->profile.personality.energy;
    if (energy_axis > 250) {
        return 4;
    }
    if (energy_axis < -250) {
        return 2;
    }
    return 3;
}

void pet_interaction_runtime_reset(pet_interaction_runtime_t *runtime)
{
    if (runtime != NULL) {
        *runtime = (pet_interaction_runtime_t){0};
    }
}

uint8_t pet_interaction_combo(const pet_interaction_runtime_t *runtime,
                              uint32_t now_ms)
{
    if (runtime == NULL || runtime->last_ms == 0 ||
        now_ms - runtime->last_ms >= PET_INTERACTION_REPEAT_WINDOW_MS) {
        return 0;
    }
    return runtime->repeat_count;
}

pet_interaction_result_t pet_interaction_apply(
    pet_state_t *pet, pet_interaction_type_t type,
    pet_interaction_runtime_t *runtime, uint32_t now_ms)
{
    if (pet == NULL || runtime == NULL || type >= PET_INTERACTION_COUNT) {
        return PET_INTERACTION_REFUSED;
    }
    if (pet->asleep) {
        return PET_INTERACTION_ASLEEP;
    }
    if (pet_is_hospitalized(pet)) {
        return PET_INTERACTION_HOSPITALIZED;
    }
    if (pet->stage == PET_STAGE_EGG) {
        return PET_INTERACTION_REFUSED;
    }
    if (runtime->last_ms != 0 &&
        now_ms - runtime->last_ms < PET_INTERACTION_COOLDOWN_MS) {
        return PET_INTERACTION_COOLDOWN;
    }

    bool same = runtime->last_ms != 0 &&
                now_ms - runtime->last_ms < PET_INTERACTION_REPEAT_WINDOW_MS &&
                runtime->last_type == (uint8_t)type;
    uint8_t count = same ? (uint8_t)(runtime->repeat_count + 1u) : 1u;
    if (same && count > comfort_limit(pet)) {
        runtime->repeat_count = 0;
        runtime->last_ms = now_ms;
        return PET_INTERACTION_OVERSTIMULATED;
    }

    int happiness = 0;
    int health = 0;
    int energy = 0;
    int strength = 0;
    int care = 2;

    switch (type) {
    case PET_INTERACTION_HEAD:
        happiness = 34;
        if (pet->path == PET_PATH_CARING) {
            happiness += 10;
        }
        if (pet->profile.personality.energy > 200) {
            happiness += 5;
        }
        break;
    case PET_INTERACTION_CHIN:
        happiness = 30;
        energy = 8;
        if (pet->profile.personality.perception > 200) {
            happiness += 8;
        }
        break;
    case PET_INTERACTION_BELLY:
        if (pet->hunger < 180) {
            return PET_INTERACTION_NEED_FOOD;
        }
        if (pet->hunger > 900) {
            return PET_INTERACTION_FULL;
        }
        happiness = 25;
        health = 4;
        break;
    case PET_INTERACTION_TOY:
        if (pet->sick || pet->frailty_seconds > 0) {
            return PET_INTERACTION_REFUSED;
        }
        if (pet->energy < 60) {
            return PET_INTERACTION_TOO_TIRED;
        }
        happiness = 75;
        energy = -35;
        strength = 5;
        care = 3;
        if (pet->path == PET_PATH_BATTLE) {
            happiness += 10;
        }
        break;
    case PET_INTERACTION_HUG:
        happiness = 32;
        health = 7;
        energy = 5;
        if (pet->sick || pet->frailty_seconds > 0) {
            happiness += 15;
            health += 6;
        }
        break;
    default:
        return PET_INTERACTION_REFUSED;
    }

    pet->happiness = clamp_value((int)pet->happiness + happiness);
    pet->health = clamp_value((int)pet->health + health);
    pet->energy = clamp_value((int)pet->energy + energy);
    pet->strength = clamp_value((int)pet->strength + strength);
    pet->care_score = clamp_value((int)pet->care_score + care);
    runtime->last_type = (uint8_t)type;
    runtime->repeat_count = count;
    runtime->last_ms = now_ms;
    return PET_INTERACTION_OK;
}
