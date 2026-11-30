#include "dango_pet.h"

#include <stddef.h>

#include "career.h"
#include "profile.h"

static uint16_t clamp_u16(int value, uint16_t maximum)
{
    if (value < 0) {
        return 0;
    }
    return value > maximum ? maximum : (uint16_t)value;
}

static uint32_t rate_delta(uint32_t from_age, uint32_t to_age,
                           uint32_t per_minute)
{
    uint64_t from_units = (uint64_t)from_age * per_minute;
    uint64_t to_units = (uint64_t)to_age * per_minute;
    uint64_t delta = to_units / 60u - from_units / 60u;
    return delta > UINT32_MAX ? UINT32_MAX : (uint32_t)delta;
}

static uint16_t decrease_stat(uint16_t value, uint32_t from_age,
                              uint32_t to_age, uint32_t per_minute)
{
    uint32_t decrease = rate_delta(from_age, to_age, per_minute);
    return decrease >= value ? 0 : (uint16_t)(value - decrease);
}

static uint16_t increase_stat(uint16_t value, uint32_t from_age,
                              uint32_t to_age, uint32_t per_minute)
{
    uint32_t increase = rate_delta(from_age, to_age, per_minute);
    if (value + increase > PET_STAT_MAX) {
        return PET_STAT_MAX;
    }
    return (uint16_t)(value + increase);
}

static uint32_t weather_rate(uint32_t rate, uint16_t percent)
{
    return (rate * percent + 50u) / 100u;
}

static uint32_t poop_interval_seconds(pet_stage_t stage)
{
    switch (stage) {
    case PET_STAGE_BABY:
        return PET_POOP_INTERVAL_BABY_SECONDS;
    case PET_STAGE_CHILD:
        return PET_POOP_INTERVAL_CHILD_SECONDS;
    case PET_STAGE_TEEN:
        return PET_POOP_INTERVAL_TEEN_SECONDS;
    default:
        return PET_POOP_INTERVAL_ADULT_SECONDS;
    }
}

void pet_note_food_consumed(pet_state_t *pet, uint16_t hunger_units)
{
    if (pet == NULL || hunger_units == 0 ||
        pet->stage == PET_STAGE_EGG) {
        return;
    }
    uint32_t interval = poop_interval_seconds((pet_stage_t)pet->stage);
    uint32_t pressure =
        (uint32_t)hunger_units * PET_POOP_DIGESTION_SECONDS_PER_HUNGER;
    uint32_t timer = (uint32_t)pet->poop_timer_seconds + pressure;
    uint32_t trigger = interval > 1u ? interval - 1u : 0u;
    if (timer > trigger) {
        timer = trigger;
    }
    pet->poop_timer_seconds = (uint16_t)timer;
}

uint8_t pet_dirt_percent(uint16_t hygiene)
{
    if (hygiene >= 850) {
        return 0;
    }
    return (uint8_t)(((850u - hygiene) * 100u + 849u) / 850u);
}

static uint16_t career_boost(uint16_t value, uint8_t bonus_percent)
{
    return (uint16_t)(((uint32_t)value * (100u + bonus_percent) + 50u) /
                      100u);
}

static uint8_t hospitalization_count(const pet_state_t *pet)
{
    return pet == NULL ? 0 :
           (uint8_t)((pet->evolution_flags &
                      PET_STATE_FLAG_HOSPITAL_COUNT_MASK) >>
                     PET_STATE_FLAG_HOSPITAL_COUNT_SHIFT);
}

static void clear_hospitalization_count(pet_state_t *pet)
{
    if (pet != NULL) {
        pet->evolution_flags &=
            (uint16_t)~PET_STATE_FLAG_HOSPITAL_COUNT_MASK;
    }
}

static void record_hospitalization(pet_state_t *pet)
{
    if (pet == NULL) {
        return;
    }
    uint8_t count = hospitalization_count(pet);
    if (count < 7) {
        ++count;
    }
    pet->evolution_flags =
        (uint16_t)((pet->evolution_flags &
                    ~PET_STATE_FLAG_HOSPITAL_COUNT_MASK) |
                   ((uint16_t)count <<
                    PET_STATE_FLAG_HOSPITAL_COUNT_SHIFT));
}

static void enter_hospital(pet_state_t *pet)
{
    if (pet == NULL) {
        return;
    }
    if (pet->disease_phase != PET_DISEASE_PHASE_HOSPITAL) {
        record_hospitalization(pet);
    }
    pet->disease_phase = PET_DISEASE_PHASE_HOSPITAL;
    pet->medicine_type = PET_MEDICINE_NONE;
    pet->treatment_seconds = 0;
    if (pet->health < 100) {
        pet->health = 100;
    }
}

static bool recovery_ready(const pet_state_t *pet)
{
    return pet->health >= PET_DISEASE_CHECKUP_HEALTH &&
           pet->hunger >= PET_DISEASE_CHECKUP_CARE_MIN &&
           pet->hygiene >= PET_DISEASE_CHECKUP_CARE_MIN &&
           pet->poops < 4;
}

static uint32_t disease_random(pet_state_t *pet)
{
    uint32_t value = pet->profile.seed ^ pet->age_seconds ^
                     ((uint32_t)pet->care_mistakes << 16) ^
                     ((uint32_t)pet->poops << 8) ^
                     (uint32_t)pet->disease_seconds;
    value += 0x9E3779B9u;
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    pet->profile.seed = value != 0 ? value : 0x44495345u;
    return pet->profile.seed;
}

static uint8_t disease_for_pet(pet_state_t *pet)
{
    uint16_t stomach = 34;
    uint16_t cold = 33;
    uint16_t fever = 33;

    if (pet->poops >= 4) {
        stomach += 25;
    } else if (pet->poops >= 2) {
        stomach += 10;
    }
    if (pet->hunger < 160) {
        stomach += 20;
    } else if (pet->hunger < 360) {
        stomach += 10;
    }

    if (pet->hygiene < 180) {
        cold += 22;
    } else if (pet->hygiene < 380) {
        cold += 10;
    }
    if (pet->energy < 180) {
        cold += 20;
    } else if (pet->energy < 380) {
        cold += 9;
    }

    if (pet->health < 220) {
        fever += 28;
    } else if (pet->health < 420) {
        fever += 13;
    }
    if (pet->care_mistakes >= 6) {
        fever += 18;
    } else if (pet->care_mistakes >= 3) {
        fever += 9;
    }

    uint32_t roll = disease_random(pet) % (stomach + cold + fever);
    if (roll < stomach) {
        return PET_DISEASE_STOMACH;
    }
    if (roll < stomach + cold) {
        return PET_DISEASE_COLD;
    }
    return PET_DISEASE_FEVER;
}

