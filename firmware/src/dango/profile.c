#include "profile.h"

#include <stddef.h>

#include "food.h"
#include "personality.h"

static uint16_t clamp_stat(int value)
{
    if (value < 0) {
        return 0;
    }
    return value > (int)PET_STAT_MAX ? PET_STAT_MAX : (uint16_t)value;
}

static uint32_t next_random(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return *seed;
}

static uint8_t level_for_points(uint32_t points, const uint16_t thresholds[4])
{
    uint8_t level = 1;
    for (uint8_t i = 0; i < 4; ++i) {
        if (points >= thresholds[i]) {
            level = (uint8_t)(i + 2);
        }
    }
    return level;
}

static void mark_active_day(pet_profile_t *profile, uint32_t day_key)
{
    if (day_key == 0 || profile->last_active_day == day_key) {
        return;
    }
    if (profile->last_active_day != 0 &&
        day_key == profile->last_active_day + 1u) {
        if (profile->streak_days < UINT8_MAX) {
            ++profile->streak_days;
        }
    } else {
        profile->streak_days = 1;
    }
    profile->last_active_day = day_key;
}

void pet_profile_new(pet_profile_t *profile, pet_path_t path, uint32_t seed)
{
    if (profile == NULL) {
        return;
    }
    if (seed == 0) {
        seed = 0xC0FFEEu + (uint32_t)path * 7919u;
    }
    *profile = (pet_profile_t){
        .bond = 100,
        .favorite_food = (uint8_t)(next_random(&seed) % PET_FOOD_COUNT),
        .favorite_game = (uint8_t)(next_random(&seed) % 12u),
        .favorite_period = (uint8_t)(next_random(&seed) % 3u),
        .seed = seed,
    };
    personality_init(&profile->personality, path, seed);
}

bool pet_profile_valid(const pet_profile_t *profile)
{
    return profile != NULL &&
           profile->favorite_food < PET_FOOD_COUNT &&
           profile->favorite_game < 12 &&
           profile->favorite_period < 3 &&
           personality_valid(&profile->personality) &&
           profile->bond <= PET_STAT_MAX;
}

void pet_profile_rollover(pet_profile_t *profile, uint32_t day_key)
{
    if (profile == NULL || day_key == 0 || profile->day_key == day_key) {
        return;
    }
    profile->day_key = day_key;
    profile->daily_feed = 0;
    profile->daily_clean = 0;
    profile->daily_play = 0;
    profile->daily_claimed = false;
}

static bool record_care(pet_profile_t *profile, pet_state_t *pet,
                        pet_profile_care_t care, uint32_t day_key,
                        uint8_t period, bool favorite)
{
    if (profile == NULL || pet == NULL) {
        return false;
    }
    pet_profile_rollover(profile, day_key);
    mark_active_day(profile, day_key);

    uint8_t care_level = pet_profile_care_level(profile);
    if (profile->care_actions < UINT16_MAX) {
        ++profile->care_actions;
    }
    profile->bond = (uint16_t)(profile->bond + 2u + care_level / 2u +
                               (favorite ? 4u : 0u));
    if (profile->bond > PET_STAT_MAX) {
        profile->bond = PET_STAT_MAX;
    }
    if (period == profile->favorite_period &&
        profile->routine_points <= UINT16_MAX - 6u) {
        profile->routine_points += 6;
    }
    if (favorite) {
        pet->happiness = clamp_stat((int)pet->happiness + 30);
        pet->care_score = clamp_stat((int)pet->care_score + 2);
    }
    if (care == PET_PROFILE_CARE_MEAL || care == PET_PROFILE_CARE_SNACK) {
        if (profile->daily_feed < UINT8_MAX) {
            ++profile->daily_feed;
        }
    } else if (care == PET_PROFILE_CARE_CLEAN &&
               profile->daily_clean < UINT8_MAX) {
        ++profile->daily_clean;
    }
    personality_record_care(&profile->personality, care, favorite);
    return favorite;
}

