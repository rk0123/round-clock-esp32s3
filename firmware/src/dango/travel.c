#include "travel.h"

#include <stddef.h>

#include "travel_shop.h"

static uint32_t travel_random(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return *seed;
}

void travel_state_default(travel_state_t *travel)
{
    if (travel != NULL) {
        *travel = (travel_state_t){0};
    }
}

void travel_report_state_default(travel_report_state_t *report)
{
    if (report != NULL) {
        *report = (travel_report_state_t){0};
    }
}

bool travel_report_state_valid(const travel_report_state_t *report)
{
    return report != NULL;
}

static void saturating_add_u16(uint16_t *value, uint32_t amount)
{
    if (value == NULL) {
        return;
    }
    if (amount >= UINT16_MAX - *value) {
        *value = UINT16_MAX;
    } else {
        *value = (uint16_t)(*value + amount);
    }
}

void travel_report_record(travel_report_state_t *report, uint8_t destination,
                          uint16_t coins, bool new_photo,
                          bool new_souvenir)
{
    if (report == NULL || destination >= TRAVEL_DESTINATION_COUNT) {
        return;
    }
    report->coins =
        report->coins > UINT32_MAX - coins ? UINT32_MAX
                                           : report->coins + coins;
    saturating_add_u16(&report->trips, 1);
    saturating_add_u16(&report->destination_trips[destination], 1);
    if (new_photo) {
        saturating_add_u16(&report->new_photos, 1);
    } else {
        saturating_add_u16(&report->duplicate_photos, 1);
        saturating_add_u16(&report->stamps, 1);
    }
    if (new_souvenir) {
        saturating_add_u16(&report->new_souvenirs, 1);
    } else {
        saturating_add_u16(&report->duplicate_souvenirs, 1);
        saturating_add_u16(&report->badges, 1);
    }
    report->visible_seconds = 0;
}

void travel_report_advance_visible(travel_report_state_t *report,
                                   uint32_t elapsed_seconds)
{
    if (report != NULL) {
        saturating_add_u16(&report->visible_seconds, elapsed_seconds);
    }
}

void travel_report_reset_visible(travel_report_state_t *report)
{
    if (report != NULL) {
        report->visible_seconds = 0;
    }
}

void travel_report_mark_read(travel_report_state_t *report)
{
    travel_report_state_default(report);
}

bool travel_report_has_unread(const travel_report_state_t *report)
{
    return report != NULL && report->trips > 0;
}

uint16_t travel_report_roster_unread(const travel_report_roster_t *reports)
{
    uint16_t total = 0;
    if (reports == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        if (UINT16_MAX - total < reports->pets[i].trips) {
            return UINT16_MAX;
        }
        total = (uint16_t)(total + reports->pets[i].trips);
    }
    return total;
}

static uint32_t travel_daily_mix(uint32_t value)
{
    value += 0x9E3779B9u;
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value != 0 ? value : 0x54525644u;
}

static uint32_t travel_daily_random(const travel_daily_state_t *daily,
                                    uint32_t pet_seed, uint32_t salt)
{
    uint32_t day = daily != NULL ? daily->day_key : 1u;
    uint32_t count = daily != NULL ? daily->trips_started : 0u;
    return travel_daily_mix(pet_seed ^ (day * 0x9E3779B9u) ^
                            (count * 0x85EBCA6Bu) ^ salt);
}

static uint8_t travel_mood_band(uint16_t happiness)
{
    return happiness < TRAVEL_MOOD_LOW ? 0u :
           happiness >= TRAVEL_MOOD_HIGH ? 2u : 1u;
}

void travel_daily_state_default(travel_daily_state_t *daily)
{
    if (daily != NULL) {
        *daily = (travel_daily_state_t){0};
    }
}

bool travel_daily_state_valid(const travel_daily_state_t *daily)
{
    if (daily == NULL) {
        return false;
    }
    if (daily->target == 0) {
        return daily->trips_started == 0 && daily->next_epoch == 0 &&
               daily->mood_band <= 2u;
    }
    return daily->target >= TRAVEL_DAILY_MIN_TRIPS &&
           daily->target <= TRAVEL_DAILY_MAX_TRIPS &&
           daily->trips_started <= daily->target &&
           daily->mood_band <= 2u;
}

