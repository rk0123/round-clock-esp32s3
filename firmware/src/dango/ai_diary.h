#pragma once

#include <stddef.h>
#include <stdint.h>

#include "farm.h"
#include "dango_pet.h"
#include "travel.h"
#include "weather.h"
#include "work.h"

void ai_diary_generate(const pet_state_t *pet,
                       const travel_state_t *travel,
                       const work_state_t *work,
                       const farm_state_t *farm,
                       const weather_state_t *weather,
                       uint32_t now_ms,
                       char *output, size_t output_size);