static bool disease_risk_active(const pet_state_t *pet)
{
    return pet->health < PET_DISEASE_TRIGGER_HEALTH ||
           pet->poops >= PET_DISEASE_TRIGGER_POOPS ||
           (pet->hygiene < PET_DISEASE_TRIGGER_HYGIENE &&
            pet->care_mistakes >= PET_DISEASE_TRIGGER_MISTAKES);
}

static void begin_disease(pet_state_t *pet)
{
    pet->sick = true;
    pet->disease_type = disease_for_pet(pet);
    pet->medicine_type = PET_MEDICINE_NONE;
    pet->disease_phase = PET_DISEASE_PHASE_ACTIVE;
    pet->disease_seconds = 0;
    pet->treatment_seconds = 0;
    pet->failed_treatments = 0;
    pet->neglect_seconds = 0;
}

static void clear_disease(pet_state_t *pet)
{
    pet->sick = false;
    pet->disease_type = PET_DISEASE_NONE;
    pet->medicine_type = PET_MEDICINE_NONE;
    pet->disease_phase = PET_DISEASE_PHASE_NONE;
    pet->disease_seconds = PET_DISEASE_COOLDOWN_SECONDS;
    pet->treatment_seconds = 0;
    pet->failed_treatments = 0;
    pet->neglect_seconds = 0;
}

static void apply_evolution_setback(pet_state_t *pet)
{
    if (pet->stage == PET_STAGE_ADULT) {
        pet->stage = PET_STAGE_TEEN;
        pet->age_seconds = PET_CHILD_SECONDS;
    } else if (pet->stage == PET_STAGE_TEEN) {
        pet->stage = PET_STAGE_CHILD;
        pet->age_seconds = PET_BABY_SECONDS;
    } else if (pet->stage == PET_STAGE_CHILD) {
        pet->stage = PET_STAGE_BABY;
        pet->age_seconds = PET_EGG_SECONDS;
    }
}

static uint8_t stage_for_age(uint32_t age_seconds)
{
    if (age_seconds >= PET_TEEN_SECONDS) {
        return PET_STAGE_ADULT;
    }
    if (age_seconds >= PET_CHILD_SECONDS) {
        return PET_STAGE_TEEN;
    }
    if (age_seconds >= PET_BABY_SECONDS) {
        return PET_STAGE_CHILD;
    }
    if (age_seconds >= PET_EGG_SECONDS) {
        return PET_STAGE_BABY;
    }
    return PET_STAGE_EGG;
}

static void choose_evolution_path(pet_state_t *pet)
{
    if (pet->path != PET_PATH_BALANCED) {
        return;
    }
    if (pet->battle_wins >= 3 || pet->strength >= 550) {
        pet->path = PET_PATH_BATTLE;
    } else if (pet->care_score >= 450 && pet->care_mistakes <= 2) {
        pet->path = PET_PATH_CARING;
    }
}

static void update_stage(pet_state_t *pet, pet_tick_result_t *result)
{
    uint8_t before = pet->stage;
    uint8_t stage = stage_for_age(pet->age_seconds);
    if (stage > pet->stage) {
        pet->stage = stage;
        result->evolved = true;
        if (before == PET_STAGE_EGG) {
            result->hatched = true;
        }
    }
    if (pet->stage >= PET_STAGE_TEEN) {
        choose_evolution_path(pet);
    }
}

void pet_state_default(pet_state_t *pet)
{
    *pet = (pet_state_t){
        .stage = PET_STAGE_EGG,
        .path = PET_PATH_BALANCED,
        .hunger = 650,
        .happiness = 650,
        .energy = 800,
        .hygiene = 850,
        .health = PET_STAT_MAX,
        .discipline = 300,
        .strength = 120,
        .weight = 5,
        .coins = 20,
        .poop_timer_seconds = 0,
        .rpg = {
            .unlocked_maps = 1,
            .potions = 2,
            .herbs = 3,
        },
    };
}

void pet_state_new(pet_state_t *pet, pet_path_t path)
{
    pet_state_default(pet);
    pet->path = path <= PET_PATH_BATTLE ? path : PET_PATH_BALANCED;
    pet_profile_new(&pet->profile, (pet_path_t)pet->path,
                    0xC0FFEEu + (uint32_t)pet->path * 7919u);
}

bool pet_state_valid(const pet_state_t *pet)
{
    if (pet == NULL || pet->stage > PET_STAGE_ADULT || pet->path > PET_PATH_BATTLE) {
        return false;
    }
    if (!pet_profile_valid(&pet->profile)) {
        return false;
    }
    if (!rpg_state_valid(&pet->rpg)) {
        return false;
    }
    if ((pet->evolution_flags &
         (uint16_t)~PET_STATE_FLAG_VALID_MASK) != 0) {
        return false;
    }
    if (pet->disease_type > PET_DISEASE_FEVER ||
        pet->medicine_type > PET_MEDICINE_FEVER ||
        pet->disease_phase > PET_DISEASE_PHASE_POST_HOSPITAL ||
        pet->failed_treatments > 3) {
        return false;
    }
    const uint16_t stats[] = {
        pet->hunger, pet->happiness, pet->energy, pet->hygiene,
        pet->health, pet->discipline, pet->strength, pet->hatch_progress,
    };
    for (size_t i = 0; i < sizeof(stats) / sizeof(stats[0]); ++i) {
        if (stats[i] > PET_STAT_MAX) {
            return false;
        }
    }
    uint8_t blanket_color =
        (pet->accessories & PET_BLANKET_COLOR_MASK) >>
        PET_BLANKET_COLOR_SHIFT;
    if (blanket_color >= PET_BLANKET_COLOR_COUNT) {
        return false;
    }
    if (blanket_color != PET_BLANKET_CORAL &&
        (pet->accessories &
         (uint16_t)(1u << (PET_BLANKET_OWNED_SHIFT +
                           blanket_color - 1u))) == 0) {
        return false;
    }
    uint8_t career =
        (pet->accessories & PET_CAREER_MASK) >> PET_CAREER_SHIFT;
    if (career >= PET_CAREER_COUNT) {
        return false;
    }
    return pet->poops <= 12;
}