void travel_daily_roster_default(travel_daily_roster_t *daily)
{
    if (daily == NULL) {
        return;
    }
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        travel_daily_state_default(&daily->pets[i]);
    }
}

uint8_t travel_daily_remaining(const travel_daily_state_t *daily)
{
    if (!travel_daily_state_valid(daily) || daily->target == 0 ||
        daily->trips_started >= daily->target) {
        return 0;
    }
    return (uint8_t)(daily->target - daily->trips_started);
}

uint32_t travel_daily_initial_delay_seconds(
    const travel_daily_state_t *daily, uint16_t happiness,
    uint32_t pet_seed)
{
    uint32_t roll = travel_daily_random(daily, pet_seed, 0x494E4954u);
    if (happiness < TRAVEL_MOOD_LOW) {
        return 60u + roll % 121u;
    }
    if (happiness >= TRAVEL_MOOD_HIGH) {
        return 300u + roll % 421u;
    }
    return 600u + roll % 901u;
}

uint32_t travel_daily_return_delay_seconds(
    const travel_daily_state_t *daily, uint16_t happiness,
    uint32_t pet_seed)
{
    uint32_t roll = travel_daily_random(daily, pet_seed, 0x5245544Eu);
    uint32_t minimum_minutes =
        daily != NULL && daily->target >= TRAVEL_DAILY_MAX_TRIPS
            ? 120u
            : daily != NULL && daily->target <= TRAVEL_DAILY_MIN_TRIPS
                  ? 240u : 180u;
    uint32_t minutes = minimum_minutes + roll % 61u;
    if (happiness < TRAVEL_MOOD_LOW) {
        minutes = minutes * 45u / 100u;
        if (minutes < 45u) {
            minutes = 45u;
        }
    } else if (happiness >= TRAVEL_MOOD_HIGH) {
        minutes = minutes * 75u / 100u;
    }
    return minutes * 60u;
}

bool travel_daily_sync(travel_daily_state_t *daily, uint32_t day_key,
                       uint32_t epoch, uint16_t happiness,
                       uint32_t pet_seed)
{
    if (daily == NULL || day_key == 0) {
        return false;
    }
    bool changed = false;
    if (daily->day_key != day_key ||
        !travel_daily_state_valid(daily) || daily->target == 0) {
        daily->day_key = day_key;
        daily->trips_started = 0;
        daily->next_epoch = 0;
        daily->mood_band = travel_mood_band(happiness);
        daily->target = (uint8_t)(TRAVEL_DAILY_MIN_TRIPS +
            travel_daily_random(daily, pet_seed, 0x54415247u) %
                (TRAVEL_DAILY_MAX_TRIPS - TRAVEL_DAILY_MIN_TRIPS + 1u));
        changed = true;
    } else {
        uint8_t band = travel_mood_band(happiness);
        if (daily->mood_band != band) {
            daily->mood_band = band;
            changed = true;
            if (epoch >= 1700000000u &&
                daily->trips_started < daily->target &&
                band != 1u) {
                uint32_t accelerated = epoch + 45u * 60u;
                if (daily->next_epoch == 0 ||
                    accelerated < daily->next_epoch) {
                    daily->next_epoch = accelerated;
                }
            }
        }
    }
    if (daily->trips_started >= daily->target) {
        if (daily->next_epoch != 0) {
            daily->next_epoch = 0;
            changed = true;
        }
    } else if (daily->next_epoch == 0 && epoch >= 1700000000u) {
        daily->next_epoch =
            epoch + travel_daily_initial_delay_seconds(
                        daily, happiness, pet_seed);
        changed = true;
    }
    return changed;
}

bool travel_daily_can_start(const travel_daily_state_t *daily,
                            uint32_t day_key, uint32_t epoch)
{
    return travel_daily_state_valid(daily) &&
           daily->target != 0 && daily->day_key == day_key &&
           daily->trips_started < daily->target &&
           epoch >= 1700000000u &&
           (daily->next_epoch == 0 || epoch >= daily->next_epoch);
}