bool pet_profile_record_care(pet_profile_t *profile, pet_state_t *pet,
                             pet_profile_care_t care, uint32_t day_key,
                             uint8_t period)
{
    return record_care(profile, pet, care, day_key, period, false);
}

bool pet_profile_record_food(pet_profile_t *profile, pet_state_t *pet,
                             bool preferred, uint32_t day_key,
                             uint8_t period)
{
    return record_care(profile, pet, PET_PROFILE_CARE_MEAL, day_key,
                       period, preferred);
}

bool pet_profile_record_game(pet_profile_t *profile, pet_state_t *pet,
                             uint8_t game_index, bool explore,
                             uint32_t day_key, uint8_t period)
{
    if (profile == NULL || pet == NULL) {
        return false;
    }
    pet_profile_rollover(profile, day_key);
    mark_active_day(profile, day_key);

    bool favorite = game_index < 12 && profile->favorite_game == game_index;
    if (profile->games_played < UINT16_MAX) {
        ++profile->games_played;
    }
    if (explore && profile->explore_runs < UINT16_MAX) {
        ++profile->explore_runs;
    }
    profile->bond = (uint16_t)(profile->bond + 2u + (favorite ? 5u : 0u));
    if (profile->bond > PET_STAT_MAX) {
        profile->bond = PET_STAT_MAX;
    }
    if (period == profile->favorite_period &&
        profile->routine_points <= UINT16_MAX - 4u) {
        profile->routine_points += 4;
    }
    if (profile->daily_play < UINT8_MAX) {
        ++profile->daily_play;
    }
    if (favorite) {
        pet->happiness = clamp_stat((int)pet->happiness + 25);
    }
    personality_record_game(&profile->personality, game_index, explore);
    return favorite;
}

bool pet_profile_daily_ready(const pet_profile_t *profile)
{
    return profile != NULL && !profile->daily_claimed &&
           profile->daily_feed >= PET_DAILY_FEED_TARGET &&
           profile->daily_clean >= PET_DAILY_CLEAN_TARGET &&
           profile->daily_play >= PET_DAILY_PLAY_TARGET;
}

bool pet_profile_claim_daily(pet_profile_t *profile, pet_state_t *pet,
                             uint32_t day_key)
{
    if (profile == NULL || pet == NULL) {
        return false;
    }
    pet_profile_rollover(profile, day_key);
    if (!pet_profile_daily_ready(profile)) {
        return false;
    }
    profile->daily_claimed = true;
    profile->bond = (uint16_t)(profile->bond + 15u);
    if (profile->bond > PET_STAT_MAX) {
        profile->bond = PET_STAT_MAX;
    }
    pet->coins = (uint16_t)(pet->coins > UINT16_MAX - PET_DAILY_REWARD_COINS
                                ? UINT16_MAX
                                : pet->coins + PET_DAILY_REWARD_COINS);
    pet->care_score = clamp_stat((int)pet->care_score + 20);
    pet->happiness = clamp_stat((int)pet->happiness + 50);
    return true;
}

uint8_t pet_profile_care_level(const pet_profile_t *profile)
{
    static const uint16_t thresholds[4] = {10, 30, 60, 100};
    return profile == NULL ? 1
                           : level_for_points(profile->care_actions, thresholds);
}

uint8_t pet_profile_play_level(const pet_profile_t *profile)
{
    static const uint16_t thresholds[4] = {5, 15, 30, 50};
    return profile == NULL ? 1
                           : level_for_points(profile->games_played, thresholds);
}

uint8_t pet_profile_explore_level(const pet_profile_t *profile,
                                  const pet_state_t *pet)
{
    static const uint16_t thresholds[4] = {20, 60, 140, 260};
    if (profile == NULL || pet == NULL) {
        return 1;
    }
    uint32_t points = (uint32_t)profile->explore_runs * 10u + pet->seeds_found;
    return level_for_points(points, thresholds);
}

uint8_t pet_profile_skill_bonus_percent(uint8_t level)
{
    return level <= 1 ? 100 : (uint8_t)(100u + (level - 1u) * 5u);
}
