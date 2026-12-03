#include "player_activity.h"

#include <stddef.h>
#include <string.h>

#define ACTIVITY_DAY_MINUTES 1440u
#define ACTIVITY_CROP_MIN_SECONDS (5u * 60u)
#define ACTIVITY_CROP_MAX_SECONDS (10u * 60u * 60u)

static uint32_t saturating_add_u32(uint32_t value, uint32_t amount)
{
    return amount > UINT32_MAX - value ? UINT32_MAX : value + amount;
}

static uint16_t saturating_add_u16(uint16_t value, uint16_t amount)
{
    return amount > UINT16_MAX - value ? UINT16_MAX : value + amount;
}

static uint16_t clamp_u16(uint32_t value, uint16_t maximum)
{
    return value > maximum ? maximum : (uint16_t)value;
}

static uint16_t exponential_average(uint16_t old_value, uint16_t new_value)
{
    if (old_value == 0) {
        return new_value;
    }
    return (uint16_t)(((uint32_t)old_value * 3u + new_value + 2u) / 4u);
}

static uint16_t daily_rate(const player_activity_state_t *activity)
{
    if (activity->online_seconds_today < 60u) {
        return 0;
    }
    uint32_t rate =
        (uint32_t)activity->interactions_today * 3600u /
        activity->online_seconds_today;
    return clamp_u16(rate, 240u);
}

static void roll_day(player_activity_state_t *activity, uint32_t day_key)
{
    if (activity == NULL || day_key == 0) {
        return;
    }
    if (activity->day_key == 0) {
        activity->day_key = day_key;
        return;
    }
    if (activity->day_key == day_key) {
        return;
    }

    uint16_t online_minutes =
        clamp_u16(activity->online_seconds_today / 60u, ACTIVITY_DAY_MINUTES);
    uint16_t interaction_rate = daily_rate(activity);
    if (online_minutes > 0 || activity->interactions_today > 0) {
        activity->average_online_minutes =
            exponential_average(activity->average_online_minutes,
                                online_minutes);
        activity->average_interactions_per_hour =
            exponential_average(activity->average_interactions_per_hour,
                                interaction_rate);
        if (activity->sample_days < UINT16_MAX) {
            ++activity->sample_days;
        }
    }
    activity->day_key = day_key;
    activity->online_seconds_today = 0;
    activity->interactions_today = 0;
}

void player_activity_default(player_activity_state_t *activity)
{
    if (activity != NULL) {
        memset(activity, 0, sizeof(*activity));
    }
}

bool player_activity_valid(const player_activity_state_t *activity)
{
    return activity != NULL &&
           activity->average_session_minutes <= ACTIVITY_DAY_MINUTES &&
           activity->average_online_minutes <= ACTIVITY_DAY_MINUTES &&
           activity->average_interactions_per_hour <= 240u;
}

void player_activity_resume(player_activity_state_t *activity)
{
    if (activity == NULL) {
        return;
    }
    activity->last_session_seconds = activity->session_seconds;
    activity->session_seconds = 0;
    activity->session_interactions = 0;
}

void player_activity_begin_session(player_activity_state_t *activity,
                                   uint32_t epoch)
{
    if (activity == NULL || epoch < 1700000000u) {
        return;
    }

    if (activity->last_session_seconds >= 60u) {
        uint32_t minutes = activity->last_session_seconds / 60u;
        activity->average_session_minutes =
            exponential_average(activity->average_session_minutes,
                                clamp_u16(minutes, ACTIVITY_DAY_MINUTES));
    }
    activity->last_session_seconds = 0;

    if (activity->last_seen_epoch >= 1700000000u &&
        epoch > activity->last_seen_epoch) {
        uint32_t away = epoch - activity->last_seen_epoch;
        if (activity->session_seconds < away) {
            away -= activity->session_seconds;
        }
        if (away >= 60u) {
            uint32_t minutes = away / 60u;
            activity->average_away_minutes =
                exponential_average(activity->average_away_minutes,
                                    clamp_u16(minutes, UINT16_MAX));
        }
    }

    activity->last_seen_epoch = epoch;
    activity->session_seconds = 0;
    activity->session_interactions = 0;
    if (activity->completed_sessions < UINT16_MAX) {
        ++activity->completed_sessions;
    }
}

void player_activity_tick(player_activity_state_t *activity,
                          uint32_t elapsed_seconds, uint32_t day_key)
{
    if (activity == NULL || elapsed_seconds == 0) {
        return;
    }
    roll_day(activity, day_key);
    activity->online_seconds_today =
        saturating_add_u32(activity->online_seconds_today, elapsed_seconds);
    activity->session_seconds =
        saturating_add_u32(activity->session_seconds, elapsed_seconds);
}

