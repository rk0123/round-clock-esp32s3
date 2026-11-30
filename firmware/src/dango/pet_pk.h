#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"
#include "weapon.h"

#define PET_PK_PLAYER_COUNT  2u
#define PET_PK_SHOTS_TO_WIN  2u
#define PET_PK_MAX_SHOTS     5u
#define PET_PK_CHARGE_MAX    3u

#define PET_PK_ROUND_FLAG_COMPLETE 0x01u
#define PET_PK_ROUND_FLAG_DRAW     0x02u

typedef enum {
    PET_PK_PLAYER_HOST = 0,
    PET_PK_PLAYER_GUEST,
    PET_PK_PLAYER_NONE = 0xFF,
} pet_pk_player_t;

typedef enum {
    PET_PK_ACTION_ATTACK = 0,
    PET_PK_ACTION_GUARD,
    PET_PK_ACTION_CHARGE,
    PET_PK_ACTION_COUNT,
} pet_pk_action_t;

typedef struct __attribute__((packed)) {
    uint16_t power;
    uint16_t guard;
    uint16_t focus;
    uint16_t rating;
    uint8_t stage;
    uint8_t path;
    uint8_t weapon_kind;
    uint8_t reserved;
} pet_pk_profile_t;

typedef struct __attribute__((packed)) {
    uint8_t shot;
    uint8_t action[PET_PK_PLAYER_COUNT];
    uint16_t score[PET_PK_PLAYER_COUNT];
    uint8_t winner;
    uint8_t wins[PET_PK_PLAYER_COUNT];
    uint8_t flags;
    uint8_t reserved;
} pet_pk_round_t;

typedef struct {
    pet_pk_profile_t players[PET_PK_PLAYER_COUNT];
    pet_pk_round_t last_round;
    uint32_t seed;
    uint8_t wins[PET_PK_PLAYER_COUNT];
    uint8_t charges[PET_PK_PLAYER_COUNT];
    uint8_t shot;
    uint8_t local_player;
    bool complete;
    bool draw;
} pet_pk_match_t;

bool pet_pk_profile_from_pet(pet_pk_profile_t *profile,
                             const pet_state_t *pet,
                             const weapon_state_t *weapons);
bool pet_pk_profile_valid(const pet_pk_profile_t *profile);

void pet_pk_match_start(pet_pk_match_t *match, uint32_t seed,
                        const pet_pk_profile_t *host,
                        const pet_pk_profile_t *guest,
                        uint8_t local_player);
bool pet_pk_match_valid(const pet_pk_match_t *match);
pet_pk_player_t pet_pk_match_winner(const pet_pk_match_t *match);
pet_pk_player_t pet_pk_other_player(pet_pk_player_t player);

bool pet_pk_resolve_round(pet_pk_match_t *match,
                          const uint8_t actions[PET_PK_PLAYER_COUNT],
                          pet_pk_round_t *round);
bool pet_pk_apply_round(pet_pk_match_t *match,
                        const pet_pk_round_t *round);

const char *pet_pk_action_name(pet_pk_action_t action);
