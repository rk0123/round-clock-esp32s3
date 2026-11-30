#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef enum {
    WEATHER_SEASON_SPRING = 0,
    WEATHER_SEASON_SUMMER,
    WEATHER_SEASON_AUTUMN,
    WEATHER_SEASON_WINTER,
    WEATHER_SEASON_COUNT,
} weather_season_t;

typedef enum {
    WEATHER_CLEAR = 0,
    WEATHER_CLOUDY,
    WEATHER_RAIN,
    WEATHER_STORM,
    WEATHER_SNOW,
    WEATHER_CONDITION_COUNT,
} weather_condition_t;

typedef struct {
    weather_season_t season;
    weather_condition_t condition;
    int8_t temperature_c;
    uint8_t humidity;
    uint8_t wind_level;
    uint32_t sample_key;
    bool valid;
    bool clock_synced;
} weather_state_t;

typedef struct {
    uint16_t hunger_percent;
    uint16_t happiness_percent;
    uint16_t energy_percent;
    uint16_t hygiene_percent;
    uint16_t health_recovery_percent;
} weather_pet_effect_t;

void weather_state_init(weather_state_t *weather);
bool weather_state_update(weather_state_t *weather, const struct tm *local_time);
bool weather_state_update_offline(weather_state_t *weather, uint32_t now_ms);
void weather_state_effect(const weather_state_t *weather,
                          weather_pet_effect_t *effect);
bool weather_is_precipitation(const weather_state_t *weather);
bool weather_is_severe(const weather_state_t *weather);
bool weather_blocks_travel(const weather_state_t *weather);
weather_season_t weather_season_from_month(int month);