void travel_daily_note_start(travel_daily_state_t *daily, uint32_t epoch,
                             uint32_t travel_seconds, uint16_t happiness,
                             uint32_t pet_seed)
{
    if (daily == NULL || daily->target == 0 ||
        daily->trips_started >= daily->target) {
        return;
    }
    ++daily->trips_started;
    if (daily->trips_started >= daily->target) {
        daily->next_epoch = 0;
        return;
    }
    if (epoch >= 1700000000u) {
        daily->next_epoch =
            epoch + travel_seconds + TRAVEL_REPORT_TIMEOUT_SECONDS +
            travel_daily_return_delay_seconds(
                daily, happiness, pet_seed);
    }
}

void travel_daily_reschedule_after_report(travel_daily_state_t *daily,
                                          uint32_t epoch,
                                          uint16_t happiness,
                                          uint32_t pet_seed)
{
    if (daily == NULL || !travel_daily_state_valid(daily)) {
        return;
    }
    if (daily->target == 0 || daily->trips_started >= daily->target) {
        daily->next_epoch = 0;
        return;
    }
    daily->next_epoch =
        epoch >= 1700000000u
            ? epoch + travel_daily_return_delay_seconds(
                          daily, happiness, pet_seed)
            : 0;
}

bool travel_photo_variant_owned(const travel_state_t *travel,
                                uint8_t destination, uint8_t variant)
{
    return travel != NULL && destination < TRAVEL_DESTINATION_COUNT &&
           variant < TRAVEL_VARIANT_COUNT &&
           (travel->photo_variant_bits &
            (1u << (destination * TRAVEL_VARIANT_COUNT + variant))) != 0;
}

bool travel_souvenir_variant_owned(const travel_state_t *travel,
                                   uint8_t destination, uint8_t variant)
{
    return travel != NULL && destination < TRAVEL_DESTINATION_COUNT &&
           variant < TRAVEL_VARIANT_COUNT &&
           (travel->souvenir_variant_bits &
            (1u << (destination * TRAVEL_VARIANT_COUNT + variant))) != 0;
}

uint8_t travel_photo_variant_count(const travel_state_t *travel)
{
    uint8_t count = 0;
    for (uint8_t destination = 0; destination < TRAVEL_DESTINATION_COUNT;
         ++destination) {
        for (uint8_t variant = 0; variant < TRAVEL_VARIANT_COUNT; ++variant) {
            count += travel_photo_variant_owned(travel, destination, variant);
        }
    }
    return count;
}

uint8_t travel_souvenir_variant_count(const travel_state_t *travel)
{
    uint8_t count = 0;
    for (uint8_t destination = 0; destination < TRAVEL_DESTINATION_COUNT;
         ++destination) {
        for (uint8_t variant = 0; variant < TRAVEL_VARIANT_COUNT; ++variant) {
            count += travel_souvenir_variant_owned(travel, destination, variant);
        }
    }
    return count;
}

void travel_state_migrate_v1(travel_state_t *travel)
{
    if (travel == NULL) {
        return;
    }
    for (uint8_t i = 0; i < TRAVEL_DESTINATION_COUNT; ++i) {
        if (travel->photo_mask & (1u << i)) {
            travel->photo_variant_bits |=
                1u << (i * TRAVEL_VARIANT_COUNT);
        }
        if (travel->souvenir_mask & (1u << i)) {
            travel->souvenir_variant_bits |=
                1u << (i * TRAVEL_VARIANT_COUNT);
        }
    }
}

bool travel_state_valid(const travel_state_t *travel)
{
    return travel != NULL &&
           travel->report_ready <= TRAVEL_REPORT_SETTLED &&
           travel->destination < TRAVEL_DESTINATION_COUNT &&
           travel->supply < TRAVEL_SUPPLY_COUNT &&
           travel->report_photo < TRAVEL_DESTINATION_COUNT &&
           travel->report_souvenir < TRAVEL_DESTINATION_COUNT &&
           travel->report_photo_variant < TRAVEL_VARIANT_COUNT &&
           travel->report_souvenir_variant < TRAVEL_VARIANT_COUNT &&
           travel->selected_frame <= TRAVEL_SHOP_SAKURA_FRAME + 1u &&
           (travel->selected_frame == TRAVEL_FRAME_NONE ||
            travel_shop_owned(
                travel,
                (travel_shop_item_t)(travel->selected_frame - 1u))) &&
           (travel->selected_wall_decor == 0 ||
            (travel->selected_wall_decor <= TRAVEL_SHOP_ITEM_COUNT &&
             travel_shop_is_wall_decor(
                 (travel_shop_item_t)(travel->selected_wall_decor - 1u)) &&
             travel_shop_owned(
                 travel,
                 (travel_shop_item_t)(travel->selected_wall_decor - 1u))));
}

