#include "social.h"

#include <stdio.h>
#include <string.h>

#include "bedding.h"
#include "career.h"
#include "floor_decor.h"
#include "travel_shop.h"
#include "wall_decor.h"

_Static_assert(sizeof(social_packet_t) <= SOCIAL_PACKET_MAX_SIZE,
               "social packet exceeds transport budget");
_Static_assert(sizeof(social_packet_t) <= 250,
               "social packet exceeds ESP-NOW payload limit");
_Static_assert(sizeof(social_card_t) <= SOCIAL_PACKET_MAX_PAYLOAD,
               "social card exceeds packet payload");
_Static_assert(sizeof(social_farm_summary_t) <= SOCIAL_PACKET_MAX_PAYLOAD,
               "farm summary exceeds packet payload");
_Static_assert(sizeof(social_pk_start_t) <= SOCIAL_PACKET_MAX_PAYLOAD,
               "pet pk start exceeds packet payload");
_Static_assert(sizeof(pet_pk_round_t) <= SOCIAL_PACKET_MAX_PAYLOAD,
               "pet pk round exceeds packet payload");

void social_state_default(social_state_t *state)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

bool social_state_valid(const social_state_t *state)
{
    if (state == NULL || state->friend_count > SOCIAL_MAX_FRIENDS) {
        return false;
    }
    for (uint8_t i = 0; i < state->friend_count; ++i) {
        const social_friend_t *friend = &state->friends[i];
        if (friend->peer_device_id == 0 ||
            friend->platform > SOCIAL_PLATFORM_RETRO_BOY ||
            friend->stage > PET_STAGE_ADULT ||
            friend->path > PET_PATH_BATTLE) {
            return false;
        }
    }
    return true;
}

social_friend_t *social_state_find_friend(social_state_t *state,
                                          uint32_t peer_device_id)
{
    if (state == NULL || peer_device_id == 0) {
        return NULL;
    }
    for (uint8_t i = 0; i < state->friend_count; ++i) {
        if (state->friends[i].peer_device_id == peer_device_id) {
            return &state->friends[i];
        }
    }
    return NULL;
}

bool social_state_record(social_state_t *state, const social_card_t *peer,
                         social_mode_t mode, uint32_t epoch,
                         uint32_t day_key, bool *reward_due)
{
    if (state == NULL || !social_card_valid(peer) ||
        mode > SOCIAL_MODE_COOP) {
        return false;
    }
    social_friend_t *friend = social_state_find_friend(
        state, peer->device_id);
    if (friend == NULL) {
        if (state->friend_count >= SOCIAL_MAX_FRIENDS) {
            friend = &state->friends[0];
            for (uint8_t i = 1; i < state->friend_count; ++i) {
                if (state->friends[i].last_seen_epoch <
                    friend->last_seen_epoch) {
                    friend = &state->friends[i];
                }
            }
        } else {
            friend = &state->friends[state->friend_count++];
        }
        memset(friend, 0, sizeof(*friend));
        friend->peer_device_id = peer->device_id;
    }

    if (epoch > friend->last_seen_epoch) {
        friend->last_seen_epoch = epoch;
    }
    if (mode == SOCIAL_MODE_FARM_HELP) {
        friend->farm_help_count =
            friend->farm_help_count < UINT16_MAX
                ? (uint16_t)(friend->farm_help_count + 1u)
                : UINT16_MAX;
        if (friend->meet_count == 0) {
            friend->meet_count = 1;
        }
    } else {
        friend->meet_count = friend->meet_count < UINT16_MAX
                                 ? (uint16_t)(friend->meet_count + 1u)
                                 : UINT16_MAX;
    }
    friend->platform = peer->platform;
    friend->stage = peer->stage;
    friend->path = peer->path;

    bool reward = day_key != 0 && friend->last_reward_day != day_key;
    if (reward) {
        friend->last_reward_day = day_key;
    }
    if (reward_due != NULL) {
        *reward_due = reward;
    }
    return true;
}

uint8_t social_platform_for_board(void)
{
#if APP_BOARD_DANGO_BOY
    return SOCIAL_PLATFORM_DANGO_BOY;
#else
    return SOCIAL_PLATFORM_RETRO_BOY;
#endif
}

