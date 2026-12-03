#include "pet_pk.h"

#include <stddef.h>

static uint16_t clamp_stat(int value)
{
    if (value < 1) {
        return 1;
    }
    if (value > 1200) {
        return 1200;
    }
    return (uint16_t)value;
}

static int positive_abs(int value)
{
    return value < 0 ? -value : value;
}

static uint16_t pk_roll(uint32_t seed, uint8_t shot, uint8_t player)
{
    uint32_t value =
        seed ^ ((uint32_t)(shot + 1u) * 0x9E3779B9u) ^
        ((uint32_t)(player + 1u) * 0x85EBCA6Bu);
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return (uint16_t)(value % 41u);
}

static uint16_t action_score(const pet_pk_profile_t *profile,
                             uint8_t charge, uint8_t action,
                             uint8_t opponent_action, uint8_t shot,
                             uint8_t player, uint32_t seed)
{
    int score;
    if (action == PET_PK_ACTION_ATTACK) {
        score = profile->power + charge * 65;
    } else if (action == PET_PK_ACTION_GUARD) {
        score = profile->guard / 2 + profile->focus / 4;
    } else {
        score = profile->focus / 2 + charge * 20;
    }

    if ((action == PET_PK_ACTION_ATTACK &&
         opponent_action == PET_PK_ACTION_CHARGE) ||
        (action == PET_PK_ACTION_GUARD &&
         opponent_action == PET_PK_ACTION_ATTACK) ||
        (action == PET_PK_ACTION_CHARGE &&
         opponent_action == PET_PK_ACTION_GUARD)) {
        score += 160;
    }
    score += pk_roll(seed, shot, player);
    return score > UINT16_MAX ? UINT16_MAX : (uint16_t)score;
}

bool pet_pk_profile_valid(const pet_pk_profile_t *profile)
{
    return profile != NULL &&
           profile->power >= 1 && profile->power <= 1200 &&
           profile->guard >= 1 && profile->guard <= 1200 &&
           profile->focus >= 1 && profile->focus <= 1200 &&
           profile->rating >= 1 && profile->rating <= 1200 &&
           profile->stage <= PET_STAGE_ADULT &&
           profile->path <= PET_PATH_BATTLE &&
           profile->weapon_kind < PET_WEAPON_COUNT;
}

bool pet_pk_profile_from_pet(pet_pk_profile_t *profile,
                             const pet_state_t *pet,
                             const weapon_state_t *weapons)
{
    if (profile == NULL || pet == NULL) {
        return false;
    }
    uint8_t weapon = PET_WEAPON_NONE;
    if (weapons != NULL && weapons->equipped > PET_WEAPON_NONE &&
        weapons->equipped < PET_WEAPON_COUNT &&
        weapon_is_owned(weapons, (pet_weapon_t)weapons->equipped) &&
        weapons->durability[weapons->equipped] > 0) {
        weapon = weapons->equipped;
    }

    int power = 80 + pet->strength / 2 + pet->stage * 18 +
                pet->training_count * 2;
    int guard = 60 + pet->discipline / 3 + pet->health / 10;
    int focus = 60 +
                positive_abs(pet->profile.personality.decision) / 18 +
                positive_abs(pet->profile.personality.perception) / 24 +
                positive_abs(pet->profile.personality.energy) / 30;

    if (pet->path == PET_PATH_BATTLE) {
        power += 45;
        focus += 10;
    } else if (pet->path == PET_PATH_CARING) {
        guard += 45;
    } else {
        focus += 25;
    }

    switch ((pet_weapon_t)weapon) {
    case PET_WEAPON_BUBBLE_WAND:
        focus += 20;
        break;
    case PET_WEAPON_STAR_HAMMER:
        power += 45;
        break;
    case PET_WEAPON_RAINBOW_BLADE:
        power += 20;
        guard += 20;
        break;
    case PET_WEAPON_ANCIENT_FANG:
        power += 30;
        focus += 30;
        break;
    default:
        break;
    }

    uint16_t power_stat = clamp_stat(power);
    uint16_t guard_stat = clamp_stat(guard);
    uint16_t focus_stat = clamp_stat(focus);
    *profile = (pet_pk_profile_t){
        .power = power_stat,
        .guard = guard_stat,
        .focus = focus_stat,
        .rating = clamp_stat(
            ((uint32_t)power_stat + guard_stat + focus_stat) / 3u),
        .stage = (uint8_t)pet->stage,
        .path = (uint8_t)pet->path,
        .weapon_kind = weapon,
    };
    return pet_pk_profile_valid(profile);
}

void pet_pk_match_start(pet_pk_match_t *match, uint32_t seed,
                        const pet_pk_profile_t *host,
                        const pet_pk_profile_t *guest,
                        uint8_t local_player)
{
    if (match == NULL) {
        return;
    }
    *match = (pet_pk_match_t){0};
    match->seed = seed != 0 ? seed : 1u;
    match->local_player =
        local_player < PET_PK_PLAYER_COUNT ? local_player
                                           : PET_PK_PLAYER_HOST;
    if (host != NULL) {
        match->players[PET_PK_PLAYER_HOST] = *host;
    }
    if (guest != NULL) {
        match->players[PET_PK_PLAYER_GUEST] = *guest;
    }
}

bool pet_pk_match_valid(const pet_pk_match_t *match)
{
    if (match == NULL || match->seed == 0 ||
        match->local_player >= PET_PK_PLAYER_COUNT ||
        match->shot > PET_PK_MAX_SHOTS ||
        match->wins[0] > PET_PK_SHOTS_TO_WIN ||
        match->wins[1] > PET_PK_SHOTS_TO_WIN ||
        match->charges[0] > PET_PK_CHARGE_MAX ||
        match->charges[1] > PET_PK_CHARGE_MAX ||
        !pet_pk_profile_valid(&match->players[0]) ||
        !pet_pk_profile_valid(&match->players[1])) {
        return false;
    }
    return true;
}

