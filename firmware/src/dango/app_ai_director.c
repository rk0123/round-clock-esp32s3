#include "app_internal.h"

#include "app_weather.h"
#include "career.h"
#include "esp_random.h"
#include "farm.h"
#include "i18n.h"
#include "pet_ai.h"

#define AI_DIRECTOR_FIRST_MIN_MS 45000u
#define AI_DIRECTOR_FIRST_RANGE_MS 30000u
#define AI_DIRECTOR_GAP_MIN_MS 90000u
#define AI_DIRECTOR_GAP_RANGE_MS 60000u

static uint32_t s_next_recommendation_ms;

static uint32_t next_delay(uint32_t minimum, uint32_t range)
{
    return minimum + esp_random() % range;
}

void app_ai_director_init(void)
{
    s_next_recommendation_ms = 0;
}

static bool recommendation_allowed(pet_ai_recommendation_t recommendation)
{
    switch (recommendation) {
    case PET_AI_RECOMMEND_FEED:
        return s_pet.hunger < 900;
    case PET_AI_RECOMMEND_CLEAN:
        return s_pet.hygiene < 900 || s_pet.poops > 0;
    case PET_AI_RECOMMEND_PLAY:
        return s_pet.energy >= 100 && s_pet.hunger >= 120 &&
               s_pet.hygiene >= 150;
    case PET_AI_RECOMMEND_AFFECTION:
        return true;
    case PET_AI_RECOMMEND_FARM:
        return s_pet.stage >= PET_STAGE_BABY &&
               farm_ready_count(&s_farm) > 0;
    case PET_AI_RECOMMEND_TRAVEL:
        return s_pet.stage >= PET_STAGE_CHILD &&
               s_pet.energy >= 120 &&
               !s_travel.active &&
               s_travel.report_ready == TRAVEL_REPORT_NONE &&
               !app_weather_blocks_travel() &&
               !app_work_blocks_travel();
    case PET_AI_RECOMMEND_WORK_CENTER:
        return s_pet.stage >= PET_STAGE_ADULT &&
               pet_career_get(&s_pet) != PET_CAREER_NONE &&
               pet_career_level(&s_pet) >= 5;
    case PET_AI_RECOMMEND_REST:
        return s_pet.energy < 650;
    case PET_AI_RECOMMEND_STATUS:
        return s_pet.health < 700;
    default:
        return false;
    }
}

void app_ai_director_update(uint32_t now_ms)
{
    if (s_next_recommendation_ms == 0) {
        s_next_recommendation_ms =
            now_ms + next_delay(AI_DIRECTOR_FIRST_MIN_MS,
                                AI_DIRECTOR_FIRST_RANGE_MS);
        return;
    }
    if (s_screen != APP_SCREEN_HOME || s_pet_count == 0 ||
        s_pet.asleep || pet_is_hospitalized(&s_pet) ||
        s_travel.active || s_work.status != WORK_STATUS_IDLE ||
        (int32_t)(now_ms - s_next_recommendation_ms) < 0 ||
        s_toast_until_ms > now_ms ||
        s_view.home_speech_until_ms > now_ms) {
        return;
    }

    pet_ai_decision_t ai =
        pet_ai_decide(&s_pet, app_weather_current(), now_ms);
    if (ai.recommendation_confidence < 55 ||
        !recommendation_allowed(ai.recommendation)) {
        s_next_recommendation_ms = now_ms + 20000u;
        return;
    }

    static const i18n_key_t recommendation_keys[PET_AI_RECOMMEND_COUNT] = {
        I18N_AI_RECOMMEND_FEED,
        I18N_AI_RECOMMEND_CLEAN,
        I18N_AI_RECOMMEND_PLAY,
        I18N_AI_RECOMMEND_AFFECTION,
        I18N_AI_RECOMMEND_FARM,
        I18N_AI_RECOMMEND_TRAVEL,
        I18N_AI_RECOMMEND_WORK,
        I18N_AI_RECOMMEND_REST,
        I18N_AI_RECOMMEND_STATUS,
    };
    app_show_toast(i18n_text(recommendation_keys[ai.recommendation]), 2200);
    s_next_recommendation_ms =
        now_ms + next_delay(AI_DIRECTOR_GAP_MIN_MS,
                            AI_DIRECTOR_GAP_RANGE_MS);
}
