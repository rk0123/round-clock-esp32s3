#pragma once

#include <stdint.h>

#include "dango_pet.h"
#include "weather.h"

typedef enum {
    PET_AI_INTENT_EAT = 0,
    PET_AI_INTENT_REST,
    PET_AI_INTENT_CLEAN,
    PET_AI_INTENT_PLAY,
    PET_AI_INTENT_AFFECTION,
    PET_AI_INTENT_EXPLORE,
    PET_AI_INTENT_CHAT,
    PET_AI_INTENT_COUNT,
} pet_ai_intent_t;

typedef enum {
    PET_AI_RECOMMEND_FEED = 0,
    PET_AI_RECOMMEND_CLEAN,
    PET_AI_RECOMMEND_PLAY,
    PET_AI_RECOMMEND_AFFECTION,
    PET_AI_RECOMMEND_FARM,
    PET_AI_RECOMMEND_TRAVEL,
    PET_AI_RECOMMEND_WORK_CENTER,
    PET_AI_RECOMMEND_REST,
    PET_AI_RECOMMEND_STATUS,
    PET_AI_RECOMMEND_COUNT,
} pet_ai_recommendation_t;

typedef enum {
    PET_AI_EVENT_SOCIAL = 0,
    PET_AI_EVENT_DISCOVERY,
    PET_AI_EVENT_WEATHER,
    PET_AI_EVENT_FOOD,
    PET_AI_EVENT_GAME,
    PET_AI_EVENT_CARE,
    PET_AI_EVENT_MYSTERY,
    PET_AI_EVENT_COUNT,
} pet_ai_event_category_t;

typedef enum {
    PET_AI_TONE_CHEERFUL = 0,
    PET_AI_TONE_CALM,
    PET_AI_TONE_PLAYFUL,
    PET_AI_TONE_CONCERNED,
    PET_AI_TONE_COUNT,
} pet_ai_tone_t;

typedef struct {
    pet_ai_intent_t intent;
    pet_ai_recommendation_t recommendation;
    pet_ai_event_category_t event_category;
    pet_ai_tone_t tone;
    uint8_t intent_confidence;
    uint8_t recommendation_confidence;
    uint8_t event_confidence;
    uint8_t tone_confidence;
} pet_ai_decision_t;

pet_ai_decision_t pet_ai_decide(const pet_state_t *pet,
                                const weather_state_t *weather,
                                uint32_t now_ms);
const char *pet_ai_intent_name(pet_ai_intent_t intent);
const char *pet_ai_recommendation_name(pet_ai_recommendation_t recommendation);
const char *pet_ai_event_name(pet_ai_event_category_t category);
const char *pet_ai_tone_name(pet_ai_tone_t tone);
uint32_t pet_ai_model_version(void);
