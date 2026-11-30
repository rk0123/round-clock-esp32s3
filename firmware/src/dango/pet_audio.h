#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

typedef enum {
    PET_VOICE_HELLO = 0,
    PET_VOICE_HAPPY,
    PET_VOICE_LOVE,
    PET_VOICE_HUNGRY,
    PET_VOICE_TIRED,
    PET_VOICE_SICK,
    PET_VOICE_EAT,
    PET_VOICE_CLEAN,
    PET_VOICE_SLEEP,
    PET_VOICE_WAKE,
    PET_VOICE_GRUMPY,
    PET_VOICE_EVOLVE,
    PET_VOICE_TRAVEL,
    PET_VOICE_RETURN,
    PET_VOICE_SNORE,
    PET_VOICE_INTERACT_HEAD,
    PET_VOICE_INTERACT_CHIN,
    PET_VOICE_INTERACT_BELLY,
    PET_VOICE_INTERACT_TOY,
    PET_VOICE_INTERACT_HUG,
    PET_VOICE_COUNT,
} pet_voice_t;

void pet_audio_reset(void);
void pet_audio_play(pet_voice_t voice);
void pet_audio_update_home(const pet_state_t *pet, uint32_t now_ms,
                           bool allowed,
                           uint32_t *speech_until_ms);
