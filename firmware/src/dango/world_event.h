#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "dango_pet.h"
#include "weather.h"

typedef enum {
    WORLD_EVENT_SNACK_RAIN = 0,
    WORLD_EVENT_STRAY_EGG,
    WORLD_EVENT_RIVAL,
    WORLD_EVENT_LOST_CARDS,
    WORLD_EVENT_MUSIC_FESTIVAL,
    WORLD_EVENT_TREASURE_MAP,
    WORLD_EVENT_CLOUD_TRIAL,
    WORLD_EVENT_STAR_FISHING,
    WORLD_EVENT_BURIED_MAP,
    WORLD_EVENT_HIDDEN_GROVE,
    WORLD_EVENT_STORM,
    WORLD_EVENT_MERCHANT,
    WORLD_EVENT_ANCIENT_BOSS,
    WORLD_EVENT_SPRING_PICNIC,
    WORLD_EVENT_FIREFLY_NIGHT,
    WORLD_EVENT_HARVEST_RACE,
    WORLD_EVENT_SNOW_SPIRIT,
    WORLD_EVENT_COUNT,
} world_event_type_t;

typedef enum {
    WORLD_EVENT_OUTCOME_NONE = 0,
    WORLD_EVENT_OUTCOME_DINO,
    WORLD_EVENT_OUTCOME_TRAIN,
    WORLD_EVENT_OUTCOME_BATTLE,
    WORLD_EVENT_OUTCOME_MEMORY,
    WORLD_EVENT_OUTCOME_RHYTHM,
    WORLD_EVENT_OUTCOME_JUMP,
    WORLD_EVENT_OUTCOME_FISH,
    WORLD_EVENT_OUTCOME_DIG,
    WORLD_EVENT_OUTCOME_EXPLORE,
    WORLD_EVENT_OUTCOME_SNACK,
    WORLD_EVENT_OUTCOME_BOSS,
    WORLD_EVENT_OUTCOME_PARKOUR,
} world_event_outcome_t;

typedef struct {
    world_event_type_t type;
    uint32_t next_event_ms;
    uint32_t offer_started_ms;
    uint32_t offer_deadline_ms;
    uint32_t seed;
    bool active;
} world_event_manager_t;

void world_event_manager_init(world_event_manager_t *manager, uint32_t now_ms);
void world_event_manager_delay(world_event_manager_t *manager, uint32_t now_ms,
                               uint32_t delay_ms);
bool world_event_update(world_event_manager_t *manager, uint32_t now_ms,
                        const pet_state_t *pet,
                        const weather_state_t *weather, bool allowed);
world_event_outcome_t world_event_accept(world_event_manager_t *manager,
                                         pet_state_t *pet, uint32_t now_ms,
                                         const char **toast);
const char *world_event_reject(world_event_manager_t *manager, pet_state_t *pet,
                               uint32_t now_ms);
const char *world_event_title(world_event_type_t type);
const char *world_event_description(world_event_type_t type);
const char *world_event_result_text(world_event_type_t type, bool accepted);
world_event_outcome_t world_event_outcome_for_type(world_event_type_t type);
pet_stage_t world_event_min_stage(world_event_type_t type);
int world_event_add_completion_reward(world_event_type_t type,
                                      const game_result_t *result,
                                      pet_game_reward_t *reward);
uint32_t world_event_remaining_ms(const world_event_manager_t *manager, uint32_t now_ms);
