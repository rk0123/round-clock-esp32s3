#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "dango_pet.h"

/* 每日任务目标次数：喂食 3 次、清洁 2 次、游玩 2 局。 */
#define PET_DAILY_FEED_TARGET   3
#define PET_DAILY_CLEAN_TARGET  2
#define PET_DAILY_PLAY_TARGET   2
/* 完成全部每日目标时发放的基础金币奖励。 */
#define PET_DAILY_REWARD_COINS  30

void pet_profile_new(pet_profile_t *profile, pet_path_t path, uint32_t seed);
bool pet_profile_valid(const pet_profile_t *profile);
void pet_profile_rollover(pet_profile_t *profile, uint32_t day_key);
bool pet_profile_record_care(pet_profile_t *profile, pet_state_t *pet,
                             pet_profile_care_t care, uint32_t day_key,
                             uint8_t period);
bool pet_profile_record_food(pet_profile_t *profile, pet_state_t *pet,
                             bool preferred, uint32_t day_key,
                             uint8_t period);
bool pet_profile_record_game(pet_profile_t *profile, pet_state_t *pet,
                             uint8_t game_index, bool explore,
                             uint32_t day_key, uint8_t period);
bool pet_profile_daily_ready(const pet_profile_t *profile);
bool pet_profile_claim_daily(pet_profile_t *profile, pet_state_t *pet,
                             uint32_t day_key);
uint8_t pet_profile_care_level(const pet_profile_t *profile);
uint8_t pet_profile_play_level(const pet_profile_t *profile);
uint8_t pet_profile_explore_level(const pet_profile_t *profile,
                                  const pet_state_t *pet);
uint8_t pet_profile_skill_bonus_percent(uint8_t level);