void social_card_from_pet(social_card_t *card, const pet_state_t *pet,
                          const weapon_state_t *weapons,
                          uint32_t device_id, uint32_t capabilities,
                          const social_room_snapshot_t *room)
{
    if (card == NULL) {
        return;
    }
    memset(card, 0, sizeof(*card));
    card->device_id = device_id;
    card->capabilities = capabilities;
    card->platform = social_platform_for_board();
    if (pet == NULL) {
        return;
    }
    card->accessories = pet->accessories;
    if (room != NULL) {
        card->room = *room;
    }
    card->bond = pet->profile.bond;
    for (uint8_t i = 0; i < PET_PERSONALITY_AXIS_COUNT; ++i) {
        switch (i) {
        case PET_PERSONALITY_ENERGY:
            card->personality[i] =
                pet->profile.personality.energy;
            break;
        case PET_PERSONALITY_PERCEPTION:
            card->personality[i] =
                pet->profile.personality.perception;
            break;
        case PET_PERSONALITY_DECISION:
            card->personality[i] =
                pet->profile.personality.decision;
            break;
        default:
            card->personality[i] =
                pet->profile.personality.lifestyle;
            break;
        }
    }
    card->stage = (uint8_t)pet->stage;
    card->path = (uint8_t)pet->path;
    card->career = (uint8_t)pet_career_get(pet);
    card->pet_digest =
        (uint16_t)(social_checksum32(&pet->profile.seed,
                                     sizeof(pet->profile.seed)) ^
                   (uint16_t)pet->age_seconds ^
                   ((uint16_t)pet->stage << 8) ^ pet->path);
    if ((capabilities & SOCIAL_CAP_PK) != 0) {
        (void)pet_pk_profile_from_pet(&card->pk, pet, weapons);
    }
}

bool social_card_valid(const social_card_t *card)
{
    bool wall_hanging_valid =
        card != NULL && card->room.wall_hanging == 0;
    if (card != NULL && card->room.wall_hanging > 0 &&
        card->room.wall_hanging <= TRAVEL_SHOP_ITEM_COUNT) {
        wall_hanging_valid = travel_shop_is_wall_decor(
            (travel_shop_item_t)(card->room.wall_hanging - 1u));
    }
    return card != NULL && card->device_id != 0 &&
           (card->capabilities &
            (SOCIAL_CAP_VISIT | SOCIAL_CAP_FARM_HELP |
             SOCIAL_CAP_PK | SOCIAL_CAP_BREAKOUT)) != 0 &&
           card->platform > SOCIAL_PLATFORM_UNKNOWN &&
           card->platform <= SOCIAL_PLATFORM_RETRO_BOY &&
           card->stage <= PET_STAGE_ADULT &&
           card->path <= PET_PATH_BATTLE &&
           card->career < PET_CAREER_COUNT &&
           card->room.wall_decor < PET_WALL_DECOR_COUNT &&
           card->room.floor_decor < PET_FLOOR_DECOR_COUNT &&
           card->room.bedding < PET_BEDDING_COUNT &&
           (card->room.flags &
            (uint8_t)~SOCIAL_ROOM_FLAG_CABINET) == 0 &&
           wall_hanging_valid &&
           ((card->capabilities & SOCIAL_CAP_PK) == 0 ||
            pet_pk_profile_valid(&card->pk));
}

uint32_t social_device_id_from_mac(const uint8_t mac[6])
{
    if (mac == NULL) {
        return 0;
    }
    uint32_t value =
        (uint32_t)mac[2] | ((uint32_t)mac[3] << 8) |
        ((uint32_t)mac[4] << 16) | ((uint32_t)mac[5] << 24);
    return value != 0 ? value : 1u;
}

void social_format_device_id(uint32_t device_id, char *text, size_t size)
{
    if (text == NULL || size == 0) {
        return;
    }
    snprintf(text, size, "%04X", (unsigned)(device_id >> 16) & 0xFFFFu);
}

void social_format_mbti(const social_card_t *card, char *text, size_t size)
{
    if (text == NULL || size == 0) {
        return;
    }
    if (card == NULL || size < 5) {
        snprintf(text, size, "----");
        return;
    }
    text[0] = card->personality[PET_PERSONALITY_ENERGY] >= 0 ? 'E' : 'I';
    text[1] = card->personality[PET_PERSONALITY_PERCEPTION] >= 0 ? 'N' : 'S';
    text[2] = card->personality[PET_PERSONALITY_DECISION] >= 0 ? 'F' : 'T';
    text[3] = card->personality[PET_PERSONALITY_LIFESTYLE] >= 0 ? 'P' : 'J';
    text[4] = '\0';
}

