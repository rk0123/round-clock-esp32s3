#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t day_key;
    uint32_t online_seconds_today;
    uint32_t session_seconds;
    uint32_t last_session_seconds;
    uint32_t last_seen_epoch;
    uint16_t interactions_today;
    uint16_t session_interactions;
    uint16_t average_session_minutes;
    uint16_t average_away_minutes;
    uint16_t average_online_minutes;
    uint16_t average_interactions_per_hour;
    uint16_t completed_sessions;
    uint16_t sample_days;
} player_activity_state_t;

void player_activity_default(player_activity_state_t *activity);
bool player_activity_valid(const player_activity_state_t *activity);

/* Load-time reset keeps the last saved session without counting boot time twice. */
void player_activity_resume(player_activity_state_t *activity);
void player_activity_begin_session(player_activity_state_t *activity,
                                   uint32_t epoch);
void player_activity_tick(player_activity_state_t *activity,
                          uint32_t elapsed_seconds, uint32_t day_key);
void player_activity_note_interaction(player_activity_state_t *activity);
void player_activity_checkpoint(player_activity_state_t *activity,
                                uint32_t epoch);

uint16_t player_activity_rate_per_hour(
    const player_activity_state_t *activity);
uint8_t player_activity_level(const player_activity_state_t *activity);
uint32_t player_activity_recommended_crop_seconds(
    const player_activity_state_t *activity);
int16_t player_activity_bedtime_shift_minutes(
    const player_activity_state_t *activity);
int16_t player_activity_wake_shift_minutes(
    const player_activity_state_t *activity);
