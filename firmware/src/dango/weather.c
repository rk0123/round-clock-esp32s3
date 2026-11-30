#include "weather.h"

#include <stddef.h>

static uint32_t mix32(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16);
}

weather_season_t weather_season_from_month(int month)
{
    if (month >= 2 && month <= 4) {
        return WEATHER_SEASON_SPRING;
    }
    if (month >= 5 && month <= 7) {
        return WEATHER_SEASON_SUMMER;
    }
    if (month >= 8 && month <= 10) {
        return WEATHER_SEASON_AUTUMN;
    }
    return WEATHER_SEASON_WINTER;
}

void weather_state_init(weather_state_t *weather)
{
    if (weather == NULL) {
        return;
    }
    *weather = (weather_state_t){
        .season = WEATHER_SEASON_SPRING,
        .condition = WEATHER_CLEAR,
        .temperature_c = 18,
        .humidity = 55,
        .wind_level = 1,
    };
}

static weather_condition_t condition_for_roll(weather_season_t season,
                                               uint32_t roll)
{
    static const uint8_t weights[WEATHER_SEASON_COUNT]
                                [WEATHER_CONDITION_COUNT] = {
        {38, 26, 26, 10, 0},
        {46, 22, 16, 16, 0},
        {34, 29, 23, 9, 5},
        {25, 29, 11, 5, 30},
    };
    uint32_t total = 0;
    for (uint8_t i = 0; i < WEATHER_CONDITION_COUNT; ++i) {
        total += weights[season][i];
    }
    roll %= total;
    for (uint8_t i = 0; i < WEATHER_CONDITION_COUNT; ++i) {
        if (roll < weights[season][i]) {
            return (weather_condition_t)i;
        }
        roll -= weights[season][i];
    }
    return WEATHER_CLOUDY;
}

static int8_t temperature_for(weather_season_t season,
                              weather_condition_t condition,
                              uint8_t period, uint32_t seed)
{
    static const int8_t base[WEATHER_SEASON_COUNT] = {18, 29, 17, 5};
    static const int8_t condition_adjust[WEATHER_CONDITION_COUNT] = {
        2, 0, -3, -4, -5,
    };
    static const int8_t period_adjust[8] = {
        -3, -3, 0, 3, 4, 2, -1, -3,
    };
    int value = base[season] + condition_adjust[condition] +
                period_adjust[period] + (int)(seed % 5u) - 2;
    if (value < -12) {
        value = -12;
    } else if (value > 40) {
        value = 40;
    }
    return (int8_t)value;
}

static uint8_t humidity_for(weather_condition_t condition, uint32_t seed)
{
    static const uint8_t base[WEATHER_CONDITION_COUNT] = {
        42, 58, 82, 92, 74,
    };
    int value = base[condition] + (int)((seed >> 8) % 15u) - 7;
    if (value < 20) {
        value = 20;
    } else if (value > 99) {
        value = 99;
    }
    return (uint8_t)value;
}

static uint8_t wind_for(weather_condition_t condition, uint32_t seed)
{
    static const uint8_t base[WEATHER_CONDITION_COUNT] = {1, 1, 2, 4, 3};
    uint8_t value = (uint8_t)(base[condition] + (seed >> 16) % 2u);
    return value > 5 ? 5 : value;
}

static bool apply_sample(weather_state_t *weather, weather_season_t season,
                         uint32_t sample_key, uint8_t period,
                         bool clock_synced)
{
    if (weather->valid && weather->sample_key == sample_key &&
        weather->season == season) {
        return false;
    }

    uint32_t seed = mix32(sample_key ^
                          ((uint32_t)season * 0x9E3779B9u) ^
                          0x57454154u);
    weather->season = season;
    weather->condition = condition_for_roll(season, seed & 0xFFu);
    weather->temperature_c =
        temperature_for(season, weather->condition, period, seed >> 8);
    weather->humidity = humidity_for(weather->condition, seed);
    weather->wind_level = wind_for(weather->condition, seed);
    weather->sample_key = sample_key;
    weather->clock_synced = clock_synced;
    weather->valid = true;
    return true;
}

bool weather_state_update(weather_state_t *weather, const struct tm *local_time)
{
    if (weather == NULL || local_time == NULL ||
        local_time->tm_mon < 0 || local_time->tm_mon > 11 ||
        local_time->tm_hour < 0 || local_time->tm_hour > 23) {
        return false;
    }

    weather_season_t season =
        weather_season_from_month(local_time->tm_mon);
    uint8_t period = (uint8_t)(local_time->tm_hour / 3);
    uint32_t sample_key =
        ((uint32_t)(local_time->tm_year + 1900) << 16) |
        ((uint32_t)(local_time->tm_yday & 0x1FF) << 3) |
        period;
    return apply_sample(weather, season, sample_key, period, true);
}

bool weather_state_update_offline(weather_state_t *weather, uint32_t now_ms)
{
    if (weather == NULL) {
        return false;
    }
    const uint32_t period_ms = 20u * 60u * 1000u;
    uint32_t period = now_ms / period_ms;
    uint32_t sample_key = 0x80000000u | period;
    return apply_sample(weather, WEATHER_SEASON_SPRING, sample_key,
                        (uint8_t)(now_ms / period_ms % 8u), false);
}

void weather_state_effect(const weather_state_t *weather,
                          weather_pet_effect_t *effect)
{
    if (effect == NULL) {
        return;
    }
    *effect = (weather_pet_effect_t){
        .hunger_percent = 100,
        .happiness_percent = 100,
        .energy_percent = 100,
        .hygiene_percent = 100,
        .health_recovery_percent = 100,
    };
    if (weather == NULL || !weather->valid) {
        return;
    }

    switch (weather->condition) {
    case WEATHER_CLEAR:
        effect->hunger_percent = 95;
        effect->happiness_percent = 95;
        effect->energy_percent = 95;
        effect->hygiene_percent = 95;
        effect->health_recovery_percent = 115;
        break;
    case WEATHER_CLOUDY:
        break;
    case WEATHER_RAIN:
        effect->hunger_percent = 115;
        effect->happiness_percent = 125;
        effect->energy_percent = 115;
        effect->hygiene_percent = 135;
        effect->health_recovery_percent = 65;
        break;
    case WEATHER_STORM:
        effect->hunger_percent = 130;
        effect->happiness_percent = 150;
        effect->energy_percent = 135;
        effect->hygiene_percent = 160;
        effect->health_recovery_percent = 25;
        break;
    case WEATHER_SNOW:
        effect->hunger_percent = 125;
        effect->happiness_percent = 120;
        effect->energy_percent = 130;
        effect->hygiene_percent = 110;
        effect->health_recovery_percent = 70;
        break;
    default:
        break;
    }

    if (weather->season == WEATHER_SEASON_SUMMER &&
        weather->condition == WEATHER_CLEAR) {
        effect->hunger_percent += 10;
        effect->energy_percent += 10;
    } else if (weather->season == WEATHER_SEASON_WINTER) {
        effect->hunger_percent += 10;
        effect->energy_percent += 5;
    }
}

bool weather_is_precipitation(const weather_state_t *weather)
{
    return weather != NULL &&
           (weather->condition == WEATHER_RAIN ||
            weather->condition == WEATHER_STORM ||
            weather->condition == WEATHER_SNOW);
}

bool weather_is_severe(const weather_state_t *weather)
{
    return weather != NULL && weather->condition == WEATHER_STORM;
}

bool weather_blocks_travel(const weather_state_t *weather)
{
    return weather_is_severe(weather);
}