void pet_tick(pet_state_t *pet, uint32_t elapsed_seconds, pet_tick_result_t *result)
{
    pet_tick_environment(pet, elapsed_seconds, NULL, result);
}

void pet_tick_environment(pet_state_t *pet, uint32_t elapsed_seconds,
                          const weather_pet_effect_t *weather,
                          pet_tick_result_t *result)
{
    if (pet == NULL || result == NULL || elapsed_seconds == 0) {
        return;
    }
    *result = (pet_tick_result_t){.elapsed_seconds = elapsed_seconds};
    uint8_t old_stage = pet->stage;
    bool was_sick = pet->sick;
    uint16_t old_mistakes = pet->care_mistakes;
    uint16_t old_poops = pet->poops;
    uint32_t before_age = pet->age_seconds;

    /* Age always advances; needs decay differently while awake or asleep. */
    pet->age_seconds += elapsed_seconds;
    if (pet->stage == PET_STAGE_EGG) {
        uint64_t progress = (uint64_t)pet->age_seconds * PET_STAT_MAX / PET_EGG_SECONDS;
        pet->hatch_progress = progress > PET_STAT_MAX ? PET_STAT_MAX : (uint16_t)progress;
    } else if (pet->asleep) {
        pet->energy = increase_stat(pet->energy, before_age,
                                    pet->age_seconds,
                                    weather_rate(80, weather != NULL
                                                         ? weather->energy_percent
                                                         : 100));
        {
            /* 夜间睡眠仍缓慢消耗，但按 1/divisor 折算有效时间，
               比白天（含白天打盹）慢；清洁除数更大，下降更慢。 */
            uint32_t hunger_to_age = pet->age_seconds;
            uint32_t hygiene_to_age = pet->age_seconds;
            if (pet_is_night_sleeping(pet)) {
                hunger_to_age =
                    before_age + elapsed_seconds / PET_HUNGER_NIGHT_DECAY_DIVISOR;
                hygiene_to_age =
                    before_age + elapsed_seconds / PET_HYGIENE_NIGHT_DECAY_DIVISOR;
            }
            pet->hunger = decrease_stat(pet->hunger, before_age,
                                        hunger_to_age,
                                        weather_rate(
                                            PET_HUNGER_DECAY_SLEEP_PER_MINUTE,
                                            weather != NULL
                                                ? weather->hunger_percent
                                                : 100));
            pet->hygiene = decrease_stat(pet->hygiene, before_age,
                                         hygiene_to_age,
                                         weather_rate(
                                             PET_HYGIENE_DECAY_SLEEP_PER_MINUTE,
                                             weather != NULL
                                                 ? weather->hygiene_percent
                                                 : 100));
        }
        bool restful =
            !pet->sick && pet->frailty_seconds == 0 &&
            pet->hunger >= PET_SLEEP_MIN_HUNGER &&
            pet->hygiene >= PET_SLEEP_MIN_HYGIENE &&
            pet->poops <= PET_SLEEP_MAX_POOPS;
        if (restful) {
            pet->happiness = increase_stat(
                pet->happiness, before_age, pet->age_seconds,
                weather_rate(PET_HAPPINESS_RECOVERY_SLEEP_PER_MINUTE,
                             weather != NULL
                                 ? weather->happiness_percent : 100));
        }
    } else {
        pet->hunger = decrease_stat(pet->hunger, before_age,
                                    pet->age_seconds,
                                    weather_rate(
                                        PET_HUNGER_DECAY_AWAKE_PER_MINUTE,
                                        weather != NULL
                                            ? weather->hunger_percent : 100));
        pet->happiness = decrease_stat(pet->happiness, before_age,
                                       pet->age_seconds,
                                       weather_rate(
                                           PET_HAPPINESS_DECAY_AWAKE_PER_MINUTE,
                                           weather != NULL
                                               ? weather->happiness_percent
                                               : 100));
        pet->energy = decrease_stat(pet->energy, before_age,
                                    pet->age_seconds,
                                    weather_rate(8, weather != NULL
                                                        ? weather->energy_percent
                                                        : 100));
        pet->hygiene = decrease_stat(pet->hygiene, before_age,
                                     pet->age_seconds,
                                     weather_rate(
                                         PET_HYGIENE_DECAY_AWAKE_PER_MINUTE,
                                         weather != NULL
                                             ? weather->hygiene_percent : 100));
        if (!pet->sick && pet->frailty_seconds == 0 &&
            pet->hunger >= PET_HAPPINESS_COMFORT_MIN &&
            pet->hygiene >= PET_HAPPINESS_COMFORT_MIN &&
            pet->health >= PET_HAPPINESS_COMFORT_MIN) {
            pet->happiness = increase_stat(
                pet->happiness, before_age, pet->age_seconds,
                PET_HAPPINESS_RECOVERY_COMFORT_PER_MINUTE);
        }

        if (elapsed_seconds >= PET_OFFLINE_CATCHUP_SECONDS && !pet->sick) {
            /*
             * Apply the care companion before disease checks so a long
             * catch-up tick cannot turn ordinary offline time into illness.
             */
            if (pet->hunger < PET_OFFLINE_HUNGER_FLOOR) {
                pet->hunger = PET_OFFLINE_HUNGER_FLOOR;
            }
            if (pet->hygiene < PET_OFFLINE_HYGIENE_FLOOR) {
                pet->hygiene = PET_OFFLINE_HYGIENE_FLOOR;
            }
            if (pet->health < PET_OFFLINE_HEALTH_FLOOR) {
                pet->health = PET_OFFLINE_HEALTH_FLOOR;
            }
        }

        uint32_t poop_interval = poop_interval_seconds(
            (pet_stage_t)pet->stage);
        if (pet->stage != PET_STAGE_EGG &&
            pet->poops < PET_POOP_MAX_COUNT) {
            uint32_t timer = pet->poop_timer_seconds + elapsed_seconds;
            while (timer >= poop_interval &&
                   pet->poops < PET_POOP_MAX_COUNT) {
                timer -= poop_interval;
                ++pet->poops;
            }
            pet->poop_timer_seconds = timer;
        }
    }

    bool urgent_care =
        pet->hunger < 100 || pet->hygiene < 120 ||
        pet->poops >= PET_POOP_URGENT_COUNT ||
        pet->health < PET_DISEASE_TRIGGER_HEALTH;
    bool hospitalized = pet_is_hospitalized(pet);
    if (!pet->asleep && urgent_care && !hospitalized) {
        pet->neglect_seconds = clamp_u16((int)pet->neglect_seconds + elapsed_seconds, UINT16_MAX);
        uint16_t new_mistakes =
            pet->neglect_seconds / PET_CARE_MISTAKE_INTERVAL_SECONDS;
        if (new_mistakes > pet->care_mistakes) {
            pet->care_mistakes = new_mistakes;
        }
    } else if (!urgent_care) {
        pet->neglect_seconds = 0;
    }

    if (pet->sick) {
        if (pet->disease_type == PET_DISEASE_NONE ||
            pet->disease_phase == PET_DISEASE_PHASE_NONE) {
            pet->disease_type = disease_for_pet(pet);
            pet->disease_phase = PET_DISEASE_PHASE_ACTIVE;
            pet->medicine_type = PET_MEDICINE_NONE;
        }
        pet->disease_seconds =
            pet->disease_seconds > UINT16_MAX - elapsed_seconds
                ? UINT16_MAX
                : (uint16_t)(pet->disease_seconds + elapsed_seconds);

        if (pet->disease_type == PET_DISEASE_COLD) {
            pet->energy = decrease_stat(pet->energy, before_age,
                                        pet->age_seconds,
                                        weather_rate(2, weather != NULL
                                                            ? weather->energy_percent
                                                            : 100));
            pet->happiness = decrease_stat(pet->happiness, before_age,
                                           pet->age_seconds,
                                           weather_rate(1, weather != NULL
                                                               ? weather->happiness_percent
                                                               : 100));
        } else if (pet->disease_type == PET_DISEASE_STOMACH) {
            pet->hunger = decrease_stat(pet->hunger, before_age,
                                        pet->age_seconds,
                                        weather_rate(3, weather != NULL
                                                            ? weather->hunger_percent
                                                            : 100));
            pet->happiness = decrease_stat(pet->happiness, before_age,
                                           pet->age_seconds,
                                           weather_rate(1, weather != NULL
                                                               ? weather->happiness_percent
                                                               : 100));
        }

        if (pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL) {
            pet->treatment_seconds =
                pet->treatment_seconds > UINT16_MAX - elapsed_seconds
                    ? UINT16_MAX
                    : (uint16_t)(pet->treatment_seconds + elapsed_seconds);
            pet->health = increase_stat(pet->health, before_age,
                                        pet->age_seconds, 10);
            pet->energy = increase_stat(pet->energy, before_age,
                                        pet->age_seconds, 8);
            if (pet->treatment_seconds >= PET_DISEASE_HOSPITAL_STAY_SECONDS) {
                bool repeated =
                    hospitalization_count(pet) >=
                    PET_MULTI_HOSPITAL_SETBACK_COUNT;
                bool setback =
                    (pet->failed_treatments >= 2 || repeated) &&
                    pet->stage > PET_STAGE_BABY;
                pet->disease_phase = PET_DISEASE_PHASE_POST_HOSPITAL;
                pet->medicine_type = PET_MEDICINE_NONE;
                pet->treatment_seconds = 0;
                pet->failed_treatments = 0;
                pet->frailty_seconds = PET_FRAILTY_SECONDS;
                if (repeated) {
                    clear_hospitalization_count(pet);
                }
                if (setback) {
                    apply_evolution_setback(pet);
                    result->evolution_setback = true;
                }
                result->discharged = true;
            }
        } else if (pet->disease_phase == PET_DISEASE_PHASE_TREATING) {
            pet->treatment_seconds =
                pet->treatment_seconds > UINT16_MAX - elapsed_seconds
                    ? UINT16_MAX
                    : (uint16_t)(pet->treatment_seconds + elapsed_seconds);
            pet->health = increase_stat(pet->health, before_age,
                                        pet->age_seconds, 5);
            if (pet->treatment_seconds >= PET_DISEASE_REVIEW_SECONDS) {
                pet->disease_phase = PET_DISEASE_PHASE_REVIEW;
                pet->treatment_seconds = PET_DISEASE_REVIEW_SECONDS;
                result->disease_review_ready = true;
            }
        } else if (pet->disease_phase == PET_DISEASE_PHASE_REVIEW) {
            pet->health = increase_stat(pet->health, before_age,
                                        pet->age_seconds, 2);
        } else if (pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
            pet->treatment_seconds =
                pet->treatment_seconds > UINT16_MAX - elapsed_seconds
                    ? UINT16_MAX
                    : (uint16_t)(pet->treatment_seconds + elapsed_seconds);
            pet->health = increase_stat(pet->health, before_age,
                                        pet->age_seconds, 2);
            if (pet->treatment_seconds >= PET_DISEASE_POST_HOSPITAL_SECONDS ||
                pet->health < 50) {
                enter_hospital(pet);
                result->hospitalized = true;
            }
        } else {
            pet->health = decrease_stat(pet->health, before_age,
                                        pet->age_seconds,
                                        PET_DISEASE_ACTIVE_HEALTH_LOSS_PER_MINUTE);
            if (pet->disease_seconds >= PET_DISEASE_HOSPITAL_SECONDS ||
                pet->health < 50 || pet->failed_treatments >= 2) {
                enter_hospital(pet);
                result->hospitalized = true;
            }
        }
    } else {
        uint32_t cooldown =
            pet->disease_seconds > elapsed_seconds
                ? pet->disease_seconds - elapsed_seconds : 0;
        pet->disease_seconds = cooldown > UINT16_MAX
                                   ? UINT16_MAX : (uint16_t)cooldown;
        if (urgent_care) {
            pet->health = decrease_stat(pet->health, before_age,
                                        pet->age_seconds,
                                        PET_URGENT_HEALTH_LOSS_PER_MINUTE);
        } else {
            pet->health = increase_stat(pet->health, before_age,
                                        pet->age_seconds,
                                        weather_rate(4, weather != NULL
                                                            ? weather->health_recovery_percent
                                                            : 100));
        }
        if (pet->disease_seconds == 0 &&
            pet->neglect_seconds >= PET_DISEASE_RISK_SECONDS &&
            disease_risk_active(pet)) {
            begin_disease(pet);
        }
    }

    if (pet->frailty_seconds > 0) {
        pet->energy = decrease_stat(pet->energy, before_age,
                                    pet->age_seconds,
                                    weather_rate(3, weather != NULL
                                                        ? weather->energy_percent
                                                        : 100));
        pet->happiness = decrease_stat(pet->happiness, before_age,
                                       pet->age_seconds,
                                       weather_rate(2, weather != NULL
                                                           ? weather->happiness_percent
                                                           : 100));
        pet->frailty_seconds =
            pet->frailty_seconds > elapsed_seconds
                ? (uint16_t)(pet->frailty_seconds - elapsed_seconds) : 0;
    }

    update_stage(pet, result);
    result->pooped = pet->poops > old_poops;
    result->became_sick = !was_sick && pet->sick;
    result->recovered = result->recovered || (was_sick && !pet->sick);
    result->evolved = result->evolved || pet->stage > old_stage;
    result->hatched = before_age < PET_EGG_SECONDS && pet->stage >= PET_STAGE_BABY;
    result->needs_attention = pet_needs_attention(pet);
    (void)old_mistakes;
}

