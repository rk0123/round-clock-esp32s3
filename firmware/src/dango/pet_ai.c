#include "pet_ai.h"

#include <math.h>
#include <stddef.h>
#include <time.h>

#include "app_config.h"
#include "pet_ai_model.h"
#include "profile.h"
#include "time_service.h"

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    return value > maximum ? maximum : value;
}

static float stat_need(uint16_t value)
{
    return clampf((float)(PET_STAT_MAX - value) / PET_STAT_MAX, 0.0f, 1.0f);
}

static float signed_axis(int16_t value)
{
    return clampf((float)value / PET_PERSONALITY_SCORE_MAX, -1.0f, 1.0f);
}

static void build_features(const pet_state_t *pet,
                           const weather_state_t *weather,
                           uint32_t now_ms, float features[PET_AI_INPUT_COUNT])
{
    features[0] = stat_need(pet->hunger);
    features[1] = stat_need(pet->happiness);
    features[2] = stat_need(pet->energy);
    features[3] = stat_need(pet->hygiene);
    features[4] = stat_need(pet->health);
    features[5] = clampf((float)pet->poops / 4.0f, 0.0f, 1.0f);
    features[6] = pet->sick || pet->frailty_seconds > 0 ? 1.0f : 0.0f;
    features[7] =
        clampf((float)pet->profile.bond / PET_STAT_MAX, 0.0f, 1.0f);
    features[8] = clampf((float)pet->stage / PET_STAGE_ADULT,
                         0.25f, 1.0f);
    features[9] = signed_axis(pet->profile.personality.energy);
    features[10] = signed_axis(pet->profile.personality.perception);
    features[11] = signed_axis(pet->profile.personality.decision);
    features[12] = signed_axis(pet->profile.personality.lifestyle);

    struct tm local_time;
    bool has_time = time_service_get_local_tm(&local_time);
    bool night = has_time
                     ? local_time.tm_hour < 7 || local_time.tm_hour >= 21
                     : ((now_ms / 3600000u) & 1u) != 0;
    features[13] = night ? 1.0f : 0.0f;
    features[14] =
        weather != NULL && weather_is_severe(weather) ? 1.0f : 0.0f;
    features[15] =
        clampf((float)pet->profile.daily_play / PET_DAILY_PLAY_TARGET,
              0.0f, 1.0f);
}

typedef struct {
    uint8_t class_index;
    uint8_t confidence;
} ai_head_result_t;

static ai_head_result_t classify_head(
    const float hidden[PET_AI_HIDDEN_COUNT],
    const float *weights, const float *biases, uint8_t class_count)
{
    float logits[PET_AI_RECOMMENDATION_COUNT];
    uint8_t best = 0;
    for (uint8_t output = 0; output < class_count; ++output) {
        float sum = biases[output];
        for (uint8_t h = 0; h < PET_AI_HIDDEN_COUNT; ++h) {
            sum += hidden[h] * weights[h * class_count + output];
        }
        logits[output] = sum;
        if (sum > logits[best]) {
            best = output;
        }
    }

    float exponential_sum = 0.0f;
    float best_exponential = 0.0f;
    for (uint8_t output = 0; output < class_count; ++output) {
        float value = expf(logits[output] - logits[best]);
        exponential_sum += value;
        if (output == best) {
            best_exponential = value;
        }
    }
    return (ai_head_result_t){
        .class_index = best,
        .confidence =
            exponential_sum > 0.0f
                ? (uint8_t)clampf(best_exponential * 100.0f / exponential_sum,
                                  0.0f, 100.0f)
                : 0,
    };
}

pet_ai_decision_t pet_ai_decide(const pet_state_t *pet,
                                const weather_state_t *weather,
                                uint32_t now_ms)
{
    pet_ai_decision_t result = {
        .intent = PET_AI_INTENT_CHAT,
        .recommendation = PET_AI_RECOMMEND_PLAY,
        .event_category = PET_AI_EVENT_SOCIAL,
        .tone = PET_AI_TONE_CALM,
    };
    if (pet == NULL) {
        return result;
    }

    float features[PET_AI_INPUT_COUNT];
    build_features(pet, weather, now_ms, features);
    float hidden[PET_AI_HIDDEN_COUNT];
    for (uint8_t h = 0; h < PET_AI_HIDDEN_COUNT; ++h) {
        float sum = PET_AI_B1[h];
        for (uint8_t i = 0; i < PET_AI_INPUT_COUNT; ++i) {
            sum += features[i] * PET_AI_W1[i][h];
        }
        hidden[h] = sum > 0.0f ? sum : 0.0f;
    }

    ai_head_result_t behavior =
        classify_head(hidden, (const float *)PET_AI_W_BEHAVIOR,
                      PET_AI_B_BEHAVIOR, PET_AI_BEHAVIOR_COUNT);
    ai_head_result_t recommendation =
        classify_head(hidden, (const float *)PET_AI_W_RECOMMENDATION,
                      PET_AI_B_RECOMMENDATION, PET_AI_RECOMMENDATION_COUNT);
    ai_head_result_t event =
        classify_head(hidden, (const float *)PET_AI_W_EVENT,
                      PET_AI_B_EVENT, PET_AI_EVENT_COUNT);
    ai_head_result_t tone =
        classify_head(hidden, (const float *)PET_AI_W_TONE,
                      PET_AI_B_TONE, PET_AI_TONE_COUNT);
    result.intent = (pet_ai_intent_t)behavior.class_index;
    result.recommendation =
        (pet_ai_recommendation_t)recommendation.class_index;
    result.event_category =
        (pet_ai_event_category_t)event.class_index;
    result.tone = (pet_ai_tone_t)tone.class_index;
    result.intent_confidence = behavior.confidence;
    result.recommendation_confidence = recommendation.confidence;
    result.event_confidence = event.confidence;
    result.tone_confidence = tone.confidence;
    return result;
}

const char *pet_ai_intent_name(pet_ai_intent_t intent)
{
    static const char *const names[PET_AI_INTENT_COUNT] = {
        "EAT", "REST", "CLEAN", "PLAY", "AFFECTION", "EXPLORE", "CHAT",
    };
    return intent < PET_AI_INTENT_COUNT ? names[intent] : "UNKNOWN";
}

const char *pet_ai_recommendation_name(pet_ai_recommendation_t recommendation)
{
    static const char *const names[PET_AI_RECOMMEND_COUNT] = {
        "FEED", "CLEAN", "PLAY", "AFFECTION", "FARM",
        "TRAVEL", "WORK_CENTER", "REST", "STATUS",
    };
    return recommendation < PET_AI_RECOMMEND_COUNT
               ? names[recommendation] : "UNKNOWN";
}

const char *pet_ai_event_name(pet_ai_event_category_t category)
{
    static const char *const names[PET_AI_EVENT_COUNT] = {
        "SOCIAL", "DISCOVERY", "WEATHER", "FOOD",
        "GAME", "CARE", "MYSTERY",
    };
    return category < PET_AI_EVENT_COUNT ? names[category] : "UNKNOWN";
}

const char *pet_ai_tone_name(pet_ai_tone_t tone)
{
    static const char *const names[PET_AI_TONE_COUNT] = {
        "CHEERFUL", "CALM", "PLAYFUL", "CONCERNED",
    };
    return tone < PET_AI_TONE_COUNT ? names[tone] : "UNKNOWN";
}

uint32_t pet_ai_model_version(void)
{
    return PET_AI_MODEL_VERSION;
}
