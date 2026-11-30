#pragma once

#include <stdbool.h>

#include "dango_pet.h"
#include "weather.h"

void app_weather_init(void);
void app_weather_refresh(bool announce);
const weather_state_t *app_weather_current(void);
const weather_pet_effect_t *app_weather_pet_effect(void);
bool app_weather_blocks_travel(void);
void app_weather_adjust_travel_reward(pet_game_reward_t *reward);