void pet_tick_age_only(pet_state_t *pet, uint32_t elapsed_seconds,
                       pet_tick_result_t *result)
{
    if (pet == NULL || result == NULL || elapsed_seconds == 0) {
        return;
    }
    *result = (pet_tick_result_t){.elapsed_seconds = elapsed_seconds};
    pet->age_seconds += elapsed_seconds;
    if (pet->stage == PET_STAGE_EGG) {
        uint64_t progress =
            (uint64_t)pet->age_seconds * PET_STAT_MAX / PET_EGG_SECONDS;
        pet->hatch_progress =
            progress > PET_STAT_MAX ? PET_STAT_MAX : (uint16_t)progress;
    }
    update_stage(pet, result);
}

void pet_tick_travel(pet_state_t *pet, uint32_t elapsed_seconds,
                     pet_tick_result_t *result)
{
    pet_tick_travel_environment(pet, elapsed_seconds, NULL, result);
}

void pet_tick_travel_environment(pet_state_t *pet, uint32_t elapsed_seconds,
                                 const weather_pet_effect_t *weather,
                                 pet_tick_result_t *result)
{
    if (pet == NULL || result == NULL || elapsed_seconds == 0) {
        return;
    }
    uint32_t before_age = pet->age_seconds;
    pet_tick_age_only(pet, elapsed_seconds, result);
    pet->hunger = decrease_stat(pet->hunger, before_age,
                                pet->age_seconds,
                                weather_rate(
                                    PET_HUNGER_DECAY_TRAVEL_PER_MINUTE,
                                    weather != NULL
                                        ? weather->hunger_percent : 100));
    pet->happiness = increase_stat(
        pet->happiness, before_age, pet->age_seconds,
        PET_HAPPINESS_RECOVERY_TRAVEL_PER_MINUTE);
    pet->energy = decrease_stat(pet->energy, before_age,
                                pet->age_seconds,
                                weather_rate(
                                    PET_ENERGY_DECAY_TRAVEL_PER_MINUTE,
                                    weather != NULL
                                        ? weather->energy_percent : 100));
    pet->hygiene = decrease_stat(pet->hygiene, before_age,
                                 pet->age_seconds,
                                 weather_rate(
                                     PET_HYGIENE_DECAY_TRAVEL_PER_MINUTE,
                                     weather != NULL
                                         ? weather->hygiene_percent : 100));
    if (pet->hunger == 0 || pet->hygiene == 0) {
        pet->health = decrease_stat(pet->health, before_age,
                                    pet->age_seconds, 2);
        if (pet->health == 0) {
            pet->health = 1;
        }
    }
    result->needs_attention = pet_needs_attention(pet);
}