pet_stage_t travel_destination_min_stage(uint8_t destination)
{
    if (destination < 6) {
        return PET_STAGE_CHILD;
    }
    if (destination < 11) {
        return PET_STAGE_TEEN;
    }
    return PET_STAGE_ADULT;
}

uint16_t travel_start_cost(uint8_t destination, uint8_t supply)
{
    static const uint8_t supply_cost[TRAVEL_SUPPLY_COUNT] = {0, 10, 20};
    if (destination >= TRAVEL_DESTINATION_COUNT ||
        supply >= TRAVEL_SUPPLY_COUNT) {
        return UINT16_MAX;
    }
    return (uint16_t)(15u + destination * 2u + supply_cost[supply]);
}

uint16_t travel_reward_coins(const travel_state_t *travel)
{
    if (travel == NULL || travel->destination >= TRAVEL_DESTINATION_COUNT) {
        return 0;
    }
    int coins = 12 + travel->destination * 2;
    if (travel->supply == TRAVEL_SUPPLY_BERRY) {
        coins += 1;
    } else if (travel->supply == TRAVEL_SUPPLY_ENERGY) {
        coins += 4;
    }
    if (travel->new_photo) {
        coins += 5;
    }
    return (uint16_t)coins;
}

uint32_t travel_duration_seconds(uint8_t destination, uint8_t supply)
{
    static const int8_t supply_minutes[TRAVEL_SUPPLY_COUNT] = {1, 2, -1};
    if (destination >= TRAVEL_DESTINATION_COUNT ||
        supply >= TRAVEL_SUPPLY_COUNT) {
        return 0;
    }
    int minutes = 3 + destination * 2 + supply_minutes[supply];
    if (minutes < 2) {
        minutes = 2;
    }
    return (uint32_t)minutes * 60u;
}

travel_start_result_t travel_start(travel_state_t *travel, pet_state_t *pet,
                                   uint8_t destination, uint8_t supply,
                                   uint32_t seed)
{
    if (travel == NULL || pet == NULL) {
        return TRAVEL_START_NOT_READY;
    }
    if (travel->active || travel->report_ready != TRAVEL_REPORT_NONE) {
        return TRAVEL_START_BUSY;
    }
    if (destination >= TRAVEL_DESTINATION_COUNT ||
        supply >= TRAVEL_SUPPLY_COUNT) {
        return TRAVEL_START_NOT_READY;
    }
    if (pet->stage < travel_destination_min_stage(destination)) {
        return TRAVEL_START_LOCKED;
    }
    if (pet->stage == PET_STAGE_EGG || pet->asleep || pet->sick) {
        return TRAVEL_START_NOT_READY;
    }
    if (pet->energy < PET_TRAVEL_MIN_ENERGY) {
        return TRAVEL_START_TOO_TIRED;
    }
    uint16_t cost = travel_start_cost(destination, supply);
    if (pet->coins < cost) {
        return TRAVEL_START_NOT_ENOUGH;
    }

    pet->coins -= cost;
    pet->energy = pet->energy > PET_TRAVEL_START_ENERGY_COST
                      ? (uint16_t)(pet->energy -
                                    PET_TRAVEL_START_ENERGY_COST)
                      : 0;
    travel->remaining_seconds =
        travel_duration_seconds(destination, supply);
    travel->seed = seed == 0 ? 0x54524156u : seed;
    travel->destination = destination;
    travel->supply = supply;
    travel->active = 1;
    travel->report_ready = TRAVEL_REPORT_NONE;
    travel->report_photo = 0;
    travel->report_photo_variant = 0;
    travel->new_photo = 0;
    travel->report_souvenir = 0;
    travel->report_souvenir_variant = 0;
    travel->new_souvenir = 0;
    return TRAVEL_START_OK;
}

