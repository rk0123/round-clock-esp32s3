#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app_config.h"
#include "farm.h"
#include "pet_pk.h"
#include "dango_pet.h"

#define SOCIAL_PROTOCOL_VERSION       12u
#define SOCIAL_STATE_MAGIC            0x534F4331u
#define SOCIAL_STATE_VERSION          1u
#define SOCIAL_MAX_FRIENDS            8u
#define SOCIAL_MAX_NEARBY             4u
#define SOCIAL_PACKET_MAX_PAYLOAD     192u
#define SOCIAL_PACKET_MAX_SIZE        256u

#define SOCIAL_CAP_VISIT              0x0001u
#define SOCIAL_CAP_FARM_HELP          0x0002u
#define SOCIAL_CAP_PK                 0x0004u
#define SOCIAL_CAP_BREAKOUT           0x0008u
#define SOCIAL_ROOM_FLAG_CABINET      0x0001u

#define SOCIAL_DISCOVERY_INTERVAL_MS  500u
#define SOCIAL_DISCOVERY_TIMEOUT_MS   20000u
#define SOCIAL_HEARTBEAT_MS           1000u
#define SOCIAL_PEER_WARNING_MS        5000u
#define SOCIAL_PEER_TIMEOUT_MS        30000u
#define SOCIAL_SESSION_TIMEOUT_MS     120000u
#define SOCIAL_RESULT_HOLD_MS         2200u
#define SOCIAL_ROOM_TRAVEL_MS         3000u
#define SOCIAL_COOP_INVITE_TIMEOUT_MS 15000u
#define SOCIAL_PK_INVITE_TIMEOUT_MS   15000u
#define SOCIAL_PK_RETRY_MS            700u
#define SOCIAL_PK_COMMAND_TIMEOUT_MS  15000u
#define SOCIAL_PK_ANIMATION_MS        1600u
#define SOCIAL_PK_IMPACT_MS           600u
#define SOCIAL_PK_FINAL_SOUND_MS      1400u

typedef enum {
    SOCIAL_PLATFORM_UNKNOWN = 0,
    SOCIAL_PLATFORM_DANGO_BOY = 1,
    SOCIAL_PLATFORM_RETRO_BOY = 2,
} social_platform_t;

typedef enum {
    SOCIAL_MODE_VISIT = 0,
    SOCIAL_MODE_FARM_HELP,
    SOCIAL_MODE_PK,
    SOCIAL_MODE_COOP,
} social_mode_t;

typedef enum {
    SOCIAL_COOP_GAME_HORDE = 0,
    SOCIAL_COOP_GAME_BREAKOUT,
    SOCIAL_COOP_GAME_COUNT,
} social_coop_game_t;

typedef enum {
    SOCIAL_MSG_ADVERTISE = 1,
    SOCIAL_MSG_JOIN_REQUEST,
    SOCIAL_MSG_JOIN_ACCEPT,
    SOCIAL_MSG_JOIN_REJECT,
    SOCIAL_MSG_JOIN_READY,
    SOCIAL_MSG_HEARTBEAT,
    SOCIAL_MSG_LEAVE,
    SOCIAL_MSG_VISIT_START,
    SOCIAL_MSG_VISIT_FINISH,
    SOCIAL_MSG_FARM_HELP_REQUEST,
    SOCIAL_MSG_FARM_SUMMARY,
    SOCIAL_MSG_FARM_ACTION_REQUEST,
    SOCIAL_MSG_FARM_ACTION_RESULT,
    SOCIAL_MSG_FARM_HELP_END,
    SOCIAL_MSG_VISIT_PET,
    SOCIAL_MSG_COOP_INVITE,
    SOCIAL_MSG_COOP_ACCEPT,
    SOCIAL_MSG_COOP_REJECT,
    SOCIAL_MSG_COOP_START,
    SOCIAL_MSG_COOP_INPUT,
    SOCIAL_MSG_BREAKOUT_INPUT,
    SOCIAL_MSG_BREAKOUT_STATE,
    SOCIAL_MSG_COOP_END,
    SOCIAL_MSG_PK_INVITE,
    SOCIAL_MSG_PK_ACCEPT,
    SOCIAL_MSG_PK_REJECT,
    SOCIAL_MSG_PK_START,
    SOCIAL_MSG_PK_COMMAND,
    SOCIAL_MSG_PK_ROUND,
    SOCIAL_MSG_PK_END,
} social_message_type_t;

typedef enum {
    SOCIAL_FARM_ACTION_NONE = 0,
    SOCIAL_FARM_ACTION_WATER = 1,
    SOCIAL_FARM_ACTION_CLEAR_WEEDS = 2,
    SOCIAL_FARM_ACTION_CLEAR_PESTS = 3,
} social_farm_action_t;

typedef enum {
    SOCIAL_FARM_RESULT_OK = 0,
    SOCIAL_FARM_RESULT_INVALID,
    SOCIAL_FARM_RESULT_NOT_NEEDED,
    SOCIAL_FARM_RESULT_STALE,
} social_farm_result_t;

typedef enum {
    SOCIAL_FARM_HELP_NONE = 0,
    SOCIAL_FARM_HELP_PEER = 1,
    SOCIAL_FARM_HELP_SELF = 2,
} social_farm_help_mode_t;