pet_action_result_t pet_feed(pet_state_t *pet, bool snack)
{
    /* Legacy direct feed; the UI uses food.c for inventory and preferences. */
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->asleep || pet->stage == PET_STAGE_EGG) {
        return pet->asleep ? PET_ACTION_ASLEEP : PET_ACTION_REFUSED;
    }
    if (pet->hunger >= 950) {
        return PET_ACTION_FULL;
    }

    uint16_t hunger_before = pet->hunger;
    if (snack) {
        uint8_t chef_bonus = pet_career_get(pet) == PET_CAREER_CHEF
                                 ? pet_career_bonus_percent(pet) : 0;
        pet->hunger = clamp_u16(
            pet->hunger + career_boost(110, chef_bonus), PET_STAT_MAX);
        pet->happiness = clamp_u16(
            pet->happiness + career_boost(180, chef_bonus), PET_STAT_MAX);
        pet->health = clamp_u16(
            (int)pet->health - (25 > chef_bonus ? 25 - chef_bonus : 0),
            PET_STAT_MAX);
        pet->energy = clamp_u16(
            pet->energy + career_boost(15, chef_bonus), PET_STAT_MAX);
        pet->weight = clamp_u16(pet->weight + 2, 999);
    } else {
        uint8_t chef_bonus = pet_career_get(pet) == PET_CAREER_CHEF
                                 ? pet_career_bonus_percent(pet) : 0;
        pet->hunger = clamp_u16(
            pet->hunger + career_boost(300, chef_bonus), PET_STAT_MAX);
        pet->happiness = clamp_u16(
            pet->happiness + career_boost(35, chef_bonus), PET_STAT_MAX);
        pet->health = clamp_u16(
            pet->health + career_boost(10, chef_bonus), PET_STAT_MAX);
        pet->energy = clamp_u16(
            pet->energy + career_boost(40, chef_bonus), PET_STAT_MAX);
        pet->weight = clamp_u16(pet->weight + 1, 999);
    }
    pet_note_food_consumed(
        pet, pet->hunger > hunger_before
                 ? (uint16_t)(pet->hunger - hunger_before) : 0);
    pet->care_score = clamp_u16(pet->care_score + 6, PET_STAT_MAX);
    return PET_ACTION_OK;
}