pet_pk_player_t pet_pk_match_winner(const pet_pk_match_t *match)
{
    if (match == NULL || !match->complete || match->draw ||
        match->wins[0] == match->wins[1]) {
        return PET_PK_PLAYER_NONE;
    }
    return match->wins[0] > match->wins[1]
               ? PET_PK_PLAYER_HOST : PET_PK_PLAYER_GUEST;
}

pet_pk_player_t pet_pk_other_player(pet_pk_player_t player)
{
    if (player == PET_PK_PLAYER_HOST) {
        return PET_PK_PLAYER_GUEST;
    }
    if (player == PET_PK_PLAYER_GUEST) {
        return PET_PK_PLAYER_HOST;
    }
    return PET_PK_PLAYER_NONE;
}

static void apply_round_commands(pet_pk_match_t *match,
                                 const uint8_t actions[PET_PK_PLAYER_COUNT])
{
    for (uint8_t i = 0; i < PET_PK_PLAYER_COUNT; ++i) {
        if (actions[i] == PET_PK_ACTION_CHARGE &&
            match->charges[i] < PET_PK_CHARGE_MAX) {
            ++match->charges[i];
        }
    }
}

static void apply_round_state(pet_pk_match_t *match,
                              const pet_pk_round_t *round)
{
    apply_round_commands(match, round->action);
    for (uint8_t i = 0; i < PET_PK_PLAYER_COUNT; ++i) {
        match->wins[i] = round->wins[i];
    }
    match->last_round = *round;
    match->shot = round->shot;
    match->draw = (round->flags & PET_PK_ROUND_FLAG_DRAW) != 0;
    match->complete =
        (round->flags & PET_PK_ROUND_FLAG_COMPLETE) != 0;
}

bool pet_pk_resolve_round(pet_pk_match_t *match,
                          const uint8_t actions[PET_PK_PLAYER_COUNT],
                          pet_pk_round_t *round)
{
    if (match == NULL || actions == NULL || round == NULL ||
        match->complete || match->shot >= PET_PK_MAX_SHOTS ||
        !pet_pk_match_valid(match) ||
        actions[0] >= PET_PK_ACTION_COUNT ||
        actions[1] >= PET_PK_ACTION_COUNT) {
        return false;
    }

    uint8_t shot = (uint8_t)(match->shot + 1u);
    uint16_t score[PET_PK_PLAYER_COUNT];
    for (uint8_t player = 0; player < PET_PK_PLAYER_COUNT; ++player) {
        uint8_t opponent =
            (uint8_t)(player == PET_PK_PLAYER_HOST
                          ? PET_PK_PLAYER_GUEST : PET_PK_PLAYER_HOST);
        score[player] = action_score(
            &match->players[player], match->charges[player],
            actions[player], actions[opponent], shot, player,
            match->seed);
    }

    bool has_attack =
        actions[0] == PET_PK_ACTION_ATTACK ||
        actions[1] == PET_PK_ACTION_ATTACK;
    bool damaging_round = has_attack;

    uint8_t winner = PET_PK_PLAYER_NONE;
    if (damaging_round && score[0] > score[1]) {
        winner = PET_PK_PLAYER_HOST;
    } else if (damaging_round && score[1] > score[0]) {
        winner = PET_PK_PLAYER_GUEST;
    }

    uint8_t wins[PET_PK_PLAYER_COUNT] = {
        match->wins[0],
        match->wins[1],
    };
    if (winner < PET_PK_PLAYER_COUNT &&
        wins[winner] < PET_PK_SHOTS_TO_WIN) {
        ++wins[winner];
    }

    bool complete = wins[0] >= PET_PK_SHOTS_TO_WIN ||
                    wins[1] >= PET_PK_SHOTS_TO_WIN ||
                    shot >= PET_PK_MAX_SHOTS;
    bool draw = complete && wins[0] == wins[1];
    *round = (pet_pk_round_t){
        .shot = shot,
        .winner = winner,
        .flags = (uint8_t)((complete ? PET_PK_ROUND_FLAG_COMPLETE : 0u) |
                           (draw ? PET_PK_ROUND_FLAG_DRAW : 0u)),
    };
    for (uint8_t i = 0; i < PET_PK_PLAYER_COUNT; ++i) {
        round->action[i] = actions[i];
        round->score[i] = score[i];
        round->wins[i] = wins[i];
    }
    apply_round_state(match, round);
    return true;
}

bool pet_pk_apply_round(pet_pk_match_t *match,
                        const pet_pk_round_t *round)
{
    if (match == NULL || round == NULL || match->complete ||
        round->shot != match->shot + 1u ||
        round->shot > PET_PK_MAX_SHOTS ||
        round->action[0] >= PET_PK_ACTION_COUNT ||
        round->action[1] >= PET_PK_ACTION_COUNT ||
        (round->winner != PET_PK_PLAYER_NONE &&
         round->winner >= PET_PK_PLAYER_COUNT) ||
        round->wins[0] > PET_PK_SHOTS_TO_WIN ||
        round->wins[1] > PET_PK_SHOTS_TO_WIN) {
        return false;
    }
    apply_round_state(match, round);
    return true;
}

const char *pet_pk_action_name(pet_pk_action_t action)
{
    static const char *const names[PET_PK_ACTION_COUNT] = {
        "ATTACK", "GUARD", "CHARGE",
    };
    return action < PET_PK_ACTION_COUNT ? names[action] : "";
}
