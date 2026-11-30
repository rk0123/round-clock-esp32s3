#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

#define PET_MOOD_COMBO_WINDOW_MS   (10u * 60u * 1000u)
#define PET_MOOD_COMBO_COOLDOWN_MS (30u * 60u * 1000u)
#define PET_MOOD_COMBO_HAPPINESS   35u

#define PET_AUTO_PLAY_HAPPINESS    30u
#define PET_AUTO_PLAY_MIN_HAPPINESS 350u
#define PET_AUTO_PLAY_MIN_HUNGER   500u
#define PET_AUTO_PLAY_MIN_HYGIENE  500u
#define PET_AUTO_PLAY_MIN_HEALTH   500u
#define PET_AUTO_PLAY_MIN_ENERGY   300u
#define PET_AUTO_PLAY_DELAY_MIN_MS  (30u * 60u * 1000u)
#define PET_AUTO_PLAY_DELAY_SPAN_MS (30u * 60u * 1000u)

typedef enum {
    PET_MOOD_ACTION_FEED = 1u << 0,
    PET_MOOD_ACTION_CLEAN = 1u << 1,
    PET_MOOD_ACTION_PLAY = 1u << 2,
} pet_mood_action_t;

typedef struct {
    uint32_t window_started_ms;
    uint32_t last_reward_ms;
    uint8_t action_mask;
    bool has_rewarded;
} pet_mood_combo_state_t;

void pet_mood_combo_default(pet_mood_combo_state_t *combo);
bool pet_mood_combo_record(pet_mood_combo_state_t *combo, pet_state_t *pet,
                           pet_mood_action_t action, uint32_t now_ms);
bool pet_auto_play_eligible(const pet_state_t *pet);
uint16_t pet_auto_play(pet_state_t *pet);