pet_action_result_t pet_pet_pet(pet_state_t *pet)
{
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->asleep) {
        return PET_ACTION_ASLEEP;
    }
    if (pet->stage == PET_STAGE_EGG) {
        pet->hatch_progress = clamp_u16(pet->hatch_progress + 140, PET_STAT_MAX);
        pet->happiness = clamp_u16(pet->happiness + 20, PET_STAT_MAX);
        if (pet->hatch_progress >= PET_STAT_MAX) {
            pet->age_seconds = PET_EGG_SECONDS;
            pet->stage = PET_STAGE_BABY;
            pet->hatch_progress = PET_STAT_MAX;
        }
    } else {
        uint8_t artist_bonus = pet_career_get(pet) == PET_CAREER_ARTIST
                                   ? pet_career_bonus_percent(pet) : 0;
        pet->happiness = clamp_u16(
            pet->happiness + career_boost(90, artist_bonus), PET_STAT_MAX);
        pet->care_score = clamp_u16(pet->care_score + 8, PET_STAT_MAX);
    }
    return PET_ACTION_OK;
}

pet_action_result_t pet_clean(pet_state_t *pet)
{
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->stage == PET_STAGE_EGG) {
        return PET_ACTION_REFUSED;
    }
    if (pet->asleep) {
        return PET_ACTION_ASLEEP;
    }
    if (pet->hygiene >= 980 && pet->poops == 0) {
        return PET_ACTION_ALREADY_CLEAN;
    }
    /* A full clean also removes the poop-related illness risk source. */
    pet->hygiene = PET_STAT_MAX;
    pet->poops = 0;
    pet->poop_timer_seconds = 0;
    pet->neglect_seconds = 0;
    pet->happiness = clamp_u16(pet->happiness + 25, PET_STAT_MAX);
    pet->health = clamp_u16(pet->health + 70, PET_STAT_MAX);
    pet->care_score = clamp_u16(pet->care_score + 10, PET_STAT_MAX);
    return PET_ACTION_OK;
}

pet_action_result_t pet_sleep_readiness(const pet_state_t *pet)
{
    if (pet == NULL) {
        return PET_ACTION_REFUSED;
    }
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->stage == PET_STAGE_EGG) {
        return PET_ACTION_REFUSED;
    }
    if (pet->hunger < PET_SLEEP_MIN_HUNGER) {
        return PET_ACTION_TOO_HUNGRY;
    }
    if (pet->hygiene < PET_SLEEP_MIN_HYGIENE ||
        pet->poops > PET_SLEEP_MAX_POOPS) {
        return PET_ACTION_TOO_DIRTY;
    }
    return PET_ACTION_OK;
}

pet_action_result_t pet_toggle_sleep(pet_state_t *pet)
{
    if (pet == NULL) {
        return PET_ACTION_REFUSED;
    }
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->stage == PET_STAGE_EGG) {
        return PET_ACTION_REFUSED;
    }
    if (!pet->asleep) {
        pet_action_result_t readiness = pet_sleep_readiness(pet);
        if (readiness != PET_ACTION_OK) {
            return readiness;
        }
    }
    pet->asleep = !pet->asleep;
    pet->evolution_flags &=
        (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                    PET_STATE_FLAG_NIGHT_SLEEP);
    return PET_ACTION_OK;
}

bool pet_is_hospitalized(const pet_state_t *pet)
{
    return pet != NULL && pet->sick &&
           pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL;
}

bool pet_is_auto_sleeping(const pet_state_t *pet)
{
    return pet != NULL && pet->asleep &&
           (pet->evolution_flags & PET_STATE_FLAG_AUTO_SLEEP) != 0;
}

bool pet_is_night_sleeping(const pet_state_t *pet)
{
    return pet != NULL && pet->asleep &&
           (pet->evolution_flags & PET_STATE_FLAG_NIGHT_SLEEP) != 0;
}

pet_treatment_result_t pet_treat(pet_state_t *pet, pet_medicine_t medicine)
{
    if (pet == NULL || !pet->sick) {
        return PET_TREATMENT_NOT_SICK;
    }
    if (pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL) {
        return PET_TREATMENT_HOSPITALIZED;
    }
    if (pet->disease_phase == PET_DISEASE_PHASE_TREATING) {
        return PET_TREATMENT_WAITING;
    }
    if (pet->disease_phase == PET_DISEASE_PHASE_REVIEW ||
        pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
        return PET_TREATMENT_NOT_READY;
    }
    if (medicine <= PET_MEDICINE_NONE || medicine > PET_MEDICINE_FEVER) {
        return PET_TREATMENT_WRONG;
    }
    if ((uint8_t)medicine == pet->disease_type) {
        uint8_t medic_bonus = pet_career_get(pet) == PET_CAREER_MEDIC
                                  ? pet_career_bonus_percent(pet) : 0;
        pet->medicine_type = (uint8_t)medicine;
        pet->disease_phase = PET_DISEASE_PHASE_TREATING;
        pet->treatment_seconds = 0;
        pet->health = clamp_u16(
            (int)pet->health + career_boost(180, medic_bonus),
            PET_STAT_MAX);
        pet->happiness = clamp_u16((int)pet->happiness - 10, PET_STAT_MAX);
        pet->care_score = clamp_u16(pet->care_score + 8, PET_STAT_MAX);
        return PET_TREATMENT_OK;
    }

    if (pet->failed_treatments < 3) {
        ++pet->failed_treatments;
    }
    pet->health = clamp_u16((int)pet->health - 60, PET_STAT_MAX);
    pet->happiness = clamp_u16((int)pet->happiness - 30, PET_STAT_MAX);
    pet->care_mistakes = clamp_u16(pet->care_mistakes + 1, UINT16_MAX);
    if (pet->failed_treatments >= 2) {
        enter_hospital(pet);
        return PET_TREATMENT_HOSPITALIZED;
    }
    return PET_TREATMENT_WRONG;
}