typedef struct __attribute__((packed)) {
    uint8_t wall_decor;
    uint8_t floor_decor;
    uint8_t bedding;
    uint8_t wall_hanging;
    uint8_t flags;
    uint8_t reserved[3];
} social_room_snapshot_t;

typedef struct __attribute__((packed)) {
    uint32_t device_id;
    uint32_t capabilities;
    uint16_t pet_digest;
    uint16_t bond;
    int16_t personality[PET_PERSONALITY_AXIS_COUNT];
    uint16_t accessories;
    uint8_t platform;
    uint8_t stage;
    uint8_t path;
    uint8_t career;
    uint8_t flags;
    social_room_snapshot_t room;
    pet_pk_profile_t pk;
    uint8_t reserved[3];
} social_card_t;

typedef struct __attribute__((packed)) {
    uint8_t crop;
    uint8_t flags;
    uint8_t action;
    uint8_t reserved;
} social_farm_plot_t;

typedef struct __attribute__((packed)) {
    uint8_t stage;
    uint8_t plot_count;
    uint8_t reserved[2];
    social_farm_plot_t plots[FARM_PLOT_COUNT];
} social_farm_summary_t;

typedef struct __attribute__((packed)) {
    uint8_t plot_index;
    uint8_t action;
    uint8_t reserved[2];
} social_farm_action_request_t;

typedef struct __attribute__((packed)) {
    uint8_t plot_index;
    uint8_t action;
    uint8_t result;
    uint8_t reserved;
} social_farm_action_result_t;

typedef struct __attribute__((packed)) {
    uint8_t mode;
    uint8_t reserved[3];
} social_farm_help_request_t;

typedef struct __attribute__((packed)) {
    uint32_t seed;
    uint8_t game;
    uint8_t reserved[3];
} social_coop_start_t;

typedef struct __attribute__((packed)) {
    uint8_t game;
    uint8_t reserved[3];
} social_coop_choice_t;

typedef struct __attribute__((packed)) {
    uint8_t input;
    uint8_t revive_target;
    uint16_t defense_hp;
    uint8_t alive_mask;
    uint8_t flags;
    uint8_t wave;
    uint8_t reserved;
    uint32_t kills;
    uint32_t score;
} social_coop_input_t;

#define SOCIAL_COOP_FLAG_ACTIVE 0x01u

typedef struct __attribute__((packed)) {
    int16_t paddle_x;
    uint8_t input;
    uint8_t reserved;
} social_breakout_input_t;

typedef struct __attribute__((packed)) {
    uint32_t seed;
    pet_pk_profile_t players[PET_PK_PLAYER_COUNT];
    uint8_t rules_version;
    uint8_t reserved[3];
} social_pk_start_t;

typedef struct __attribute__((packed)) {
    uint8_t shot;
    uint8_t action;
    uint8_t reserved[2];
} social_pk_command_t;

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint8_t version;
    uint8_t type;
    uint32_t session_id;
    uint16_t sequence;
    uint16_t payload_length;
    uint8_t payload[SOCIAL_PACKET_MAX_PAYLOAD];
    uint32_t checksum;
} social_packet_t;

typedef struct {
    uint32_t peer_device_id;
    uint32_t last_seen_epoch;
    uint32_t last_reward_day;
    uint16_t meet_count;
    uint16_t farm_help_count;
    uint8_t platform;
    uint8_t stage;
    uint8_t path;
    uint8_t reserved;
} social_friend_t;

typedef struct {
    social_friend_t friends[SOCIAL_MAX_FRIENDS];
    uint8_t friend_count;
    uint8_t reserved[3];
} social_state_t;

void social_state_default(social_state_t *state);
bool social_state_valid(const social_state_t *state);
social_friend_t *social_state_find_friend(social_state_t *state,
                                          uint32_t peer_device_id);
bool social_state_record(social_state_t *state, const social_card_t *peer,
                         social_mode_t mode, uint32_t epoch,
                         uint32_t day_key, bool *reward_due);

void social_card_from_pet(social_card_t *card, const pet_state_t *pet,
                          const weapon_state_t *weapons,
                          uint32_t device_id, uint32_t capabilities,
                          const social_room_snapshot_t *room);
bool social_card_valid(const social_card_t *card);
uint32_t social_device_id_from_mac(const uint8_t mac[6]);
uint8_t social_platform_for_board(void);
void social_format_device_id(uint32_t device_id, char *text, size_t size);
void social_format_mbti(const social_card_t *card, char *text, size_t size);

uint32_t social_checksum32(const void *data, size_t length);
void social_packet_init(social_packet_t *packet, social_message_type_t type,
                        uint32_t session_id, uint16_t sequence);
bool social_packet_set_payload(social_packet_t *packet, const void *payload,
                               size_t length);
bool social_packet_finalize(social_packet_t *packet);
bool social_packet_validate(const uint8_t *data, size_t length,
                            social_packet_t *packet);

void social_farm_summary_build(social_farm_summary_t *summary,
                               const farm_state_t *farm,
                               pet_stage_t stage);
social_farm_action_t social_farm_action_for_plot(const farm_plot_t *plot);
social_farm_result_t social_farm_apply(farm_state_t *farm, pet_state_t *pet,
                                       const social_farm_summary_t *summary,
                                       uint8_t plot_index,
                                       social_farm_action_t action);
const char *social_farm_action_name(social_farm_action_t action);
