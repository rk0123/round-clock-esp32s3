#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
    AUDIO_FX_CLICK = 0,
    AUDIO_FX_CONFIRM,
    AUDIO_FX_CANCEL,
    AUDIO_FX_HAPPY,
    AUDIO_FX_ALERT,
    AUDIO_FX_HATCH,
    AUDIO_FX_HIT,
    AUDIO_FX_WIN,
    AUDIO_FX_LOSE,
    AUDIO_FX_BATTLE_START,
    AUDIO_FX_SKILL,
    AUDIO_FX_HEAL,
    AUDIO_FX_GUARD,
    AUDIO_FX_PET_HELLO,
    AUDIO_FX_PET_HAPPY,
    AUDIO_FX_PET_LOVE,
    AUDIO_FX_PET_HUNGRY,
    AUDIO_FX_PET_TIRED,
    AUDIO_FX_PET_SICK,
    AUDIO_FX_PET_EAT,
    AUDIO_FX_PET_CLEAN,
    AUDIO_FX_PET_SLEEP,
    AUDIO_FX_PET_WAKE,
    AUDIO_FX_PET_GRUMPY,
    AUDIO_FX_PET_EVOLVE,
    AUDIO_FX_PET_TRAVEL,
    AUDIO_FX_PET_RETURN,
    AUDIO_FX_PET_SNORE,
    AUDIO_FX_COIN,
    AUDIO_FX_PINBALL_LAUNCH,
    AUDIO_FX_PINBALL_BUMPER,
    AUDIO_FX_PINBALL_TARGET,
    AUDIO_FX_PINBALL_DRAIN,
    AUDIO_FX_FLAPPY_FLAP,
    AUDIO_FX_FLAPPY_SCORE,
    AUDIO_FX_FLAPPY_CRASH,
    AUDIO_FX_DIVINATION_SHAKE,
    AUDIO_FX_DIVINATION_REVEAL,
    AUDIO_FX_DIVINATION_COIN,
    AUDIO_FX_DIVINATION_DICE,
    AUDIO_FX_SURVIVOR_SHOOT,
    AUDIO_FX_SURVIVOR_HIT,
    AUDIO_FX_SURVIVOR_UPGRADE,
    AUDIO_FX_SURVIVOR_WAVE,
    AUDIO_FX_SURVIVOR_BOSS,
} audio_fx_t;

typedef enum {
    AUDIO_BGM_NONE = 0,
    AUDIO_BGM_RPG_MISTWOOD,
    AUDIO_BGM_RPG_CRYSTAL,
    AUDIO_BGM_RPG_CLOUD,
    AUDIO_BGM_RPG_EMBER,
    AUDIO_BGM_RPG_DESERT,
    AUDIO_BGM_RPG_ABYSS,
    AUDIO_BGM_RPG_BOSS,
} audio_bgm_t;

esp_err_t audio_init(bool enabled);
void audio_set_enabled(bool enabled);
bool audio_enabled(void);
void audio_set_volume(uint8_t percent);
uint8_t audio_volume(void);
void audio_play(audio_fx_t effect);
void audio_play_pcm16le(const uint8_t *samples, size_t sample_count,
                        uint32_t sample_rate);
void audio_set_bgm(audio_bgm_t bgm);
void audio_stop_bgm(void);
void audio_play_tone(uint16_t frequency_hz, uint16_t duration_ms);
void audio_shutdown(void);