uint16_t pet_medicine_price(pet_medicine_t medicine)
{
    static const uint16_t prices[PET_MEDICINE_FEVER + 1] = {
        0, 20, 25, 35,
    };
    return medicine <= PET_MEDICINE_FEVER ? prices[medicine] : 0;
}

pet_treatment_result_t pet_checkup(pet_state_t *pet)
{
    if (pet == NULL || !pet->sick) {
        return PET_TREATMENT_NOT_SICK;
    }
    if (pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL) {
        return PET_TREATMENT_HOSPITALIZED;
    }
    if (pet->disease_phase != PET_DISEASE_PHASE_REVIEW &&
        pet->disease_phase != PET_DISEASE_PHASE_POST_HOSPITAL) {
        return PET_TREATMENT_NOT_READY;
    }
    if (!recovery_ready(pet)) {
        uint8_t medic_bonus = pet_career_get(pet) == PET_CAREER_MEDIC
                                  ? pet_career_bonus_percent(pet) : 0;
        if (pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
            pet->treatment_seconds = 0;
        }
        pet->health = clamp_u16(
            (int)pet->health + career_boost(60, medic_bonus),
            PET_STAT_MAX);
        return PET_TREATMENT_NEEDS_CARE;
    }
    uint8_t medic_bonus = pet_career_get(pet) == PET_CAREER_MEDIC
                              ? pet_career_bonus_percent(pet) : 0;
    clear_disease(pet);
    pet->health = clamp_u16(
        (int)pet->health + career_boost(120, medic_bonus), PET_STAT_MAX);
    pet->happiness = clamp_u16((int)pet->happiness + 50, PET_STAT_MAX);
    pet->care_score = clamp_u16(pet->care_score + 20, PET_STAT_MAX);
    return PET_TREATMENT_CURED;
}

pet_action_result_t pet_heal(pet_state_t *pet)
{
    pet_treatment_result_t result = pet_checkup(pet);
    return result == PET_TREATMENT_CURED ? PET_ACTION_OK :
           result == PET_TREATMENT_HOSPITALIZED ? PET_ACTION_HOSPITALIZED :
           result == PET_TREATMENT_NOT_SICK ? PET_ACTION_NOT_SICK :
           PET_ACTION_RECOVERING;
}

pet_action_result_t pet_discipline(pet_state_t *pet)
{
    if (pet_is_hospitalized(pet)) {
        return PET_ACTION_HOSPITALIZED;
    }
    if (pet->asleep || pet->stage == PET_STAGE_EGG) {
        return pet->asleep ? PET_ACTION_ASLEEP : PET_ACTION_REFUSED;
    }
    if (pet_needs_attention(pet) || pet->discipline >= 950) {
        return PET_ACTION_REFUSED;
    }
    pet->discipline = clamp_u16(pet->discipline + 150, PET_STAT_MAX);
    pet->happiness = clamp_u16((int)pet->happiness - 30, PET_STAT_MAX);
    pet->care_score = clamp_u16(pet->care_score + 5, PET_STAT_MAX);
    return PET_ACTION_OK;
}

void pet_apply_game_reward(pet_state_t *pet, const pet_game_reward_t *reward)
{
    if (pet == NULL || reward == NULL) {
        return;
    }
    pet->happiness = clamp_u16(pet->happiness + reward->happiness, PET_STAT_MAX);
    pet->energy = clamp_u16(pet->energy + reward->energy, PET_STAT_MAX);
    pet->health = clamp_u16(pet->health + reward->health, PET_STAT_MAX);
    pet->strength = clamp_u16(pet->strength + reward->strength, PET_STAT_MAX);
    for (size_t i = 0; i < sizeof(pet->explore_found_mask) /
                           sizeof(pet->explore_found_mask[0]); ++i) {
        pet->explore_found_mask[i] |= reward->seed_mask[i];
    }
    uint16_t seed_count = 0;
    for (size_t i = 0; i < sizeof(pet->explore_found_mask) /
                           sizeof(pet->explore_found_mask[0]); ++i) {
        seed_count += (uint16_t)__builtin_popcount(pet->explore_found_mask[i]);
    }
    pet->seeds_found = seed_count;
    pet->coins = clamp_u16(pet->coins + reward->coins, UINT16_MAX);
    pet->care_score = clamp_u16(pet->care_score + (reward->score > 0 ? 5 : 1), PET_STAT_MAX);
    if (reward->victory && reward->count_battle_win) {
        pet->battle_wins = clamp_u16(pet->battle_wins + 1, UINT16_MAX);
    }
}

uint16_t pet_shop_price(pet_shop_item_t item)
{
    static const uint16_t prices[PET_SHOP_ITEM_COUNT] = {
        [PET_SHOP_PROTEIN] = 50,
        [PET_SHOP_SOAP] = 25,
        [PET_SHOP_RIBBON] = 100,
        [PET_SHOP_CROWN] = 220,
        [PET_SHOP_BLANKET_CORAL] = 0,
        [PET_SHOP_BLANKET_MINT] = 80,
        [PET_SHOP_BLANKET_LAVENDER] = 110,
        [PET_SHOP_BLANKET_LEMON] = 140,
        [PET_SHOP_BLANKET_SKY] = 160,
        [PET_SHOP_BLANKET_CHERRY] = 190,
        [PET_SHOP_BLANKET_OCEAN] = 230,
        [PET_SHOP_BLANKET_FOREST] = 280,
        [PET_SHOP_BLANKET_GALAXY] = 350,
        [PET_SHOP_BLANKET_RAINBOW] = 500,
        [PET_SHOP_FLOOR_WOOD] = 0,
        [PET_SHOP_FLOOR_SAKURA] = 90,
        [PET_SHOP_FLOOR_OCEAN_TILE] = 150,
        [PET_SHOP_FLOOR_MEADOW_TILE] = 220,
        [PET_SHOP_FLOOR_GALAXY_STONE] = 360,
        [PET_SHOP_FLOOR_CREAM_CHECKER] = 180,
        [PET_SHOP_FLOOR_WARM_BRICK] = 280,
        [PET_SHOP_FLOOR_MOON_MARBLE] = 420,
        [PET_SHOP_WALL_MINT] = 0,
        [PET_SHOP_WALL_SAKURA] = 80,
        [PET_SHOP_WALL_OCEAN] = 140,
        [PET_SHOP_WALL_FOREST] = 200,
        [PET_SHOP_WALL_GALAXY] = 320,
        [PET_SHOP_WALL_CLOUD] = 180,
        [PET_SHOP_WALL_PEACH_STRIPE] = 240,
        [PET_SHOP_WALL_LATTE_BRICK] = 380,
    };
    return item < PET_SHOP_ITEM_COUNT ? prices[item] : 0;
}