travel_start_result_t travel_auto_start(travel_state_t *travel,
                                        pet_state_t *pet, uint32_t seed)
{
    if (travel == NULL || pet == NULL) {
        return TRAVEL_START_NOT_READY;
    }
    if (travel->active || travel->report_ready != TRAVEL_REPORT_NONE) {
        return TRAVEL_START_BUSY;
    }
    if (pet->stage < PET_STAGE_CHILD || pet->stage > PET_STAGE_ADULT ||
        pet->asleep || pet->sick || pet->frailty_seconds > 0 ||
        pet->hunger < 250 || pet->hygiene < 250) {
        return pet->stage < PET_STAGE_CHILD
                   ? TRAVEL_START_LOCKED : TRAVEL_START_NOT_READY;
    }
    if (pet->energy < PET_TRAVEL_MIN_ENERGY) {
        return TRAVEL_START_TOO_TIRED;
    }

    uint8_t unlocked = pet->stage >= PET_STAGE_ADULT ? 16 :
                       pet->stage >= PET_STAGE_TEEN ? 11 : 6;
    uint8_t choices[TRAVEL_DESTINATION_COUNT];
    uint8_t choice_count = 0;
    for (uint8_t destination = 0; destination < unlocked; ++destination) {
        if (pet->coins >= travel_start_cost(destination,
                                            TRAVEL_SUPPLY_BENTO)) {
            choices[choice_count++] = destination;
        }
    }
    if (choice_count == 0) {
        return TRAVEL_START_NOT_ENOUGH;
    }

    uint32_t random = seed == 0 ? 0x4155544Fu : seed;
    uint8_t start = (uint8_t)(travel_random(&random) % choice_count);
    uint16_t missing_photo_mask =
        (uint16_t)(((1u << unlocked) - 1u) & ~travel->photo_mask);
    uint8_t destination = choices[start];
    int discovery_chance =
        50 + pet->profile.personality.perception / 25;
    if (travel_shop_owned(travel, TRAVEL_SHOP_LENS)) {
        discovery_chance += 20;
    }
    if (discovery_chance < 15) {
        discovery_chance = 15;
    } else if (discovery_chance > 85) {
        discovery_chance = 85;
    }
    if ((int)(travel_random(&random) % 100u) < discovery_chance) {
        for (uint8_t offset = 0; offset < choice_count; ++offset) {
            uint8_t candidate = choices[(start + offset) % choice_count];
            if ((missing_photo_mask & (1u << candidate)) != 0) {
                destination = candidate;
                break;
            }
        }
    }

    uint8_t supply = TRAVEL_SUPPLY_BENTO;
    uint32_t supply_roll = travel_random(&random) % 100u;
    int16_t decision = pet->profile.personality.decision;
    int16_t lifestyle = pet->profile.personality.lifestyle;
    if (lifestyle < -250 && supply_roll < 65) {
        supply = TRAVEL_SUPPLY_BENTO;
    } else if (decision > 150 && pet->happiness < 700 &&
        supply_roll < 70 &&
        pet->coins >= travel_start_cost(destination, TRAVEL_SUPPLY_BERRY)) {
        supply = TRAVEL_SUPPLY_BERRY;
    } else if ((decision < -150 || pet->energy < 320 ||
                pet->coins > 250) &&
               supply_roll < 75 &&
               pet->coins >= travel_start_cost(destination,
                                               TRAVEL_SUPPLY_ENERGY)) {
        supply = TRAVEL_SUPPLY_ENERGY;
    }
    return travel_start(travel, pet, destination, supply, random);
}