void player_activity_note_interaction(player_activity_state_t *activity)
{
    if (activity == NULL) {
        return;
    }
    activity->interactions_today =
        saturating_add_u16(activity->interactions_today, 1);
    activity->session_interactions =
        saturating_add_u16(activity->session_interactions, 1);
}

void player_activity_checkpoint(player_activity_state_t *activity,
                                uint32_t epoch)
{
    if (activity != NULL && epoch >= 1700000000u) {
        activity->last_seen_epoch = epoch;
    }
}

uint16_t player_activity_rate_per_hour(
    const player_activity_state_t *activity)
{
    if (activity == NULL) {
        return 0;
    }
    uint16_t rate = daily_rate(activity);
    if (activity->session_seconds >= 60u) {
        uint32_t session_rate =
            (uint32_t)activity->session_interactions * 3600u /
            activity->session_seconds;
        uint16_t current = clamp_u16(session_rate, 240u);
        rate = rate == 0 ? current : (uint16_t)((rate + current + 1u) / 2u);
    }
    return rate;
}

uint8_t player_activity_level(const player_activity_state_t *activity)
{
    if (activity == NULL) {
        return 50;
    }
    if (activity->average_session_minutes == 0 &&
        activity->session_seconds < 5u * 60u &&
        activity->average_away_minutes == 0 &&
        activity->interactions_today == 0 &&
        activity->average_interactions_per_hour == 0) {
        return 50;
    }
    int level = 50;
    uint32_t session_minutes =
        activity->average_session_minutes != 0
            ? activity->average_session_minutes
            : activity->session_seconds / 60u;
    if (session_minutes > 0) {
        level += ((int)session_minutes - 20) * 3 / 2;
    }
    int interaction_rate = player_activity_rate_per_hour(activity);
    level += (interaction_rate - 10) * 3 / 2;
    if (activity->average_away_minutes >= 12u * 60u) {
        level -= 12;
    } else if (activity->average_away_minutes > 0 &&
               activity->average_away_minutes <= 15u) {
        level += 8;
    }
    if (level < 0) {
        return 0;
    }
    return level > 100 ? 100 : (uint8_t)level;
}

uint32_t player_activity_recommended_crop_seconds(
    const player_activity_state_t *activity)
{
    if (activity == NULL) {
        return 30u * 60u;
    }
    uint32_t session_minutes =
        activity->average_session_minutes != 0
            ? activity->average_session_minutes
            : activity->session_seconds / 60u;
    uint32_t target = 30u * 60u;
    if (session_minutes >= 5u) {
        target = session_minutes * 45u;
        if (target < ACTIVITY_CROP_MIN_SECONDS) {
            target = ACTIVITY_CROP_MIN_SECONDS;
        } else if (target > 60u * 60u) {
            target = 60u * 60u;
        }
    }

    if (activity->average_away_minutes > 0) {
        uint32_t away_seconds =
            (uint32_t)activity->average_away_minutes * 60u;
        if (away_seconds < 10u * 60u && target > 10u * 60u) {
            target = 10u * 60u;
        } else if (away_seconds > target * 2u) {
            uint32_t return_target = away_seconds * 3u / 5u;
            if (return_target > ACTIVITY_CROP_MAX_SECONDS) {
                return_target = ACTIVITY_CROP_MAX_SECONDS;
            }
            if (return_target > target) {
                target = return_target;
            }
        }
    }

    uint16_t rate = player_activity_rate_per_hour(activity);
    if (rate >= 30u) {
        target = target * 3u / 4u;
    } else if (rate > 0 && rate <= 6u) {
        target = target * 5u / 4u;
    }
    if (target < ACTIVITY_CROP_MIN_SECONDS) {
        return ACTIVITY_CROP_MIN_SECONDS;
    }
    return target > ACTIVITY_CROP_MAX_SECONDS
               ? ACTIVITY_CROP_MAX_SECONDS : target;
}

int16_t player_activity_bedtime_shift_minutes(
    const player_activity_state_t *activity)
{
    int delta = (int)player_activity_level(activity) - 50;
    int shift = delta * 3 / 5;
    if (shift > 30) {
        shift = 30;
    } else if (shift < -30) {
        shift = -30;
    }
    return (int16_t)shift;
}

int16_t player_activity_wake_shift_minutes(
    const player_activity_state_t *activity)
{
    int delta = (int)player_activity_level(activity) - 50;
    int shift = -delta * 3 / 10;
    if (shift > 15) {
        shift = 15;
    } else if (shift < -15) {
        shift = -15;
    }
    return (int16_t)shift;
}
