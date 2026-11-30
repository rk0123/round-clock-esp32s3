#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "dango_pet.h"

/* 旅行目录容量：16 个目的地、3 种便当、每地 4 个照片/纪念品变体。 */
#define TRAVEL_DESTINATION_COUNT 16
#define TRAVEL_SUPPLY_COUNT 3
#define TRAVEL_VARIANT_COUNT 4
#define TRAVEL_FRAME_NONE 0
/* Auto travel is paced as a daily activity rather than a short cooldown. */
#define TRAVEL_DAILY_MIN_TRIPS 3u
#define TRAVEL_DAILY_MAX_TRIPS 5u
#define TRAVEL_MOOD_LOW 350u
#define TRAVEL_MOOD_HIGH 800u
/* The latest report collapses after this delay; unread totals stay persisted. */
#define TRAVEL_REPORT_TIMEOUT_SECONDS 90

typedef enum {
    TRAVEL_START_OK = 0,
    TRAVEL_START_BUSY,
    TRAVEL_START_LOCKED,
    TRAVEL_START_NOT_READY,
    TRAVEL_START_NOT_ENOUGH,
    TRAVEL_START_TOO_TIRED,
} travel_start_result_t;

typedef enum {
    TRAVEL_SUPPLY_BENTO = 0,
    TRAVEL_SUPPLY_BERRY,
    TRAVEL_SUPPLY_ENERGY,
} travel_supply_t;

typedef enum {
    TRAVEL_REPORT_NONE = 0,
    TRAVEL_REPORT_PENDING_REWARD,
    TRAVEL_REPORT_SETTLED,
} travel_report_status_t;

typedef struct {
    uint32_t remaining_seconds;
    uint32_t seed;
    uint16_t trips;
    uint16_t photo_mask;
    uint16_t souvenir_mask;
    uint32_t photo_variant_bits;
    uint32_t souvenir_variant_bits;
    uint16_t coins_earned;
    uint8_t destination;
    uint8_t supply;
    uint8_t active;
    uint8_t report_ready;
    uint8_t report_photo;
    uint8_t report_photo_variant;
    uint8_t new_photo;
    uint8_t report_souvenir;
    uint8_t report_souvenir_variant;
    uint8_t new_souvenir;
    uint16_t memory_stamps;
    uint16_t travel_badges;
    uint8_t exchange_mask;
    /* 0 = no frame, 1..3 = wood/cloud/sakura. */
    uint8_t selected_frame;
    /* 0 = empty, item + 1 = selected interchangeable wall decoration. */
    uint8_t selected_wall_decor;
} travel_state_t;

typedef struct {
    travel_state_t pets[PET_ROSTER_MAX];
} travel_roster_t;

typedef struct {
    uint32_t coins;
    uint16_t trips;
    uint16_t new_photos;
    uint16_t duplicate_photos;
    uint16_t new_souvenirs;
    uint16_t duplicate_souvenirs;
    uint16_t stamps;
    uint16_t badges;
    uint16_t destination_trips[TRAVEL_DESTINATION_COUNT];
    uint16_t visible_seconds;
} travel_report_state_t;

typedef struct {
    travel_report_state_t pets[PET_ROSTER_MAX];
} travel_report_roster_t;

typedef struct {
    uint32_t day_key;
    uint32_t next_epoch;
    uint8_t trips_started;
    uint8_t target;
    uint8_t mood_band;
} travel_daily_state_t;

typedef struct {
    travel_daily_state_t pets[PET_ROSTER_MAX];
} travel_daily_roster_t;

void travel_state_default(travel_state_t *travel);
void travel_state_migrate_v1(travel_state_t *travel);
bool travel_state_valid(const travel_state_t *travel);
void travel_report_state_default(travel_report_state_t *report);
bool travel_report_state_valid(const travel_report_state_t *report);
void travel_report_record(travel_report_state_t *report, uint8_t destination,
                          uint16_t coins, bool new_photo,
                          bool new_souvenir);
void travel_report_advance_visible(travel_report_state_t *report,
                                   uint32_t elapsed_seconds);
void travel_report_reset_visible(travel_report_state_t *report);
void travel_report_mark_read(travel_report_state_t *report);
bool travel_report_has_unread(const travel_report_state_t *report);
uint16_t travel_report_roster_unread(const travel_report_roster_t *reports);
void travel_daily_state_default(travel_daily_state_t *daily);
bool travel_daily_state_valid(const travel_daily_state_t *daily);
void travel_daily_roster_default(travel_daily_roster_t *daily);
bool travel_daily_sync(travel_daily_state_t *daily, uint32_t day_key,
                       uint32_t epoch, uint16_t happiness,
                       uint32_t pet_seed);
bool travel_daily_can_start(const travel_daily_state_t *daily,
                            uint32_t day_key, uint32_t epoch);
uint8_t travel_daily_remaining(const travel_daily_state_t *daily);
uint32_t travel_daily_initial_delay_seconds(
    const travel_daily_state_t *daily, uint16_t happiness,
    uint32_t pet_seed);
uint32_t travel_daily_return_delay_seconds(
    const travel_daily_state_t *daily, uint16_t happiness,
    uint32_t pet_seed);
void travel_daily_note_start(travel_daily_state_t *daily, uint32_t epoch,
                             uint32_t travel_seconds, uint16_t happiness,
                             uint32_t pet_seed);
void travel_daily_reschedule_after_report(travel_daily_state_t *daily,
                                          uint32_t epoch,
                                          uint16_t happiness,
                                          uint32_t pet_seed);
bool travel_photo_variant_owned(const travel_state_t *travel,
                                uint8_t destination, uint8_t variant);
bool travel_souvenir_variant_owned(const travel_state_t *travel,
                                   uint8_t destination, uint8_t variant);
uint8_t travel_photo_variant_count(const travel_state_t *travel);
uint8_t travel_souvenir_variant_count(const travel_state_t *travel);
uint32_t travel_duration_seconds(uint8_t destination, uint8_t supply);
uint16_t travel_start_cost(uint8_t destination, uint8_t supply);
uint16_t travel_reward_coins(const travel_state_t *travel);
pet_stage_t travel_destination_min_stage(uint8_t destination);
travel_start_result_t travel_start(travel_state_t *travel, pet_state_t *pet,
                                   uint8_t destination, uint8_t supply,
                                   uint32_t seed);
travel_start_result_t travel_auto_start(travel_state_t *travel,
                                        pet_state_t *pet, uint32_t seed);
bool travel_tick(travel_state_t *travel, uint32_t elapsed_seconds);
bool travel_end_early(travel_state_t *travel);
bool travel_collect(travel_state_t *travel, pet_state_t *pet,
                    pet_game_reward_t *reward);
bool travel_dismiss_report(travel_state_t *travel);