bool pet_shop_item_blanket_color(pet_shop_item_t item,
                                 pet_blanket_color_t *color)
{
    if (color == NULL) {
        return false;
    }
    switch (item) {
    case PET_SHOP_BLANKET_CORAL:
        *color = PET_BLANKET_CORAL;
        return true;
    case PET_SHOP_BLANKET_MINT:
        *color = PET_BLANKET_MINT;
        return true;
    case PET_SHOP_BLANKET_LAVENDER:
        *color = PET_BLANKET_LAVENDER;
        return true;
    case PET_SHOP_BLANKET_LEMON:
        *color = PET_BLANKET_LEMON;
        return true;
    default:
        return false;
    }
}

static uint16_t blanket_owned_bit(pet_blanket_color_t color)
{
    if (color <= PET_BLANKET_CORAL || color >= PET_BLANKET_COLOR_COUNT) {
        return 0;
    }
    return (uint16_t)(1u << (PET_BLANKET_OWNED_SHIFT + color - 1u));
}

pet_blanket_color_t pet_blanket_color(const pet_state_t *pet)
{
    if (pet == NULL) {
        return PET_BLANKET_CORAL;
    }
    uint8_t color =
        (pet->accessories & PET_BLANKET_COLOR_MASK) >>
        PET_BLANKET_COLOR_SHIFT;
    return color < PET_BLANKET_COLOR_COUNT
               ? (pet_blanket_color_t)color : PET_BLANKET_CORAL;
}

bool pet_blanket_owned(const pet_state_t *pet, pet_blanket_color_t color)
{
    if (pet == NULL || color >= PET_BLANKET_COLOR_COUNT) {
        return false;
    }
    if (color == PET_BLANKET_CORAL) {
        return true;
    }
    return (pet->accessories & blanket_owned_bit(color)) != 0;
}

bool pet_blanket_select(pet_state_t *pet, pet_blanket_color_t color)
{
    if (pet == NULL || color >= PET_BLANKET_COLOR_COUNT ||
        !pet_blanket_owned(pet, color)) {
        return false;
    }
    pet->accessories =
        (uint16_t)((pet->accessories & ~PET_BLANKET_COLOR_MASK) |
                   ((uint16_t)color << PET_BLANKET_COLOR_SHIFT));
    return true;
}

pet_shop_result_t pet_shop_buy(pet_state_t *pet, pet_shop_item_t item)
{
    if (pet == NULL || item >= PET_SHOP_ITEM_COUNT) {
        return PET_SHOP_OWNED;
    }
    if (item <= PET_SHOP_STAR_FRUIT ||
        item >= PET_SHOP_BLANKET_CORAL) {
        return PET_SHOP_OWNED;
    }
    /* Food and bedding purchases are delegated to their dedicated stores. */
    pet_blanket_color_t blanket_color;
    if (pet_shop_item_blanket_color(item, &blanket_color)) {
        if (pet_blanket_owned(pet, blanket_color)) {
            pet_blanket_select(pet, blanket_color);
            return PET_SHOP_OK;
        }
        uint16_t price = pet_shop_price(item);
        if (pet->coins < price) {
            return PET_SHOP_NOT_ENOUGH;
        }
        pet->coins -= price;
        pet->accessories |= blanket_owned_bit(blanket_color);
        pet_blanket_select(pet, blanket_color);
        pet->happiness = clamp_u16(pet->happiness + 35, PET_STAT_MAX);
        return PET_SHOP_OK;
    }
    uint16_t accessory = item == PET_SHOP_RIBBON ? 1u :
                         item == PET_SHOP_CROWN ? 2u : 0u;
    if (accessory != 0 && (pet->accessories & accessory) != 0) {
        return PET_SHOP_OWNED;
    }
    uint16_t price = pet_shop_price(item);
    if (pet->coins < price) {
        return PET_SHOP_NOT_ENOUGH;
    }
    pet->coins -= price;
    switch (item) {
    case PET_SHOP_PROTEIN:
        pet->strength = clamp_u16(pet->strength + 90, PET_STAT_MAX);
        pet->weight = clamp_u16(pet->weight + 1, 999);
        break;
    case PET_SHOP_SOAP:
        pet->hygiene = PET_STAT_MAX;
        pet->happiness = clamp_u16(pet->happiness + 25, PET_STAT_MAX);
        pet->poops = 0;
        break;
    case PET_SHOP_RIBBON:
    case PET_SHOP_CROWN:
        pet->accessories |= accessory;
        pet->happiness = clamp_u16(pet->happiness + 130, PET_STAT_MAX);
        break;
    default:
        break;
    }
    return PET_SHOP_OK;
}

uint16_t pet_stat_percent(uint16_t value)
{
    return value > PET_STAT_MAX ? 100 : (uint16_t)((uint32_t)value * 100u / PET_STAT_MAX);
}

bool pet_needs_attention(const pet_state_t *pet)
{
    return pet->sick || pet->hunger < 180 || pet->hygiene < 180 || pet->health < 300;
}

const char *pet_path_name_key(pet_path_t path)
{
    switch (path) {
    case PET_PATH_CARING:
        return "CARING";
    case PET_PATH_BATTLE:
        return "BATTLE";
    default:
        return "BALANCED";
    }
}
