#include "personality.h"

#include <stddef.h>
#include <stdio.h>

static uint32_t personality_random(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return *seed;
}

static int16_t clamp_score(int value)
{
    if (value < -PET_PERSONALITY_SCORE_MAX) {
        return -PET_PERSONALITY_SCORE_MAX;
    }
    if (value > PET_PERSONALITY_SCORE_MAX) {
        return PET_PERSONALITY_SCORE_MAX;
    }
    return (int16_t)value;
}

void personality_init(pet_personality_t *personality, pet_path_t path,
                      uint32_t seed)
{
    if (personality == NULL) {
        return;
    }
    if (seed == 0) {
        seed = 0x50455253u + (uint32_t)path * 7919u;
    }
    *personality = (pet_personality_t){
        .energy = (int16_t)((int)(personality_random(&seed) % 401u) - 200),
        .perception =
            (int16_t)((int)(personality_random(&seed) % 401u) - 200),
        .decision =
            (int16_t)((int)(personality_random(&seed) % 401u) - 200),
        .lifestyle =
            (int16_t)((int)(personality_random(&seed) % 401u) - 200),
    };
    if (path == PET_PATH_CARING) {
        personality->energy += 80;
        personality->decision += 180;
    } else if (path == PET_PATH_BATTLE) {
        personality->energy += 100;
        personality->decision -= 180;
    } else {
        personality->perception += 80;
        personality->lifestyle += 80;
    }
    personality->energy = clamp_score(personality->energy);
    personality->perception = clamp_score(personality->perception);
    personality->decision = clamp_score(personality->decision);
    personality->lifestyle = clamp_score(personality->lifestyle);
}

bool personality_valid(const pet_personality_t *personality)
{
    return personality != NULL &&
           personality->energy >= -PET_PERSONALITY_SCORE_MAX &&
           personality->energy <= PET_PERSONALITY_SCORE_MAX &&
           personality->perception >= -PET_PERSONALITY_SCORE_MAX &&
           personality->perception <= PET_PERSONALITY_SCORE_MAX &&
           personality->decision >= -PET_PERSONALITY_SCORE_MAX &&
           personality->decision <= PET_PERSONALITY_SCORE_MAX &&
           personality->lifestyle >= -PET_PERSONALITY_SCORE_MAX &&
           personality->lifestyle <= PET_PERSONALITY_SCORE_MAX;
}

void personality_record(pet_personality_t *personality, int8_t energy,
                        int8_t perception, int8_t decision,
                        int8_t lifestyle, uint8_t weight)
{
    if (personality == NULL || weight == 0 ||
        (energy == 0 && perception == 0 && decision == 0 && lifestyle == 0)) {
        return;
    }
    int scale = weight;
    personality->energy =
        clamp_score(personality->energy + energy * scale);
    personality->perception =
        clamp_score(personality->perception + perception * scale);
    personality->decision =
        clamp_score(personality->decision + decision * scale);
    personality->lifestyle =
        clamp_score(personality->lifestyle + lifestyle * scale);
    if (personality->observations < UINT16_MAX) {
        ++personality->observations;
    }
}

void personality_record_care(pet_personality_t *personality,
                             pet_profile_care_t care, bool favorite)
{
    int8_t energy = 0;
    int8_t perception = 0;
    int8_t decision = 0;
    int8_t lifestyle = 0;
    switch (care) {
    case PET_PROFILE_CARE_MEAL:
    case PET_PROFILE_CARE_SNACK:
        perception = 1;
        lifestyle = 1;
        decision = favorite ? 1 : 0;
        break;
    case PET_PROFILE_CARE_CLEAN:
        perception = 1;
        lifestyle = 1;
        break;
    case PET_PROFILE_CARE_PET:
        energy = 1;
        decision = 1;
        break;
    case PET_PROFILE_CARE_MEDICINE:
        perception = 1;
        lifestyle = 1;
        break;
    case PET_PROFILE_CARE_DISCIPLINE:
        decision = -1;
        lifestyle = 1;
        break;
    default:
        break;
    }
    personality_record(personality, energy, perception, decision,
                       lifestyle, 1);
}

void personality_record_game(pet_personality_t *personality,
                             uint8_t game_index, bool explore)
{
    enum { PERSONALITY_GAME_ACTION_COUNT = 18 };
    static const int8_t effects[PERSONALITY_GAME_ACTION_COUNT][4] = {
        { 1, 0, 0, 1},
        {-1, 0,-1,-1},
        { 1, 0,-1,-1},
        {-1, 1, 0,-1},
        { 1, 0, 1, 1},
        { 1, 1, 0, 1},
        {-1,-1, 1,-1},
        {-1,-1,-1,-1},
        { 1, 0, 1, 1},
        {-1, 1, 0,-1},
        { 1, 1, 0, 1},
        { 0, 1,-1,-1},
        { 1, 1, 0, 1},
        {-1, 0, 1, 1},
        { 1, 1, 0, 1},
        { 1, 1, 0, 1},
        { 1, 1, 0, 1},
        { 1, 1, 0, 1},
    };
    if (game_index < PERSONALITY_GAME_ACTION_COUNT) {
        personality_record(personality, effects[game_index][0],
                           effects[game_index][1],
                           effects[game_index][2],
                           effects[game_index][3],
                           explore ? 2 : 1);
    }
}

int16_t personality_score(const pet_personality_t *personality,
                          pet_personality_axis_t axis)
{
    if (personality == NULL) {
        return 0;
    }
    switch (axis) {
    case PET_PERSONALITY_ENERGY:
        return personality->energy;
    case PET_PERSONALITY_PERCEPTION:
        return personality->perception;
    case PET_PERSONALITY_DECISION:
        return personality->decision;
    case PET_PERSONALITY_LIFESTYLE:
        return personality->lifestyle;
    default:
        return 0;
    }
}

uint8_t personality_confidence(const pet_personality_t *personality)
{
    if (personality == NULL) {
        return 0;
    }
    uint32_t confidence = personality->observations * 5u;
    return confidence > 100u ? 100u : (uint8_t)confidence;
}

bool personality_stable(const pet_personality_t *personality)
{
    return personality != NULL && personality->observations >= 16;
}

void personality_code(const pet_personality_t *personality, char code[5])
{
    if (code == NULL) {
        return;
    }
    if (personality == NULL) {
        snprintf(code, 5, "----");
        return;
    }
    code[0] = personality->energy >= 0 ? 'E' : 'I';
    code[1] = personality->perception >= 0 ? 'N' : 'S';
    code[2] = personality->decision >= 0 ? 'F' : 'T';
    code[3] = personality->lifestyle >= 0 ? 'P' : 'J';
    code[4] = '\0';
}