bool travel_tick(travel_state_t *travel, uint32_t elapsed_seconds)
{
    if (travel == NULL || !travel->active ||
        travel->remaining_seconds > elapsed_seconds) {
        if (travel != NULL && travel->active) {
            travel->remaining_seconds -= elapsed_seconds;
        }
        return false;
    }

    travel->remaining_seconds = 0;
    travel->active = false;
    travel->report_ready = TRAVEL_REPORT_PENDING_REWARD;
    if (travel->trips < UINT16_MAX) {
        ++travel->trips;
    }

    travel->report_photo = travel->destination;
    uint16_t photo_bit = (uint16_t)(1u << travel->report_photo);
    uint8_t photo_variant =
        (uint8_t)(travel_random(&travel->seed) % TRAVEL_VARIANT_COUNT);
    for (uint8_t offset = 0; offset < TRAVEL_VARIANT_COUNT; ++offset) {
        uint8_t candidate =
            (uint8_t)((photo_variant + offset) % TRAVEL_VARIANT_COUNT);
        if (!travel_photo_variant_owned(travel, travel->destination,
                                        candidate)) {
            photo_variant = candidate;
            break;
        }
    }
    travel->report_photo_variant = photo_variant;
    travel->new_photo =
        !travel_photo_variant_owned(travel, travel->destination,
                                    photo_variant);
    if (!travel->new_photo && travel->memory_stamps < UINT16_MAX) {
        ++travel->memory_stamps;
    }
    travel->photo_mask |= photo_bit;
    travel->photo_variant_bits |=
        1u << (travel->destination * TRAVEL_VARIANT_COUNT + photo_variant);

    travel->report_souvenir = travel->destination;
    uint16_t souvenir_bit = (uint16_t)(1u << travel->report_souvenir);
    uint8_t souvenir_variant =
        (uint8_t)(travel_random(&travel->seed) % TRAVEL_VARIANT_COUNT);
    for (uint8_t offset = 0; offset < TRAVEL_VARIANT_COUNT; ++offset) {
        uint8_t candidate =
            (uint8_t)((souvenir_variant + offset) % TRAVEL_VARIANT_COUNT);
        if (!travel_souvenir_variant_owned(travel, travel->destination,
                                           candidate)) {
            souvenir_variant = candidate;
            break;
        }
    }
    travel->report_souvenir_variant = souvenir_variant;
    travel->new_souvenir =
        !travel_souvenir_variant_owned(travel, travel->destination,
                                       souvenir_variant);
    if (!travel->new_souvenir && travel->travel_badges < UINT16_MAX) {
        ++travel->travel_badges;
    }
    travel->souvenir_mask |= souvenir_bit;
    travel->souvenir_variant_bits |=
        1u << (travel->destination * TRAVEL_VARIANT_COUNT + souvenir_variant);

    uint16_t coins = travel_reward_coins(travel);
    if (travel->coins_earned <= UINT16_MAX - coins) {
        travel->coins_earned += coins;
    }
    return true;
}

bool travel_end_early(travel_state_t *travel)
{
    if (travel == NULL || !travel->active) {
        return false;
    }
    travel->active = 0;
    travel->remaining_seconds = 0;
    travel->report_ready = TRAVEL_REPORT_NONE;
    travel->report_photo = 0;
    travel->report_photo_variant = 0;
    travel->new_photo = 0;
    travel->report_souvenir = 0;
    travel->report_souvenir_variant = 0;
    travel->new_souvenir = 0;
    return true;
}

bool travel_collect(travel_state_t *travel, pet_state_t *pet,
                    pet_game_reward_t *reward)
{
    if (travel == NULL || pet == NULL || reward == NULL ||
        travel->report_ready != TRAVEL_REPORT_PENDING_REWARD) {
        return false;
    }

    int happiness = 45 + travel->destination * 2;
    if (travel->supply == TRAVEL_SUPPLY_BERRY) {
        happiness += 30;
    } else if (travel->supply == TRAVEL_SUPPLY_ENERGY) {
        happiness += 15;
    }
    int strength = 8 + travel->destination;
    if (travel->new_souvenir) {
        happiness += 25;
    }

    *reward = (pet_game_reward_t){
        .coins = travel_reward_coins(travel),
        .happiness = happiness,
        .energy = travel->supply == TRAVEL_SUPPLY_ENERGY
                      ? PET_TRAVEL_ENERGY_DRINK_RETURN_ENERGY
                      : PET_TRAVEL_RETURN_ENERGY,
        .strength = strength,
        .health = 8,
        .victory = true,
    };
    travel->report_ready = TRAVEL_REPORT_SETTLED;
    return true;
}

bool travel_dismiss_report(travel_state_t *travel)
{
    if (travel == NULL || travel->report_ready == TRAVEL_REPORT_NONE) {
        return false;
    }
    travel->report_ready = TRAVEL_REPORT_NONE;
    return true;
}
