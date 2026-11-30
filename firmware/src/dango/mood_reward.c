#include "mood_reward.h"

#include <stddef.h>

#define PET_MOOD_ACTION_ALL \
    (PET_MOOD_ACTION_FEED | PET_MOOD_ACTION_CLEAN | PET_MOOD_ACTION_PLAY)

static uint16_t add_stat(uint16_t value, uint16_t amount)
{
    return value > PET_STAT_MAX - amount
               ? PET_STAT_MAX : (uint16_t)(value + amount);
}

void pet_mood_combo_default(pet_mood_combo_state_t *combo)
{
    if (combo != NULL) {
        *combo = (pet_mood_combo_state_t){0};
    }
}

bool pet_mood_combo_record(pet_mood_combo_state_t *combo, pet_state_t *pet,
                           pet_mood_action_t action, uint32_t now_ms)
{
    if (combo == NULL || pet == NULL ||
        (action != PET_MOOD_ACTION_FEED &&
         action != PET_MOOD_ACTION_CLEAN &&
         action != PET_MOOD_ACTION_PLAY)) {
        return false;
    }
    if (combo->has_rewarded &&
        now_ms - combo->last_reward_ms < PET_MOOD_COMBO_COOLDOWN_MS) {
        return false;
    }
    if (combo->action_mask == 0 ||
        now_ms - combo->window_started_ms >= PET_MOOD_COMBO_WINDOW_MS) {
        combo->window_started_ms = now_ms;
        combo->action_mask = 0;
    }

    combo->action_mask |= (uint8_t)action;
    if ((combo->action_mask & PET_MOOD_ACTION_ALL) != PET_MOOD_ACTION_ALL) {
        return false;
    }

    combo->action_mask = 0;
    combo->window_started_ms = 0;
    combo->last_reward_ms = now_ms;
    combo->has_rewarded = true;
    pet->happiness = add_stat(pet->happiness, PET_MOOD_COMBO_HAPPINESS);
    return true;
}

bool pet_auto_play_eligible(const pet_state_t *pet)
{
    return pet != NULL &&
           pet->stage >= PET_STAGE_BABY &&
           pet->stage <= PET_STAGE_ADULT &&
           !pet->asleep && !pet->sick && pet->frailty_seconds == 0 &&
           pet->happiness < PET_AUTO_PLAY_MIN_HAPPINESS &&
           pet->hunger >= PET_AUTO_PLAY_MIN_HUNGER &&
           pet->hygiene >= PET_AUTO_PLAY_MIN_HYGIENE &&
           pet->health >= PET_AUTO_PLAY_MIN_HEALTH &&
           pet->energy >= PET_AUTO_PLAY_MIN_ENERGY;
}

uint16_t pet_auto_play(pet_state_t *pet)
{
    if (!pet_auto_play_eligible(pet)) {
        return 0;
    }
    uint16_t before = pet->happiness;
    pet->happiness = add_stat(pet->happiness, PET_AUTO_PLAY_HAPPINESS);
    return (uint16_t)(pet->happiness - before);
}