uint32_t social_checksum32(const void *data, size_t length)
{
    const uint8_t *bytes = data;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < length; ++i) {
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

void social_packet_init(social_packet_t *packet, social_message_type_t type,
                        uint32_t session_id, uint16_t sequence)
{
    if (packet == NULL) {
        return;
    }
    memset(packet, 0, sizeof(*packet));
    packet->magic = 0x534Fu;
    packet->version = SOCIAL_PROTOCOL_VERSION;
    packet->type = (uint8_t)type;
    packet->session_id = session_id;
    packet->sequence = sequence;
}

bool social_packet_set_payload(social_packet_t *packet, const void *payload,
                               size_t length)
{
    if (packet == NULL || length > sizeof(packet->payload) ||
        (length != 0 && payload == NULL)) {
        return false;
    }
    if (length != 0) {
        memcpy(packet->payload, payload, length);
    }
    packet->payload_length = (uint16_t)length;
    return true;
}

bool social_packet_finalize(social_packet_t *packet)
{
    if (packet == NULL ||
        packet->payload_length > sizeof(packet->payload)) {
        return false;
    }
    packet->checksum = social_checksum32(
        packet, offsetof(social_packet_t, checksum));
    return true;
}

bool social_packet_validate(const uint8_t *data, size_t length,
                            social_packet_t *packet)
{
    if (data == NULL || packet == NULL || length != sizeof(*packet)) {
        return false;
    }
    memcpy(packet, data, sizeof(*packet));
    if (packet->magic != 0x534Fu ||
        packet->version != SOCIAL_PROTOCOL_VERSION ||
        packet->type < SOCIAL_MSG_ADVERTISE ||
        packet->type > SOCIAL_MSG_PK_END ||
        packet->payload_length > sizeof(packet->payload) ||
        packet->checksum !=
            social_checksum32(packet,
                              offsetof(social_packet_t, checksum))) {
        return false;
    }
    return true;
}

social_farm_action_t social_farm_action_for_plot(const farm_plot_t *plot)
{
    if (plot == NULL || plot->crop == FARM_CROP_NONE) {
        return SOCIAL_FARM_ACTION_NONE;
    }
    if ((plot->flags & FARM_PLOT_FLAG_WEEDS) != 0) {
        return SOCIAL_FARM_ACTION_CLEAR_WEEDS;
    }
    if ((plot->flags & FARM_PLOT_FLAG_PESTS) != 0) {
        return SOCIAL_FARM_ACTION_CLEAR_PESTS;
    }
    if ((plot->flags & FARM_PLOT_FLAG_WATERED) == 0) {
        return SOCIAL_FARM_ACTION_WATER;
    }
    return SOCIAL_FARM_ACTION_NONE;
}

void social_farm_summary_build(social_farm_summary_t *summary,
                               const farm_state_t *farm,
                               pet_stage_t stage)
{
    if (summary == NULL) {
        return;
    }
    memset(summary, 0, sizeof(*summary));
    summary->stage = (uint8_t)stage;
    summary->plot_count = FARM_PLOT_COUNT;
    if (farm == NULL) {
        return;
    }
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        summary->plots[i].crop = farm->plots[i].crop;
        summary->plots[i].flags = farm->plots[i].flags;
        summary->plots[i].action =
            (uint8_t)social_farm_action_for_plot(&farm->plots[i]);
    }
}

social_farm_result_t social_farm_apply(farm_state_t *farm, pet_state_t *pet,
                                       const social_farm_summary_t *summary,
                                       uint8_t plot_index,
                                       social_farm_action_t action)
{
    if (farm == NULL || pet == NULL || summary == NULL ||
        plot_index >= FARM_PLOT_COUNT ||
        summary->plot_count != FARM_PLOT_COUNT ||
        action <= SOCIAL_FARM_ACTION_NONE ||
        action > SOCIAL_FARM_ACTION_CLEAR_PESTS) {
        return SOCIAL_FARM_RESULT_INVALID;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (social_farm_action_for_plot(plot) != action) {
        return SOCIAL_FARM_RESULT_NOT_NEEDED;
    }
    if (summary->plots[plot_index].crop != plot->crop ||
        (summary->plots[plot_index].flags &
         (FARM_PLOT_FLAG_WATERED | FARM_PLOT_FLAG_WEEDS |
          FARM_PLOT_FLAG_PESTS)) !=
            (plot->flags &
             (FARM_PLOT_FLAG_WATERED | FARM_PLOT_FLAG_WEEDS |
              FARM_PLOT_FLAG_PESTS))) {
        return SOCIAL_FARM_RESULT_STALE;
    }

    farm_result_t result;
    if (action == SOCIAL_FARM_ACTION_WATER) {
        result = farm_water(farm, plot_index, pet->stage, &pet->coins);
    } else if (action == SOCIAL_FARM_ACTION_CLEAR_WEEDS) {
        result = farm_clear_weeds(farm, plot_index, &pet->coins);
    } else {
        result = farm_clear_pests(farm, plot_index, &pet->coins);
    }
    return result == FARM_RESULT_OK ? SOCIAL_FARM_RESULT_OK
                                    : SOCIAL_FARM_RESULT_NOT_NEEDED;
}

const char *social_farm_action_name(social_farm_action_t action)
{
    switch (action) {
    case SOCIAL_FARM_ACTION_WATER:
        return "WATER";
    case SOCIAL_FARM_ACTION_CLEAR_WEEDS:
        return "WEED";
    case SOCIAL_FARM_ACTION_CLEAR_PESTS:
        return "PEST";
    default:
        return "NONE";
    }
}
