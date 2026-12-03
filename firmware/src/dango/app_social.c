#include "app_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "esp_random.h"
#include "esp_log.h"
#include "pet_audio.h"
#include "social_service.h"
#include "social_ui.h"
#include "time_service.h"
#include "travel_shop.h"

typedef enum {
    SOCIAL_ROLE_NONE = 0,
    SOCIAL_ROLE_HOST,
    SOCIAL_ROLE_GUEST,
} social_role_t;

typedef struct {
    uint8_t mac[6];
    social_card_t card;
    uint32_t seen_ms;
} social_nearby_t;

typedef struct {
    bool active;
    social_role_t role;
    social_ui_page_t page;
    uint8_t selection;
    uint8_t nearby_index;
    uint8_t friend_index;
    uint8_t farm_index;
    uint8_t peer_mac[6];
    social_card_t local_card;
    social_card_t peer_card;
    social_nearby_t nearby[SOCIAL_MAX_NEARBY];
    uint8_t nearby_count;
    uint32_t session_id;
    uint16_t sequence;
    uint32_t page_started_ms;
    uint32_t last_coop_input_ms;
    uint32_t last_coop_retry_ms;
    uint32_t coop_revive_until_ms;
    uint32_t last_breakout_input_ms;
    uint32_t last_breakout_state_ms;
    uint32_t pk_last_packet_ms;
    uint32_t pk_last_round_ms;
    uint32_t pk_last_round_tx_ms;
    uint32_t pk_command_started_ms;
    uint32_t last_advertise_ms;
    uint32_t last_join_ms;
    uint32_t last_accept_ms;
    uint32_t last_summary_ms;
    uint32_t last_heartbeat_ms;
    uint32_t last_radio_keepalive_ms;
    uint32_t last_tx_ms;
    uint32_t last_peer_rx_ms;
    uint32_t last_action_ms;
    uint32_t visit_end_ms;
    uint32_t visit_touch_started_ms;
    uint32_t coop_seed;
    uint8_t visit_affection;
    uint8_t coop_local_player;
    uint8_t coop_last_input;
    uint8_t coop_revive_target;
    uint8_t breakout_last_input;
    uint8_t pk_selection;
    uint8_t pk_local_action;
    uint8_t pk_guest_action;
    bool visit_touch_local;
    social_farm_summary_t farm_summary;
    bool farm_summary_valid;
    bool awaiting_ready;
    bool farm_request_pending;
    uint8_t farm_help_mode;
    bool session_recorded;
    bool result_return_room;
    bool coop_invite_sent;
    bool coop_game_active;
    bool coop_suppress_end;
    bool coop_game_authority;
    social_coop_game_t coop_game_kind;
    bool pk_invite_sent;
    bool pk_game_active;
    bool pk_local_ready;
    bool pk_guest_ready;
    bool pk_shot_pending;
    bool pk_result_recorded;
    bool pk_suppress_end;
    bool pk_impact_sound_played;
    bool pk_final_sound_played;
    bool peer_timeout_warned;
    pet_pk_match_t pk_match;
    social_pk_start_t pk_start;
    const char *notice;
} social_runtime_t;

static social_runtime_t s_social;
static app_screen_t s_social_return_screen = APP_SCREEN_HOME;
static const uint8_t k_broadcast_mac[6] =
    {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t k_zero_mac[6] = {0};

static bool mac_equal(const uint8_t left[6], const uint8_t right[6])
{
    return memcmp(left, right, 6) == 0;
}

static uint32_t elapsed_since(uint32_t now_ms, uint32_t started_ms)
{
    int32_t elapsed = (int32_t)(now_ms - started_ms);
    return elapsed > 0 ? (uint32_t)elapsed : 0;
}

static void copy_mac(uint8_t destination[6], const uint8_t source[6])
{
    memcpy(destination, source, 6);
}

static bool pet_can_socialize(const pet_state_t *pet)
{
    return pet != NULL && s_pet_count > 0 && s_pet_index < s_pet_count &&
           pet->stage >= PET_STAGE_BABY &&
           !pet->asleep &&
           !pet->sick &&
           !pet_is_hospitalized(pet) &&
           !s_travel.active &&
           s_work.status == WORK_STATUS_IDLE;
}

static bool pet_can_pk(const pet_state_t *pet)
{
    return pet_can_socialize(pet) &&
           pet->energy >= 80 &&
           pet->hunger >= 120 &&
           pet->hygiene >= 120 &&
           pet->frailty_seconds == 0;
}

static uint32_t current_epoch_or_zero(void)
{
    time_t epoch = 0;
    return time_service_get_epoch(&epoch) && epoch > 0
               ? (uint32_t)epoch : 0;
}

static uint32_t current_day_key(void)
{
    struct tm local;
    if (!time_service_get_local_tm(&local)) {
        return 0;
    }
    return (uint32_t)(local.tm_year + 1900) * 10000u +
           (uint32_t)(local.tm_mon + 1) * 100u +
           (uint32_t)local.tm_mday;
}

static social_message_type_t pending_type(const social_packet_t *packet)
{
    return (social_message_type_t)packet->type;
}

static esp_err_t send_packet(social_message_type_t type, const void *payload,
                             size_t payload_size, bool broadcast,
                             uint32_t session_id)
{
    social_packet_t packet;
    social_packet_init(&packet, type,
                       session_id != 0 ? session_id : s_social.session_id,
                       ++s_social.sequence);
    if (!social_packet_set_payload(&packet, payload, payload_size) ||
        !social_packet_finalize(&packet)) {
        return ESP_ERR_INVALID_SIZE;
    }
    /*
     * Session IDs isolate the two peers. Broadcast avoids ESP-NOW unicast ACK
     * failures when either radio is briefly busy during rendering or audio.
     */
    (void)broadcast;
    esp_err_t err = social_service_send(k_broadcast_mac, &packet);
    if (err == ESP_OK) {
        s_social.last_tx_ms = app_now_ms();
    }
    return err;
}

static void set_result(const char *notice, bool return_room)
{
    s_social.page = SOCIAL_UI_RESULT;
    s_social.notice = notice;
    s_social.result_return_room = return_room;
    s_social.page_started_ms = app_now_ms();
}

static void reset_pk_session(void)
{
    memset(&s_social.pk_match, 0, sizeof(s_social.pk_match));
    memset(&s_social.pk_start, 0, sizeof(s_social.pk_start));
    s_social.pk_last_packet_ms = 0;
    s_social.pk_last_round_ms = 0;
    s_social.pk_last_round_tx_ms = 0;
    s_social.pk_command_started_ms = 0;
    s_social.pk_selection = 0;
    s_social.pk_local_action = 0;
    s_social.pk_guest_action = 0;
    s_social.pk_invite_sent = false;
    s_social.pk_game_active = false;
    s_social.pk_local_ready = false;
    s_social.pk_guest_ready = false;
    s_social.pk_shot_pending = false;
    s_social.pk_result_recorded = false;
    s_social.pk_suppress_end = false;
    s_social.pk_impact_sound_played = false;
    s_social.pk_final_sound_played = false;
}

static void reset_runtime(void)
{
    social_service_stop();
    memset(&s_social, 0, sizeof(s_social));
}

static void leave_social(void)
{
    app_screen_t return_screen = s_social_return_screen;
    reset_runtime();
    if (return_screen == APP_SCREEN_HOME) {
        s_screen = APP_SCREEN_HOME;
    } else {
        s_screen = APP_SCREEN_SYSTEM_MENU;
        s_view.menu_index = UI_MENU_SOCIAL;
    }
}

static void disconnect_to_social_menu(void)
{
    if (s_social.role != SOCIAL_ROLE_NONE &&
        s_social.session_id != 0 &&
        !mac_equal(s_social.peer_mac, k_zero_mac) &&
        social_service_active()) {
        send_packet(SOCIAL_MSG_LEAVE, NULL, 0, false, 0);
    }
    social_service_stop();
    /* The social menu remains interactive after the radio session closes. */
    s_social.active = true;
    s_social.role = SOCIAL_ROLE_NONE;
    s_social.page = SOCIAL_UI_MENU;
    s_social.selection = 0;
    s_social.nearby_count = 0;
    s_social.session_recorded = false;
    s_social.farm_request_pending = false;
    s_social.farm_help_mode = SOCIAL_FARM_HELP_NONE;
    s_social.coop_invite_sent = false;
    s_social.coop_game_active = false;
    s_social.coop_suppress_end = false;
    s_social.coop_game_authority = false;
    s_social.coop_last_input = 0;
    s_social.last_coop_input_ms = 0;
    s_social.last_coop_retry_ms = 0;
    s_social.coop_revive_target = 0;
    s_social.coop_revive_until_ms = 0;
    s_social.breakout_last_input = 0;
    s_social.last_breakout_input_ms = 0;
    s_social.last_breakout_state_ms = 0;
    s_social.coop_game_kind = SOCIAL_COOP_GAME_HORDE;
    reset_pk_session();
    s_social.peer_timeout_warned = false;
    s_social.last_radio_keepalive_ms = 0;
    s_social.last_tx_ms = 0;
}

static bool start_radio(void)
{
    esp_err_t err = social_service_start();
    if (err != ESP_OK) {
        app_show_toast(i18n_text(I18N_SOCIAL_FAILED), 2200);
        audio_play(AUDIO_FX_CANCEL);
        return false;
    }
    uint32_t device_id = social_service_device_id();
    social_room_snapshot_t room = {
        .wall_decor = s_wall_decor.active,
        .floor_decor = s_floor_decor.active,
        .bedding = s_bedding.active,
        .wall_hanging = s_travel.selected_wall_decor,
        .flags = travel_shop_owned(&s_travel, TRAVEL_SHOP_CABINET)
                     ? SOCIAL_ROOM_FLAG_CABINET : 0,
    };
    social_card_from_pet(
        &s_social.local_card, &s_pet, &s_weapons, device_id,
        SOCIAL_CAP_VISIT | SOCIAL_CAP_FARM_HELP | SOCIAL_CAP_PK |
            SOCIAL_CAP_BREAKOUT,
        &room);
    return true;
}

static void start_hosting(void)
{
    if (!start_radio()) {
        return;
    }
    s_social.active = true;
    s_social.role = SOCIAL_ROLE_HOST;
    s_social.page = SOCIAL_UI_HOST_WAIT;
    s_social.page_started_ms = app_now_ms();
    s_social.session_id = 0;
    s_social.last_advertise_ms = 0;
    s_social.nearby_count = 0;
    s_social.session_recorded = false;
    ESP_LOGI("social", "hosting started");
    audio_play(AUDIO_FX_CONFIRM);
}

static void start_scanning(void)
{
    if (!start_radio()) {
        return;
    }
    s_social.active = true;
    s_social.role = SOCIAL_ROLE_GUEST;
    s_social.page = SOCIAL_UI_SCAN;
    s_social.page_started_ms = app_now_ms();
    s_social.nearby_count = 0;
    s_social.nearby_index = 0;
    s_social.session_recorded = false;
    ESP_LOGI("social", "scanning started");
    audio_play(AUDIO_FX_CONFIRM);
}

static void record_friend(social_mode_t mode)
{
    if (s_social.session_recorded ||
        !social_card_valid(&s_social.peer_card)) {
        return;
    }
    uint32_t epoch = current_epoch_or_zero();
    uint32_t day = current_day_key();
    bool reward = false;
    if (!social_state_record(&s_social_state, &s_social.peer_card,
                             mode, epoch, day, &reward)) {
        return;
    }
    s_social.session_recorded = true;
    if (reward) {
        s_pet.profile.bond =
            s_pet.profile.bond < PET_STAT_MAX - 2u
                ? (uint16_t)(s_pet.profile.bond + 2u) : PET_STAT_MAX;
        s_pet.happiness =
            s_pet.happiness < PET_STAT_MAX - 10u
                ? (uint16_t)(s_pet.happiness + 10u) : PET_STAT_MAX;
        app_show_toast(i18n_text(I18N_SOCIAL_REWARD), 1800);
        app_save_pet(false);
        audio_play(AUDIO_FX_HAPPY);
    }
    app_social_persist();
}

static void enter_room(void)
{
    s_social.page = SOCIAL_UI_TRAVEL_TO_PEER;
    s_social.selection = 0;
    s_social.page_started_ms = app_now_ms();
    s_social.last_peer_rx_ms = app_now_ms();
    s_social.last_heartbeat_ms = 0;
    s_social.awaiting_ready = false;
    s_social.session_recorded = false;
    s_social.visit_touch_started_ms = 0;
    s_social.coop_invite_sent = false;
    s_social.coop_game_active = false;
    s_social.coop_suppress_end = false;
    s_social.coop_game_authority = false;
    s_social.coop_last_input = 0;
    s_social.last_coop_input_ms = 0;
    s_social.last_coop_retry_ms = 0;
    s_social.coop_revive_target = 0;
    s_social.coop_revive_until_ms = 0;
    s_social.breakout_last_input = 0;
    s_social.last_breakout_input_ms = 0;
    s_social.last_breakout_state_ms = 0;
    s_social.coop_game_kind = SOCIAL_COOP_GAME_HORDE;
    reset_pk_session();
    s_social.peer_timeout_warned = false;
    s_social.last_radio_keepalive_ms = 0;
    s_social.last_tx_ms = 0;
    ESP_LOGI("social", "session %08lX connected",
             (unsigned long)s_social.session_id);
    pet_audio_play(PET_VOICE_TRAVEL);
}

static void finish_visit(uint8_t affection)
{
    if (s_social.page != SOCIAL_UI_VISIT) {
        return;
    }
    uint8_t payload = affection > 5 ? 5 : affection;
    send_packet(SOCIAL_MSG_VISIT_FINISH, &payload, sizeof(payload),
                false, 0);
    record_friend(SOCIAL_MODE_VISIT);
    ESP_LOGI("social", "visit finished affection=%u", affection);
    set_result(i18n_text(I18N_SOCIAL_VISIT_DONE), true);
}

static void begin_visit(void)
{
    send_packet(SOCIAL_MSG_VISIT_START, NULL, 0, false, 0);
    s_social.page = SOCIAL_UI_VISIT;
    s_social.visit_affection = 0;
    s_social.visit_touch_started_ms = 0;
    s_social.visit_end_ms = app_now_ms() + 15000u;
    s_social.page_started_ms = app_now_ms();
    s_social.session_recorded = false;
    audio_play(AUDIO_FX_CONFIRM);
}

static uint8_t coop_input_mask(void)
{
    uint8_t input = 0;
    if (input_is_down(INPUT_KEY_LEFT)) {
        input |= SURVIVOR_INPUT_LEFT;
    }
    if (input_is_down(INPUT_KEY_RIGHT)) {
        input |= SURVIVOR_INPUT_RIGHT;
    }
    if (input_is_down(INPUT_KEY_A)) {
        input |= SURVIVOR_INPUT_ACTION;
    }
    if (s_pet.asleep) {
        input |= SURVIVOR_INPUT_WAITING;
    }
    return input;
}

static uint8_t breakout_input_mask(void)
{
    uint8_t input = 0;
    if (input_is_down(INPUT_KEY_LEFT)) {
        input |= COOP_BREAKOUT_INPUT_LEFT;
    }
    if (input_is_down(INPUT_KEY_RIGHT)) {
        input |= COOP_BREAKOUT_INPUT_RIGHT;
    }
    if (input_is_down(INPUT_KEY_A)) {
        input |= COOP_BREAKOUT_INPUT_ACTION;
    }
    return input;
}

static void return_to_room_from_coop(const char *notice)
{
    s_social.page = SOCIAL_UI_ROOM;
    s_social.selection =
        s_social.coop_game_kind == SOCIAL_COOP_GAME_BREAKOUT ? 3u : 2u;
    s_social.page_started_ms = app_now_ms();
    s_social.coop_invite_sent = false;
    s_social.coop_suppress_end = false;
    s_social.coop_game_authority = false;
    if (notice != NULL) {
        app_show_toast(notice, 1600);
    }
}

static bool launch_coop_game(uint32_t seed, bool local_is_authority,
                             social_coop_game_t game_kind)
{
    uint8_t local_player = local_is_authority ? 0u : 1u;
    if (game_kind == SOCIAL_COOP_GAME_BREAKOUT) {
        app_start_coop_breakout_game(seed, local_player);
    } else {
        app_start_coop_game();
    }
    game_kind_t expected =
        game_kind == SOCIAL_COOP_GAME_BREAKOUT
            ? GAME_COOP_BREAKOUT : GAME_SURVIVOR;
    if (s_screen != APP_SCREEN_GAME || s_game_kind != expected) {
        send_packet(SOCIAL_MSG_COOP_END, NULL, 0, false, 0);
        return_to_room_from_coop(i18n_text(I18N_OPERATION_FAILED));
        return false;
    }
    if (game_kind == SOCIAL_COOP_GAME_HORDE) {
        survivor_game_start(&s_game.survivor, seed, 2, local_player,
                            s_pet.path, s_pet.stage);
    }
    s_social.coop_game_kind = game_kind;
    s_social.coop_game_authority = local_is_authority;
    s_social.coop_seed = seed;
    s_social.coop_local_player = local_player;
    s_social.coop_last_input = 0;
    s_social.last_coop_input_ms = 0;
    s_social.last_coop_retry_ms = 0;
    s_social.coop_revive_target = 0;
    s_social.coop_revive_until_ms = 0;
    s_social.breakout_last_input = 0;
    s_social.last_breakout_input_ms = 0;
    s_social.last_breakout_state_ms = 0;
    s_social.coop_game_active = true;
    s_social.coop_suppress_end = false;
    s_social.page_started_ms = app_now_ms();
    ESP_LOGI("social", "co-op game %u started seed=%08lX player=%u",
             (unsigned)game_kind, (unsigned long)seed, local_player);
    return true;
}

static void begin_coop_invite(social_coop_game_t game_kind)
{
    social_coop_choice_t choice = {
        .game = (uint8_t)game_kind,
    };
    s_social.page = SOCIAL_UI_COOP_WAIT;
    s_social.page_started_ms = app_now_ms();
    s_social.coop_invite_sent = true;
    s_social.last_coop_retry_ms = s_social.page_started_ms;
    s_social.coop_game_kind = game_kind;
    send_packet(SOCIAL_MSG_COOP_INVITE, &choice, sizeof(choice),
                false, 0);
    audio_play(AUDIO_FX_CONFIRM);
}

static void request_coop_game_exit(void)
{
    if (s_screen != APP_SCREEN_GAME) {
        return;
    }
    if (s_game_kind == GAME_SURVIVOR &&
        s_social.coop_game_kind == SOCIAL_COOP_GAME_HORDE) {
        s_game.survivor.exit_requested = true;
    } else if (s_game_kind == GAME_COOP_BREAKOUT &&
               s_social.coop_game_kind == SOCIAL_COOP_GAME_BREAKOUT) {
        s_game.breakout.exit_requested = true;
    }
}

static void cancel_coop_game_without_reward(void)
{
    if (!app_game_is_complete()) {
        s_game_has_activity = false;
    }
    request_coop_game_exit();
}

static void leave_pk_to_room(const char *notice)
{
    s_social.page = SOCIAL_UI_ROOM;
    s_social.selection = 1;
    s_social.page_started_ms = app_now_ms();
    s_social.last_peer_rx_ms = app_now_ms();
    s_social.last_heartbeat_ms = 0;
    reset_pk_session();
    if (notice != NULL) {
        app_show_toast(notice, 1600);
    }
}

static void finish_pk_result(void)
{
    if (!s_social.pk_game_active || s_social.pk_result_recorded ||
        !s_social.pk_match.complete) {
        return;
    }
    pet_pk_player_t winner = pet_pk_match_winner(&s_social.pk_match);
    bool win = winner == s_social.pk_match.local_player;
    bool draw = winner == PET_PK_PLAYER_NONE;
    pet_game_reward_t reward = {
        .coins = win ? 12 : 5,
        .happiness = win ? 35 : draw ? 24 : 16,
        .energy = -30,
        .strength = win ? 18 : 8,
        .victory = win,
    };
    pet_apply_game_reward(&s_pet, &reward);
    record_friend(SOCIAL_MODE_PK);
    app_save_pet(false);
    app_social_persist();
    s_social.pk_result_recorded = true;
    ESP_LOGI("social", "pk finished wins=%u-%u local=%u",
             s_social.pk_match.wins[PET_PK_PLAYER_HOST],
             s_social.pk_match.wins[PET_PK_PLAYER_GUEST],
             s_social.pk_match.local_player);
}

static bool launch_pk_game(const social_pk_start_t *start,
                           bool local_is_host)
{
    if (start == NULL || start->seed == 0 ||
        !pet_pk_profile_valid(&start->players[PET_PK_PLAYER_HOST]) ||
        !pet_pk_profile_valid(&start->players[PET_PK_PLAYER_GUEST]) ||
        !pet_can_pk(&s_pet)) {
        return false;
    }
    uint8_t local_player =
        local_is_host ? PET_PK_PLAYER_HOST : PET_PK_PLAYER_GUEST;
    pet_pk_match_start(&s_social.pk_match, start->seed,
                       &start->players[PET_PK_PLAYER_HOST],
                       &start->players[PET_PK_PLAYER_GUEST],
                       local_player);
    if (!pet_pk_match_valid(&s_social.pk_match)) {
        memset(&s_social.pk_match, 0, sizeof(s_social.pk_match));
        return false;
    }
    s_social.page = SOCIAL_UI_PK_BATTLE;
    s_social.page_started_ms = app_now_ms();
    s_social.pk_selection = PET_PK_ACTION_ATTACK;
    s_social.pk_local_action = PET_PK_ACTION_ATTACK;
    s_social.pk_guest_action = PET_PK_ACTION_ATTACK;
    s_social.pk_last_packet_ms = app_now_ms();
    s_social.pk_last_round_ms = 0;
    s_social.pk_last_round_tx_ms = 0;
    s_social.pk_command_started_ms = app_now_ms();
    s_social.pk_local_ready = false;
    s_social.pk_guest_ready = false;
    s_social.pk_shot_pending = false;
    s_social.pk_result_recorded = false;
    s_social.pk_suppress_end = false;
    s_social.pk_impact_sound_played = false;
    s_social.pk_final_sound_played = false;
    s_social.pk_game_active = true;
    s_social.session_recorded = false;
    ESP_LOGI("social", "pk started seed=%08lX local=%u",
             (unsigned long)start->seed, local_player);
    audio_play(AUDIO_FX_BATTLE_START);
    return true;
}

static void begin_pk_invite(void)
{
    if (!pet_can_pk(&s_pet)) {
        app_show_toast(i18n_text(I18N_SOCIAL_NOT_READY), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (!social_card_valid(&s_social.peer_card) ||
        (s_social.peer_card.capabilities & SOCIAL_CAP_PK) == 0) {
        app_show_toast(i18n_text(I18N_SOCIAL_PK_NO_CAP), 1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    s_social.page = SOCIAL_UI_PK_WAIT;
    s_social.page_started_ms = app_now_ms();
    s_social.pk_invite_sent = true;
    s_social.pk_last_packet_ms = app_now_ms();
    send_packet(SOCIAL_MSG_PK_INVITE, NULL, 0, false, 0);
    audio_play(AUDIO_FX_CONFIRM);
}

static void send_pk_command(void)
{
    if (!s_social.pk_game_active || s_social.pk_match.complete ||
        s_social.pk_match.shot >= PET_PK_MAX_SHOTS) {
        return;
    }
    social_pk_command_t command = {
        .shot = (uint8_t)(s_social.pk_match.shot + 1u),
        .action = s_social.pk_local_action,
    };
    send_packet(SOCIAL_MSG_PK_COMMAND, &command, sizeof(command),
                false, 0);
    s_social.pk_last_packet_ms = app_now_ms();
}

static bool pk_animation_active(uint32_t now_ms)
{
    return s_social.pk_last_round_ms != 0 &&
           elapsed_since(now_ms, s_social.pk_last_round_ms) <
               SOCIAL_PK_ANIMATION_MS;
}

static void play_pk_round_sound(const pet_pk_round_t *round)
{
    if (round == NULL || round->winner >= PET_PK_PLAYER_COUNT) {
        bool both_charge =
            round != NULL &&
            round->action[PET_PK_PLAYER_HOST] == PET_PK_ACTION_CHARGE &&
            round->action[PET_PK_PLAYER_GUEST] == PET_PK_ACTION_CHARGE;
        audio_play(both_charge ? AUDIO_FX_SKILL : AUDIO_FX_GUARD);
        return;
    }
    uint8_t action = round->action[round->winner];
    audio_play(action == PET_PK_ACTION_ATTACK
                   ? AUDIO_FX_HIT :
               action == PET_PK_ACTION_CHARGE
                   ? AUDIO_FX_SKILL : AUDIO_FX_GUARD);
}

static void play_pk_final_sound(void)
{
    pet_pk_player_t winner = pet_pk_match_winner(&s_social.pk_match);
    if (winner == PET_PK_PLAYER_NONE) {
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    if (winner == s_social.pk_match.local_player) {
        audio_play(AUDIO_FX_WIN);
        pet_audio_play(PET_VOICE_HAPPY);
    } else {
        audio_play(AUDIO_FX_LOSE);
        pet_audio_play(PET_VOICE_TIRED);
    }
}

static void resolve_pk_round(void)
{
    if (s_social.role != SOCIAL_ROLE_HOST ||
        !s_social.pk_game_active ||
        !s_social.pk_local_ready || !s_social.pk_guest_ready ||
        s_social.pk_match.complete) {
        return;
    }
    uint8_t actions[PET_PK_PLAYER_COUNT] = {
        s_social.pk_local_action,
        s_social.pk_guest_action,
    };
    pet_pk_round_t round;
    if (!pet_pk_resolve_round(&s_social.pk_match, actions, &round)) {
        return;
    }
    send_packet(SOCIAL_MSG_PK_ROUND, &round, sizeof(round), false, 0);
    s_social.pk_last_round_ms = app_now_ms();
    s_social.pk_last_round_tx_ms = s_social.pk_last_round_ms;
    s_social.pk_impact_sound_played = false;
    s_social.pk_final_sound_played = false;
    s_social.pk_local_ready = false;
    s_social.pk_guest_ready = false;
    s_social.pk_shot_pending = true;
    if (s_social.pk_match.complete) {
        finish_pk_result();
    } else {
        s_social.pk_command_started_ms =
            s_social.pk_last_round_ms + SOCIAL_PK_ANIMATION_MS;
    }
}

static bool start_pk_as_room_host(void)
{
    if (s_social.role != SOCIAL_ROLE_HOST ||
        !pet_pk_profile_valid(&s_social.local_card.pk) ||
        !pet_pk_profile_valid(&s_social.peer_card.pk) ||
        !pet_can_pk(&s_pet)) {
        return false;
    }
    uint32_t seed = esp_random();
    if (seed == 0) {
        seed = 1;
    }
    social_pk_start_t start = {
        .seed = seed,
        .rules_version = 1,
        .players = {
            s_social.local_card.pk,
            s_social.peer_card.pk,
        },
    };
    s_social.pk_start = start;
    send_packet(SOCIAL_MSG_PK_START, &start, sizeof(start), false, 0);
    s_social.pk_invite_sent = false;
    if (!launch_pk_game(&start, true)) {
        send_packet(SOCIAL_MSG_PK_END, NULL, 0, false, 0);
        leave_pk_to_room(i18n_text(I18N_OPERATION_FAILED));
        return false;
    }
    return true;
}

static uint8_t first_helpful_plot(const social_farm_summary_t *summary)
{
    if (summary == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        if (summary->plots[i].action != SOCIAL_FARM_ACTION_NONE) {
            return i;
        }
    }
    return 0;
}

static void send_local_farm_offer(void)
{
    social_farm_summary_build(&s_social.farm_summary, &s_farm, s_pet.stage);
    s_social.farm_summary_valid = true;
    s_social.page = SOCIAL_UI_FARM_HOST_WAIT;
    s_social.page_started_ms = app_now_ms();
    s_social.last_summary_ms = app_now_ms();
    send_packet(SOCIAL_MSG_FARM_SUMMARY, &s_social.farm_summary,
                sizeof(s_social.farm_summary), false, 0);
    ESP_LOGI("social", "farm summary sent");
    audio_play(AUDIO_FX_CONFIRM);
}

static void enter_farm_helper_wait(uint8_t mode)
{
    s_social.farm_summary_valid = false;
    s_social.farm_request_pending = false;
    s_social.page = SOCIAL_UI_FARM_SELECT;
    s_social.page_started_ms = app_now_ms();
    s_social.last_summary_ms = 0;
    s_social.farm_help_mode = mode;
    s_social.session_recorded = false;
    app_show_toast(i18n_text(I18N_SOCIAL_FARM_WAIT), 1400);
    audio_play(AUDIO_FX_CONFIRM);
}

static void end_farm_help_to_room(void)
{
    send_packet(SOCIAL_MSG_FARM_HELP_END, NULL, 0, false, 0);
    s_social.page = SOCIAL_UI_ROOM;
    s_social.selection = 4;
    s_social.page_started_ms = app_now_ms();
    s_social.farm_request_pending = false;
    s_social.farm_summary_valid = false;
    s_social.farm_help_mode = SOCIAL_FARM_HELP_NONE;
    s_social.session_recorded = false;
    app_show_toast(i18n_text(I18N_SOCIAL_ROOM), 1200);
    audio_play(AUDIO_FX_CANCEL);
}

static void guest_send_farm_action(void)
{
    if (!s_social.farm_summary_valid ||
        s_social.farm_index >= FARM_PLOT_COUNT) {
        return;
    }
    social_farm_action_t action =
        (social_farm_action_t)
            s_social.farm_summary.plots[s_social.farm_index].action;
    if (action == SOCIAL_FARM_ACTION_NONE) {
        app_show_toast(i18n_text(I18N_SOCIAL_HELP_NONE), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    social_farm_action_request_t request = {
        .plot_index = s_social.farm_index,
        .action = (uint8_t)action,
    };
    send_packet(SOCIAL_MSG_FARM_ACTION_REQUEST, &request, sizeof(request),
                false, 0);
    s_social.farm_request_pending = true;
    s_social.last_action_ms = app_now_ms();
    app_show_toast(i18n_text(I18N_SOCIAL_FARM_WAIT), 1400);
    audio_play(AUDIO_FX_CONFIRM);
}

static void handle_advertise(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_GUEST ||
        s_social.page != SOCIAL_UI_SCAN ||
        event->packet.payload_length != sizeof(social_card_t)) {
        return;
    }
    social_card_t card;
    memcpy(&card, event->packet.payload, sizeof(card));
    if (!social_card_valid(&card) ||
        (card.capabilities & SOCIAL_CAP_VISIT) == 0) {
        return;
    }
    uint8_t slot = SOCIAL_MAX_NEARBY;
    for (uint8_t i = 0; i < s_social.nearby_count; ++i) {
        if (mac_equal(s_social.nearby[i].mac, event->source)) {
            slot = i;
            break;
        }
    }
    if (slot == SOCIAL_MAX_NEARBY) {
        if (s_social.nearby_count >= SOCIAL_MAX_NEARBY) {
            return;
        }
        slot = s_social.nearby_count++;
    }
    copy_mac(s_social.nearby[slot].mac, event->source);
    s_social.nearby[slot].card = card;
    s_social.nearby[slot].seen_ms = app_now_ms();
    if (s_social.nearby_index >= s_social.nearby_count) {
        s_social.nearby_index = 0;
    }
}

static void handle_join_request(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_HOST ||
        s_social.page != SOCIAL_UI_HOST_WAIT ||
        event->packet.payload_length != sizeof(social_card_t) ||
        event->packet.session_id == 0) {
        return;
    }
    social_card_t card;
    memcpy(&card, event->packet.payload, sizeof(card));
    if (!social_card_valid(&card)) {
        return;
    }
    copy_mac(s_social.peer_mac, event->source);
    s_social.peer_card = card;
    s_social.session_id = event->packet.session_id;
    s_social.page = SOCIAL_UI_HOST_CONFIRM;
    s_social.page_started_ms = app_now_ms();
    audio_play(AUDIO_FX_ALERT);
}

static void handle_join_accept(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_GUEST ||
        (s_social.page != SOCIAL_UI_GUEST_WAIT &&
         s_social.page != SOCIAL_UI_ROOM) ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_card_t)) {
        return;
    }
    social_card_t card;
    memcpy(&card, event->packet.payload, sizeof(card));
    if (!social_card_valid(&card)) {
        return;
    }
    s_social.peer_card = card;
    copy_mac(s_social.peer_mac, event->source);
    send_packet(SOCIAL_MSG_JOIN_READY, NULL, 0, false, 0);
    if (s_social.page == SOCIAL_UI_GUEST_WAIT) {
        enter_room();
    }
}

static void handle_join_ready(const social_service_event_t *event)
{
    if (s_social.role == SOCIAL_ROLE_HOST &&
        (s_social.page == SOCIAL_UI_GUEST_WAIT ||
         s_social.page == SOCIAL_UI_HOST_CONFIRM) &&
        s_social.awaiting_ready &&
        event->packet.session_id == s_social.session_id) {
        enter_room();
    }
}

static void handle_visit_start(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id ||
        s_social.page != SOCIAL_UI_ROOM) {
        return;
    }
    s_social.page = SOCIAL_UI_VISIT;
    s_social.visit_affection = 0;
    s_social.visit_touch_started_ms = 0;
    s_social.visit_end_ms = app_now_ms() + 15000u;
    s_social.page_started_ms = app_now_ms();
    audio_play(AUDIO_FX_CONFIRM);
}

static void handle_visit_pet(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id ||
        s_social.page != SOCIAL_UI_VISIT ||
        event->packet.payload_length != 1) {
        return;
    }
    uint8_t affection = event->packet.payload[0];
    if (affection > s_social.visit_affection) {
        s_social.visit_affection = affection > 5 ? 5 : affection;
    }
    s_social.visit_touch_local = true;
    s_social.visit_touch_started_ms = app_now_ms();
}

static void handle_coop_invite(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_ROOM ||
        event->packet.session_id != s_social.session_id ||
        s_social.coop_game_active ||
        event->packet.payload_length != sizeof(social_coop_choice_t)) {
        return;
    }
    social_coop_choice_t choice;
    memcpy(&choice, event->packet.payload, sizeof(choice));
    if (choice.game >= SOCIAL_COOP_GAME_COUNT ||
        (choice.game == SOCIAL_COOP_GAME_BREAKOUT &&
         ((s_social.local_card.capabilities & SOCIAL_CAP_BREAKOUT) == 0 ||
          (s_social.peer_card.capabilities & SOCIAL_CAP_BREAKOUT) == 0))) {
        return;
    }
    s_social.coop_game_kind = (social_coop_game_t)choice.game;
    s_social.page = SOCIAL_UI_COOP_CONFIRM;
    s_social.page_started_ms = app_now_ms();
    s_social.coop_invite_sent = false;
    audio_play(AUDIO_FX_ALERT);
}

static void handle_coop_accept(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_COOP_WAIT ||
        !s_social.coop_invite_sent ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_coop_choice_t)) {
        return;
    }
    social_coop_choice_t choice;
    memcpy(&choice, event->packet.payload, sizeof(choice));
    if (choice.game != (uint8_t)s_social.coop_game_kind) {
        return;
    }
    uint32_t seed = esp_random();
    if (seed == 0) {
        seed = 1;
    }
    social_coop_start_t start = {
        .seed = seed,
        .game = (uint8_t)s_social.coop_game_kind,
    };
    send_packet(SOCIAL_MSG_COOP_START, &start, sizeof(start), false, 0);
    s_social.coop_invite_sent = false;
    launch_coop_game(seed, true, s_social.coop_game_kind);
}

static void handle_coop_reject(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id ||
        (s_social.page != SOCIAL_UI_COOP_WAIT &&
         s_social.page != SOCIAL_UI_COOP_CONFIRM)) {
        return;
    }
    return_to_room_from_coop(i18n_text(I18N_SOCIAL_COOP_REJECTED));
    audio_play(AUDIO_FX_CANCEL);
}

static void handle_coop_start(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_COOP_WAIT ||
        s_social.coop_invite_sent ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_coop_start_t)) {
        return;
    }
    social_coop_start_t start;
    memcpy(&start, event->packet.payload, sizeof(start));
    if (start.seed == 0 || start.game >= SOCIAL_COOP_GAME_COUNT ||
        start.game != (uint8_t)s_social.coop_game_kind) {
        return;
    }
    launch_coop_game(start.seed, false,
                     (social_coop_game_t)start.game);
}

static void handle_pk_invite(const social_service_event_t *event)
{
    if (s_social.role == SOCIAL_ROLE_HOST &&
        s_social.pk_game_active &&
        s_social.page == SOCIAL_UI_PK_BATTLE &&
        event->packet.session_id == s_social.session_id) {
        send_packet(SOCIAL_MSG_PK_START, &s_social.pk_start,
                    sizeof(s_social.pk_start), false, 0);
        return;
    }
    if (s_social.page != SOCIAL_UI_ROOM ||
        event->packet.session_id != s_social.session_id ||
        s_social.pk_game_active ||
        (s_social.local_card.capabilities & SOCIAL_CAP_PK) == 0 ||
        (s_social.peer_card.capabilities & SOCIAL_CAP_PK) == 0 ||
        !pet_can_pk(&s_pet)) {
        return;
    }
    s_social.page = SOCIAL_UI_PK_CONFIRM;
    s_social.page_started_ms = app_now_ms();
    s_social.pk_invite_sent = false;
    s_social.pk_last_packet_ms = app_now_ms();
    audio_play(AUDIO_FX_ALERT);
}

static void handle_pk_accept(const social_service_event_t *event)
{
    if (s_social.role == SOCIAL_ROLE_HOST &&
        s_social.pk_game_active &&
        s_social.page == SOCIAL_UI_PK_BATTLE &&
        event->packet.session_id == s_social.session_id) {
        send_packet(SOCIAL_MSG_PK_START, &s_social.pk_start,
                    sizeof(s_social.pk_start), false, 0);
        return;
    }
    if (s_social.role != SOCIAL_ROLE_HOST ||
        s_social.page != SOCIAL_UI_PK_WAIT ||
        !s_social.pk_invite_sent ||
        event->packet.session_id != s_social.session_id ||
        !pet_pk_profile_valid(&s_social.local_card.pk) ||
        !pet_pk_profile_valid(&s_social.peer_card.pk)) {
        return;
    }
    (void)start_pk_as_room_host();
}

static void handle_pk_reject(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id ||
        (s_social.page != SOCIAL_UI_PK_WAIT &&
         s_social.page != SOCIAL_UI_PK_CONFIRM)) {
        return;
    }
    leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_REJECTED));
    audio_play(AUDIO_FX_CANCEL);
}

static void handle_pk_start(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_GUEST ||
        s_social.page != SOCIAL_UI_PK_WAIT ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_pk_start_t)) {
        return;
    }
    social_pk_start_t start;
    memcpy(&start, event->packet.payload, sizeof(start));
    if (start.rules_version != 1 || !launch_pk_game(&start, false)) {
        send_packet(SOCIAL_MSG_PK_END, NULL, 0, false, 0);
        leave_pk_to_room(i18n_text(I18N_OPERATION_FAILED));
    }
}

static void handle_pk_command(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_HOST ||
        !s_social.pk_game_active ||
        s_social.page != SOCIAL_UI_PK_BATTLE ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_pk_command_t)) {
        return;
    }
    social_pk_command_t command;
    memcpy(&command, event->packet.payload, sizeof(command));
    if (s_social.pk_match.shot > 0 &&
        command.shot < s_social.pk_match.shot + 1u) {
        send_packet(SOCIAL_MSG_PK_ROUND, &s_social.pk_match.last_round,
                    sizeof(s_social.pk_match.last_round), false, 0);
        return;
    }
    if (command.shot != s_social.pk_match.shot + 1u ||
        command.action >= PET_PK_ACTION_COUNT) {
        return;
    }
    s_social.pk_guest_action = command.action;
    s_social.pk_guest_ready = true;
    s_social.pk_last_packet_ms = app_now_ms();
    s_social.pk_shot_pending = false;
    resolve_pk_round();
}

static void handle_pk_round(const social_service_event_t *event)
{
    if (s_social.role != SOCIAL_ROLE_GUEST ||
        !s_social.pk_game_active ||
        s_social.page != SOCIAL_UI_PK_BATTLE ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(pet_pk_round_t)) {
        return;
    }
    pet_pk_round_t round;
    memcpy(&round, event->packet.payload, sizeof(round));
    if (!pet_pk_apply_round(&s_social.pk_match, &round)) {
        return;
    }
    s_social.pk_local_ready = false;
    s_social.pk_guest_ready = false;
    s_social.pk_shot_pending = false;
    s_social.pk_last_round_ms = app_now_ms();
    s_social.pk_last_round_tx_ms = s_social.pk_last_round_ms;
    s_social.pk_last_packet_ms = app_now_ms();
    s_social.pk_impact_sound_played = false;
    s_social.pk_final_sound_played = false;
    if (s_social.pk_match.complete) {
        finish_pk_result();
    } else {
        s_social.pk_command_started_ms =
            s_social.pk_last_round_ms + SOCIAL_PK_ANIMATION_MS;
    }
}

static void handle_pk_end(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id) {
        return;
    }
    bool completed_result =
        s_social.pk_game_active && s_social.pk_match.complete;
    if (s_social.pk_game_active &&
        event->packet.payload_length == sizeof(pet_pk_round_t) &&
        !s_social.pk_match.complete) {
        if (s_social.role != SOCIAL_ROLE_GUEST) {
            return;
        }
        pet_pk_round_t round;
        memcpy(&round, event->packet.payload, sizeof(round));
        if (!pet_pk_apply_round(&s_social.pk_match, &round)) {
            return;
        }
        finish_pk_result();
        completed_result = s_social.pk_match.complete;
    }
    if (s_social.pk_game_active) {
        s_social.pk_suppress_end = true;
        if (completed_result && !s_social.pk_final_sound_played) {
            play_pk_final_sound();
            s_social.pk_final_sound_played = true;
        }
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        if (!completed_result) {
            audio_play(AUDIO_FX_CANCEL);
        }
    } else if (s_social.page == SOCIAL_UI_PK_WAIT ||
               s_social.page == SOCIAL_UI_PK_CONFIRM) {
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_coop_input(const social_service_event_t *event)
{
    if (!s_social.coop_game_active ||
        s_social.coop_game_kind != SOCIAL_COOP_GAME_HORDE ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_coop_input_t)) {
        return;
    }
    social_coop_input_t input;
    memcpy(&input, event->packet.payload, sizeof(input));
    survivor_game_set_remote_input(&s_game.survivor, input.input);
    if (!s_social.coop_game_authority) {
        survivor_game_apply_authoritative_stats(
            &s_game.survivor, input.kills, input.score,
            input.defense_hp);
    }
    if (input.revive_target > 0) {
        survivor_game_apply_remote_revive(
            &s_game.survivor, (uint8_t)(input.revive_target - 1u),
            input.defense_hp);
    }
    if ((input.flags & SOCIAL_COOP_FLAG_ACTIVE) != 0 &&
        s_game.survivor.complete && !s_game.survivor.victory &&
        s_game.survivor.local_player < SURVIVOR_PLAYER_COUNT &&
        (input.alive_mask &
         (uint8_t)(1u << s_game.survivor.local_player)) != 0) {
        survivor_game_apply_remote_revive(
            &s_game.survivor, s_game.survivor.local_player,
            input.defense_hp);
    }
}

static void handle_breakout_input(const social_service_event_t *event)
{
    if (!s_social.coop_game_active ||
        s_social.coop_game_kind != SOCIAL_COOP_GAME_BREAKOUT ||
        !s_social.coop_game_authority ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_breakout_input_t)) {
        return;
    }
    social_breakout_input_t input;
    memcpy(&input, event->packet.payload, sizeof(input));
    coop_breakout_set_remote_paddle(&s_game.breakout, input.paddle_x);
    coop_breakout_set_remote_input(&s_game.breakout, input.input);
}

static void handle_breakout_state(const social_service_event_t *event)
{
    if (!s_social.coop_game_active ||
        s_social.coop_game_kind != SOCIAL_COOP_GAME_BREAKOUT ||
        s_social.coop_game_authority ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length !=
            sizeof(coop_breakout_snapshot_t)) {
        return;
    }
    coop_breakout_snapshot_t snapshot;
    memcpy(&snapshot, event->packet.payload, sizeof(snapshot));
    (void)coop_breakout_apply_snapshot(&s_game.breakout, &snapshot);
}

static void handle_coop_end(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id) {
        return;
    }
    if (s_social.coop_game_active) {
        s_social.coop_suppress_end = true;
        cancel_coop_game_without_reward();
    } else if (s_social.page == SOCIAL_UI_COOP_WAIT ||
               s_social.page == SOCIAL_UI_COOP_CONFIRM) {
        return_to_room_from_coop(i18n_text(I18N_SOCIAL_COOP_LOST));
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_visit_finish(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id ||
        (s_social.page != SOCIAL_UI_VISIT &&
         s_social.page != SOCIAL_UI_ROOM)) {
        return;
    }
    if (s_social.page == SOCIAL_UI_ROOM) {
        s_social.page = SOCIAL_UI_VISIT;
        s_social.visit_end_ms = app_now_ms();
    }
    if (event->packet.payload_length == 1) {
        uint8_t affection = event->packet.payload[0];
        s_social.visit_affection =
            affection > s_social.visit_affection
                ? (affection > 5 ? 5 : affection)
                : s_social.visit_affection;
    }
    record_friend(SOCIAL_MODE_VISIT);
    set_result(i18n_text(I18N_SOCIAL_VISIT_DONE), true);
}

static void handle_farm_summary(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_FARM_SELECT ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_farm_summary_t)) {
        return;
    }
    bool selecting = s_social.page == SOCIAL_UI_FARM_SELECT;
    bool had_summary = s_social.farm_summary_valid;
    if (selecting && s_social.farm_request_pending) {
        return;
    }
    uint8_t previous_plot = s_social.farm_index;
    memcpy(&s_social.farm_summary, event->packet.payload,
           sizeof(s_social.farm_summary));
    if (s_social.farm_summary.plot_count != FARM_PLOT_COUNT) {
        return;
    }
    s_social.farm_summary_valid = true;
    if (selecting && previous_plot < FARM_PLOT_COUNT &&
        s_social.farm_summary.plots[previous_plot].action !=
            SOCIAL_FARM_ACTION_NONE) {
        s_social.farm_index = previous_plot;
    } else {
        s_social.farm_index = first_helpful_plot(&s_social.farm_summary);
    }
    s_social.farm_request_pending = false;
    s_social.page = SOCIAL_UI_FARM_SELECT;
    s_social.page_started_ms = app_now_ms();
    s_social.session_recorded = false;
    if (!had_summary) {
        audio_play(AUDIO_FX_ALERT);
    }
}

static void handle_farm_help_request(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_ROOM ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length != sizeof(social_farm_help_request_t)) {
        return;
    }
    social_farm_help_request_t request;
    memcpy(&request, event->packet.payload, sizeof(request));
    if (request.mode == SOCIAL_FARM_HELP_PEER) {
        s_social.session_recorded = false;
        s_social.farm_help_mode = request.mode;
        send_local_farm_offer();
    } else if (request.mode == SOCIAL_FARM_HELP_SELF) {
        enter_farm_helper_wait(request.mode);
    }
}

static void handle_farm_help_end(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id) {
        return;
    }
    if (s_social.page == SOCIAL_UI_FARM_DIRECTION ||
        s_social.page == SOCIAL_UI_FARM_HOST_WAIT ||
        s_social.page == SOCIAL_UI_FARM_SELECT) {
        s_social.page = SOCIAL_UI_ROOM;
        s_social.selection = 4;
        s_social.page_started_ms = app_now_ms();
        s_social.farm_request_pending = false;
        s_social.farm_summary_valid = false;
        s_social.session_recorded = false;
        app_show_toast(i18n_text(I18N_SOCIAL_ROOM), 1200);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_farm_action_request(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_FARM_HOST_WAIT ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length !=
            sizeof(social_farm_action_request_t)) {
        return;
    }
    social_farm_action_request_t request;
    memcpy(&request, event->packet.payload, sizeof(request));
    social_farm_result_t result = social_farm_apply(
        &s_farm, &s_pet, &s_social.farm_summary,
        request.plot_index, (social_farm_action_t)request.action);
    ESP_LOGI("social", "farm action plot=%u action=%u result=%u",
             request.plot_index, request.action, result);
    social_farm_action_result_t response = {
        .plot_index = request.plot_index,
        .action = request.action,
        .result = (uint8_t)result,
    };
    send_packet(SOCIAL_MSG_FARM_ACTION_RESULT, &response, sizeof(response),
                false, 0);
    if (result == SOCIAL_FARM_RESULT_OK) {
        app_save_pet(false);
        record_friend(SOCIAL_MODE_FARM_HELP);
        app_show_toast(i18n_text(I18N_SOCIAL_FARM_CONTINUE), 1500);
        audio_play(AUDIO_FX_HAPPY);
    } else {
        app_show_toast(result == SOCIAL_FARM_RESULT_STALE
                           ? i18n_text(I18N_SOCIAL_FARM_STALE)
                           : i18n_text(I18N_OPERATION_FAILED),
                       1500);
        audio_play(AUDIO_FX_CANCEL);
    }
    send_local_farm_offer();
}

static void handle_farm_action_result(const social_service_event_t *event)
{
    if (s_social.page != SOCIAL_UI_FARM_SELECT ||
        event->packet.session_id != s_social.session_id ||
        event->packet.payload_length !=
            sizeof(social_farm_action_result_t)) {
        return;
    }
    social_farm_action_result_t response;
    memcpy(&response, event->packet.payload, sizeof(response));
    s_social.farm_request_pending = false;
    if (response.result == SOCIAL_FARM_RESULT_OK) {
        record_friend(SOCIAL_MODE_FARM_HELP);
        app_show_toast(i18n_text(I18N_SOCIAL_FARM_CONTINUE), 1500);
        audio_play(AUDIO_FX_HAPPY);
    } else {
        app_show_toast(response.result == SOCIAL_FARM_RESULT_STALE
                           ? i18n_text(I18N_SOCIAL_FARM_STALE)
                           : i18n_text(I18N_OPERATION_FAILED),
                       1500);
        audio_play(AUDIO_FX_CANCEL);
    }
    s_social.farm_summary_valid = false;
    s_social.page = SOCIAL_UI_FARM_SELECT;
    s_social.page_started_ms = app_now_ms();
}

static void handle_leave(const social_service_event_t *event)
{
    if (event->packet.session_id != s_social.session_id) {
        return;
    }
    if (s_social.pk_game_active) {
        s_social.pk_suppress_end = true;
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_social.page == SOCIAL_UI_PK_WAIT ||
        s_social.page == SOCIAL_UI_PK_CONFIRM) {
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    ESP_LOGW("social", "peer leave session=%08lX",
             (unsigned long)s_social.session_id);
    if (s_social.coop_game_active) {
        s_social.coop_suppress_end = true;
        cancel_coop_game_without_reward();
        return;
    }
    if (s_social.page == SOCIAL_UI_COOP_WAIT ||
        s_social.page == SOCIAL_UI_COOP_CONFIRM) {
        return_to_room_from_coop(i18n_text(I18N_SOCIAL_COOP_LOST));
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    set_result(i18n_text(I18N_SOCIAL_FAILED), false);
    s_social.awaiting_ready = false;
}

static void handle_packet(const social_service_event_t *event)
{
    if (event->packet.session_id == s_social.session_id) {
        s_social.last_peer_rx_ms = app_now_ms();
        s_social.peer_timeout_warned = false;
    }
    switch (pending_type(&event->packet)) {
    case SOCIAL_MSG_ADVERTISE:
        handle_advertise(event);
        break;
    case SOCIAL_MSG_JOIN_REQUEST:
        handle_join_request(event);
        break;
    case SOCIAL_MSG_JOIN_ACCEPT:
        handle_join_accept(event);
        break;
    case SOCIAL_MSG_JOIN_REJECT:
        if (event->packet.session_id == s_social.session_id) {
            set_result(i18n_text(I18N_SOCIAL_FAILED), false);
        }
        break;
    case SOCIAL_MSG_JOIN_READY:
        handle_join_ready(event);
        break;
    case SOCIAL_MSG_HEARTBEAT:
        if (event->packet.session_id == s_social.session_id) {
            s_social.last_peer_rx_ms = app_now_ms();
        }
        break;
    case SOCIAL_MSG_LEAVE:
        handle_leave(event);
        break;
    case SOCIAL_MSG_VISIT_START:
        handle_visit_start(event);
        break;
    case SOCIAL_MSG_VISIT_FINISH:
        handle_visit_finish(event);
        break;
    case SOCIAL_MSG_VISIT_PET:
        handle_visit_pet(event);
        break;
    case SOCIAL_MSG_COOP_INVITE:
        handle_coop_invite(event);
        break;
    case SOCIAL_MSG_COOP_ACCEPT:
        handle_coop_accept(event);
        break;
    case SOCIAL_MSG_COOP_REJECT:
        handle_coop_reject(event);
        break;
    case SOCIAL_MSG_COOP_START:
        handle_coop_start(event);
        break;
    case SOCIAL_MSG_COOP_INPUT:
        handle_coop_input(event);
        break;
    case SOCIAL_MSG_BREAKOUT_INPUT:
        handle_breakout_input(event);
        break;
    case SOCIAL_MSG_BREAKOUT_STATE:
        handle_breakout_state(event);
        break;
    case SOCIAL_MSG_COOP_END:
        handle_coop_end(event);
        break;
    case SOCIAL_MSG_PK_INVITE:
        handle_pk_invite(event);
        break;
    case SOCIAL_MSG_PK_ACCEPT:
        handle_pk_accept(event);
        break;
    case SOCIAL_MSG_PK_REJECT:
        handle_pk_reject(event);
        break;
    case SOCIAL_MSG_PK_START:
        handle_pk_start(event);
        break;
    case SOCIAL_MSG_PK_COMMAND:
        handle_pk_command(event);
        break;
    case SOCIAL_MSG_PK_ROUND:
        handle_pk_round(event);
        break;
    case SOCIAL_MSG_PK_END:
        handle_pk_end(event);
        break;
    case SOCIAL_MSG_FARM_SUMMARY:
        handle_farm_summary(event);
        break;
    case SOCIAL_MSG_FARM_HELP_REQUEST:
        handle_farm_help_request(event);
        break;
    case SOCIAL_MSG_FARM_ACTION_REQUEST:
        handle_farm_action_request(event);
        break;
    case SOCIAL_MSG_FARM_ACTION_RESULT:
        handle_farm_action_result(event);
        break;
    case SOCIAL_MSG_FARM_HELP_END:
        handle_farm_help_end(event);
        break;
    default:
        break;
    }
}

void app_social_open(void)
{
    app_screen_t return_screen = s_screen;
    if (!pet_can_socialize(&s_pet)) {
        app_show_toast(i18n_text(I18N_SOCIAL_NOT_READY), 1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (social_service_active()) {
        social_service_stop();
    }
    memset(&s_social, 0, sizeof(s_social));
    s_social.active = true;
    s_social.role = SOCIAL_ROLE_NONE;
    s_social.page = SOCIAL_UI_MENU;
    s_social.page_started_ms = app_now_ms();
    s_social.selection = 0;
    s_social_return_screen = return_screen == APP_SCREEN_HOME
                                 ? APP_SCREEN_HOME
                                 : APP_SCREEN_SYSTEM_MENU;
    s_screen = APP_SCREEN_SOCIAL;
    audio_play(AUDIO_FX_CONFIRM);
}

void app_social_stop(void)
{
    if (!s_social.active) {
        social_service_stop();
        return;
    }
    disconnect_to_social_menu();
    s_social.active = false;
}

void app_social_persist(void)
{
    esp_err_t err = storage_save_social(&s_social_state);
    if (err != ESP_OK) {
        ESP_LOGW("social", "save failed: %s", esp_err_to_name(err));
    }
}

static void handle_menu(const input_event_t *event)
{
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP ||
        event->key == INPUT_KEY_RIGHT || event->key == INPUT_KEY_DOWN) {
        bool forward = event->key == INPUT_KEY_RIGHT ||
                       event->key == INPUT_KEY_DOWN;
        s_social.selection = forward
                                 ? (uint8_t)((s_social.selection + 1u) % 4u)
                                 : (uint8_t)((s_social.selection + 3u) % 4u);
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        if (s_social.selection == 0) {
            start_hosting();
        } else if (s_social.selection == 1) {
            start_scanning();
        } else if (s_social.selection == 2) {
            s_social.friend_index = 0;
            s_social.page = SOCIAL_UI_FRIENDS;
            s_social.page_started_ms = app_now_ms();
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            leave_social();
        }
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        leave_social();
    }
}

static void handle_scan(const input_event_t *event)
{
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP ||
        event->key == INPUT_KEY_RIGHT || event->key == INPUT_KEY_DOWN) {
        if (s_social.nearby_count > 0) {
            bool forward = event->key == INPUT_KEY_RIGHT ||
                           event->key == INPUT_KEY_DOWN;
            s_social.nearby_index =
                forward
                    ? (uint8_t)((s_social.nearby_index + 1u) %
                                s_social.nearby_count)
                    : (uint8_t)((s_social.nearby_index +
                                 s_social.nearby_count - 1u) %
                                s_social.nearby_count);
            audio_play(AUDIO_FX_CLICK);
        }
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        if (s_social.nearby_count == 0) {
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        social_nearby_t *peer = &s_social.nearby[s_social.nearby_index];
        copy_mac(s_social.peer_mac, peer->mac);
        s_social.peer_card = peer->card;
        s_social.session_id = esp_random();
        if (s_social.session_id == 0) {
            s_social.session_id = 1;
        }
        s_social.page = SOCIAL_UI_GUEST_WAIT;
        s_social.last_join_ms = 0;
        s_social.page_started_ms = app_now_ms();
        audio_play(AUDIO_FX_CONFIRM);
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        disconnect_to_social_menu();
    }
}

static void handle_host_confirm(const input_event_t *event)
{
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
        send_packet(SOCIAL_MSG_JOIN_ACCEPT, &s_social.local_card,
                    sizeof(s_social.local_card), false, 0);
        s_social.page = SOCIAL_UI_GUEST_WAIT;
        s_social.awaiting_ready = true;
        s_social.last_accept_ms = app_now_ms();
        s_social.page_started_ms = app_now_ms();
        audio_play(AUDIO_FX_CONFIRM);
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        send_packet(SOCIAL_MSG_JOIN_REJECT, NULL, 0, false, 0);
        s_social.page = SOCIAL_UI_HOST_WAIT;
        s_social.last_advertise_ms = 0;
        s_social.page_started_ms = app_now_ms();
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_room(const input_event_t *event)
{
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP ||
        event->key == INPUT_KEY_RIGHT || event->key == INPUT_KEY_DOWN) {
        bool forward = event->key == INPUT_KEY_RIGHT ||
                       event->key == INPUT_KEY_DOWN;
        s_social.selection = forward
                                 ? (uint8_t)((s_social.selection + 1u) % 6u)
                                 : (uint8_t)((s_social.selection + 5u) % 6u);
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        if (s_social.selection == 0) {
            begin_visit();
        } else if (s_social.selection == 1) {
            begin_pk_invite();
        } else if (s_social.selection == 2) {
            begin_coop_invite(SOCIAL_COOP_GAME_HORDE);
        } else if (s_social.selection == 3) {
            begin_coop_invite(SOCIAL_COOP_GAME_BREAKOUT);
        } else if (s_social.selection == 4) {
            s_social.page = SOCIAL_UI_FARM_DIRECTION;
            s_social.selection = 0;
            s_social.page_started_ms = app_now_ms();
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            disconnect_to_social_menu();
        }
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        disconnect_to_social_menu();
    }
}

static void handle_coop_confirm(const input_event_t *event)
{
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
        social_coop_choice_t choice = {
            .game = (uint8_t)s_social.coop_game_kind,
        };
        s_social.page = SOCIAL_UI_COOP_WAIT;
        s_social.page_started_ms = app_now_ms();
        s_social.coop_invite_sent = false;
        s_social.last_coop_retry_ms = s_social.page_started_ms;
        send_packet(SOCIAL_MSG_COOP_ACCEPT, &choice, sizeof(choice),
                    false, 0);
        audio_play(AUDIO_FX_CONFIRM);
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        send_packet(SOCIAL_MSG_COOP_REJECT, NULL, 0, false, 0);
        return_to_room_from_coop(NULL);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_coop_wait(const input_event_t *event)
{
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
        send_packet(s_social.coop_invite_sent
                        ? SOCIAL_MSG_COOP_REJECT
                        : SOCIAL_MSG_COOP_END,
                    NULL, 0, false, 0);
        return_to_room_from_coop(NULL);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_pk_confirm(const input_event_t *event)
{
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
        if (!pet_can_pk(&s_pet) ||
            (s_social.peer_card.capabilities & SOCIAL_CAP_PK) == 0) {
            send_packet(SOCIAL_MSG_PK_REJECT, NULL, 0, false, 0);
            leave_pk_to_room(i18n_text(I18N_SOCIAL_NOT_READY));
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        if (s_social.role == SOCIAL_ROLE_HOST) {
            bool started = start_pk_as_room_host();
            if (!started && s_social.page == SOCIAL_UI_PK_CONFIRM) {
                send_packet(SOCIAL_MSG_PK_END, NULL, 0, false, 0);
                leave_pk_to_room(i18n_text(I18N_OPERATION_FAILED));
                audio_play(AUDIO_FX_CANCEL);
            }
            return;
        }
        s_social.page = SOCIAL_UI_PK_WAIT;
        s_social.page_started_ms = app_now_ms();
        s_social.pk_invite_sent = false;
        s_social.pk_last_packet_ms = app_now_ms();
        send_packet(SOCIAL_MSG_PK_ACCEPT, NULL, 0, false, 0);
        audio_play(AUDIO_FX_CONFIRM);
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        send_packet(SOCIAL_MSG_PK_REJECT, NULL, 0, false, 0);
        leave_pk_to_room(NULL);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_pk_wait(const input_event_t *event)
{
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
        send_packet(s_social.pk_invite_sent
                        ? SOCIAL_MSG_PK_REJECT : SOCIAL_MSG_PK_END,
                    NULL, 0, false, 0);
        leave_pk_to_room(NULL);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_pk_battle(const input_event_t *event)
{
    bool animating = pk_animation_active(app_now_ms());
    if (s_social.pk_match.complete) {
        if (animating) {
            return;
        }
        if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START ||
            event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            if (!s_social.pk_suppress_end &&
                social_service_active()) {
                send_packet(SOCIAL_MSG_PK_END,
                            &s_social.pk_match.last_round,
                            sizeof(s_social.pk_match.last_round),
                            false, 0);
            }
            leave_pk_to_room(NULL);
            audio_play(AUDIO_FX_CONFIRM);
        }
        return;
    }
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
        if (social_service_active()) {
            send_packet(SOCIAL_MSG_PK_END, NULL, 0, false, 0);
        }
        leave_pk_to_room(NULL);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (animating) {
        return;
    }
    if (s_social.pk_local_ready) {
        return;
    }
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP) {
        s_social.pk_selection =
            s_social.pk_selection == PET_PK_ACTION_ATTACK
                ? PET_PK_ACTION_COUNT - 1u
                : (uint8_t)(s_social.pk_selection - 1u);
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_RIGHT ||
               event->key == INPUT_KEY_DOWN) {
        s_social.pk_selection =
            (uint8_t)((s_social.pk_selection + 1u) %
                      PET_PK_ACTION_COUNT);
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        s_social.pk_local_action = s_social.pk_selection;
        s_social.pk_local_ready = true;
        if (s_social.pk_match.local_player == PET_PK_PLAYER_GUEST) {
            send_pk_command();
        }
        audio_play(AUDIO_FX_CONFIRM);
        resolve_pk_round();
    }
}

static void handle_farm_direction(const input_event_t *event)
{
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP ||
        event->key == INPUT_KEY_RIGHT || event->key == INPUT_KEY_DOWN) {
        bool forward = event->key == INPUT_KEY_RIGHT ||
                       event->key == INPUT_KEY_DOWN;
        s_social.selection = forward
                                 ? (uint8_t)((s_social.selection + 1u) % 3u)
                                 : (uint8_t)((s_social.selection + 2u) % 3u);
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        if (s_social.selection == 2) {
            s_social.page = SOCIAL_UI_ROOM;
            s_social.selection = 4;
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        social_farm_help_request_t request = {
            .mode = s_social.selection == 0
                        ? SOCIAL_FARM_HELP_PEER
                        : SOCIAL_FARM_HELP_SELF,
        };
        s_social.session_recorded = false;
        send_packet(SOCIAL_MSG_FARM_HELP_REQUEST, &request,
                    sizeof(request), false, 0);
        if (request.mode == SOCIAL_FARM_HELP_PEER) {
            enter_farm_helper_wait(request.mode);
        } else {
            s_social.farm_help_mode = request.mode;
            send_local_farm_offer();
        }
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        s_social.page = SOCIAL_UI_ROOM;
        s_social.selection = 4;
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_visit(const input_event_t *event)
{
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
        if (s_social.visit_affection < 5) {
            ++s_social.visit_affection;
        }
        uint8_t affection = s_social.visit_affection;
        send_packet(SOCIAL_MSG_VISIT_PET, &affection, sizeof(affection),
                    false, 0);
        s_social.visit_touch_local = false;
        s_social.visit_touch_started_ms = app_now_ms();
        audio_play(AUDIO_FX_CLICK);
        if (affection >= 5) {
            finish_visit(affection);
        }
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        finish_visit(s_social.visit_affection);
    }
}

static void handle_farm_select(const input_event_t *event)
{
    if (s_social.farm_request_pending) {
        return;
    }
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT ||
        event->key == INPUT_KEY_UP || event->key == INPUT_KEY_DOWN) {
        if (event->key == INPUT_KEY_LEFT) {
            s_social.farm_index =
                s_social.farm_index == 0 ? FARM_PLOT_COUNT - 1
                                         : s_social.farm_index - 1;
        } else if (event->key == INPUT_KEY_RIGHT) {
            s_social.farm_index =
                (uint8_t)((s_social.farm_index + 1u) % FARM_PLOT_COUNT);
        } else if (event->key == INPUT_KEY_UP) {
            s_social.farm_index =
                (uint8_t)((s_social.farm_index + FARM_PLOT_COUNT - 4u) %
                          FARM_PLOT_COUNT);
        } else {
            s_social.farm_index =
                (uint8_t)((s_social.farm_index + 4u) % FARM_PLOT_COUNT);
        }
        audio_play(AUDIO_FX_CLICK);
    } else if (event->key == INPUT_KEY_A ||
               event->key == INPUT_KEY_START) {
        guest_send_farm_action();
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        end_farm_help_to_room();
    }
}

static void handle_friends(const input_event_t *event)
{
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_UP) {
        if (s_social.friend_index > 0) {
            --s_social.friend_index;
            audio_play(AUDIO_FX_CLICK);
        }
    } else if (event->key == INPUT_KEY_RIGHT ||
               event->key == INPUT_KEY_DOWN) {
        if (s_social.friend_index + 1 < s_social_state.friend_count) {
            ++s_social.friend_index;
            audio_play(AUDIO_FX_CLICK);
        }
    } else if (event->key == INPUT_KEY_B ||
               event->key == INPUT_KEY_MENU) {
        s_social.page = SOCIAL_UI_MENU;
        s_social.selection = 2;
        audio_play(AUDIO_FX_CANCEL);
    }
}

void app_social_handle(const input_event_t *event)
{
    if (event == NULL || !s_social.active) {
        return;
    }
    switch (s_social.page) {
    case SOCIAL_UI_MENU:
        handle_menu(event);
        break;
    case SOCIAL_UI_SCAN:
        handle_scan(event);
        break;
    case SOCIAL_UI_HOST_CONFIRM:
        handle_host_confirm(event);
        break;
    case SOCIAL_UI_HOST_WAIT:
    case SOCIAL_UI_GUEST_WAIT:
        if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            disconnect_to_social_menu();
        }
        break;
    case SOCIAL_UI_ROOM:
        handle_room(event);
        break;
    case SOCIAL_UI_VISIT:
        handle_visit(event);
        break;
    case SOCIAL_UI_PK_CONFIRM:
        handle_pk_confirm(event);
        break;
    case SOCIAL_UI_PK_WAIT:
        handle_pk_wait(event);
        break;
    case SOCIAL_UI_PK_BATTLE:
        handle_pk_battle(event);
        break;
    case SOCIAL_UI_COOP_CONFIRM:
        handle_coop_confirm(event);
        break;
    case SOCIAL_UI_COOP_WAIT:
        handle_coop_wait(event);
        break;
    case SOCIAL_UI_FARM_DIRECTION:
        handle_farm_direction(event);
        break;
    case SOCIAL_UI_FARM_SELECT:
        handle_farm_select(event);
        break;
    case SOCIAL_UI_FARM_HOST_WAIT:
        if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            end_farm_help_to_room();
        }
        break;
    case SOCIAL_UI_FRIENDS:
        handle_friends(event);
        break;
    case SOCIAL_UI_RESULT:
        if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START ||
            event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            if (s_social.result_return_room) {
                s_social.page = SOCIAL_UI_ROOM;
                s_social.selection = 0;
                s_social.session_recorded = false;
                s_social.page_started_ms = app_now_ms();
            } else {
                disconnect_to_social_menu();
            }
            audio_play(AUDIO_FX_CONFIRM);
        }
        break;
    default:
        break;
    }
}

static void update_discovery(uint32_t now_ms)
{
    if (s_social.page == SOCIAL_UI_HOST_WAIT &&
        (s_social.last_advertise_ms == 0 ||
         now_ms - s_social.last_advertise_ms >=
             SOCIAL_DISCOVERY_INTERVAL_MS)) {
        s_social.last_advertise_ms = now_ms;
        send_packet(SOCIAL_MSG_ADVERTISE, &s_social.local_card,
                    sizeof(s_social.local_card), true, 0);
    } else if (s_social.page == SOCIAL_UI_GUEST_WAIT &&
               (s_social.last_join_ms == 0 ||
                now_ms - s_social.last_join_ms >=
                    SOCIAL_DISCOVERY_INTERVAL_MS)) {
        s_social.last_join_ms = now_ms;
        send_packet(SOCIAL_MSG_JOIN_REQUEST, &s_social.local_card,
                    sizeof(s_social.local_card), false, 0);
    } else if (s_social.role == SOCIAL_ROLE_HOST &&
               s_social.awaiting_ready &&
               (s_social.last_accept_ms == 0 ||
                now_ms - s_social.last_accept_ms >=
                    SOCIAL_DISCOVERY_INTERVAL_MS)) {
        s_social.last_accept_ms = now_ms;
        send_packet(SOCIAL_MSG_JOIN_ACCEPT, &s_social.local_card,
                    sizeof(s_social.local_card), false, 0);
    } else if (s_social.page == SOCIAL_UI_PK_WAIT &&
               (s_social.pk_last_packet_ms == 0 ||
                now_ms - s_social.pk_last_packet_ms >=
                    SOCIAL_PK_RETRY_MS)) {
        s_social.pk_last_packet_ms = now_ms;
        send_packet(s_social.pk_invite_sent
                        ? SOCIAL_MSG_PK_INVITE
                        : SOCIAL_MSG_PK_ACCEPT,
                    NULL, 0, false, 0);
    } else if (s_social.page == SOCIAL_UI_COOP_WAIT &&
               (s_social.last_coop_retry_ms == 0 ||
                now_ms - s_social.last_coop_retry_ms >= 700u)) {
        social_coop_choice_t choice = {
            .game = (uint8_t)s_social.coop_game_kind,
        };
        s_social.last_coop_retry_ms = now_ms;
        send_packet(s_social.coop_invite_sent
                        ? SOCIAL_MSG_COOP_INVITE
                        : SOCIAL_MSG_COOP_ACCEPT,
                    &choice, sizeof(choice), false, 0);
    }
    if (s_social.page == SOCIAL_UI_GUEST_WAIT &&
        now_ms - s_social.page_started_ms >= SOCIAL_DISCOVERY_TIMEOUT_MS) {
        set_result(i18n_text(I18N_SOCIAL_FAILED), false);
        s_social.awaiting_ready = false;
    } else if (s_social.role == SOCIAL_ROLE_HOST &&
               s_social.awaiting_ready &&
               now_ms - s_social.page_started_ms >=
                   SOCIAL_DISCOVERY_TIMEOUT_MS) {
        set_result(i18n_text(I18N_SOCIAL_FAILED), false);
        s_social.awaiting_ready = false;
    } else if ((s_social.page == SOCIAL_UI_PK_CONFIRM ||
                s_social.page == SOCIAL_UI_PK_WAIT) &&
               now_ms - s_social.page_started_ms >=
                   SOCIAL_PK_INVITE_TIMEOUT_MS) {
        send_packet(s_social.page == SOCIAL_UI_PK_WAIT
                        ? (s_social.pk_invite_sent
                               ? SOCIAL_MSG_PK_REJECT
                               : SOCIAL_MSG_PK_END)
                        : SOCIAL_MSG_PK_REJECT,
                    NULL, 0, false, 0);
        leave_pk_to_room(i18n_text(I18N_OPERATION_FAILED));
        audio_play(AUDIO_FX_CANCEL);
    } else if (s_social.page == SOCIAL_UI_FARM_HOST_WAIT &&
               (s_social.last_summary_ms == 0 ||
                now_ms - s_social.last_summary_ms >= 700u)) {
        s_social.last_summary_ms = now_ms;
        send_packet(SOCIAL_MSG_FARM_SUMMARY, &s_social.farm_summary,
                    sizeof(s_social.farm_summary), false, 0);
    } else if (s_social.page == SOCIAL_UI_FARM_SELECT &&
               !s_social.farm_summary_valid &&
               s_social.farm_help_mode != SOCIAL_FARM_HELP_NONE &&
               (s_social.last_summary_ms == 0 ||
                now_ms - s_social.last_summary_ms >= 700u)) {
        s_social.last_summary_ms = now_ms;
        social_farm_help_request_t request = {
            .mode = s_social.farm_help_mode,
        };
        send_packet(SOCIAL_MSG_FARM_HELP_REQUEST, &request,
                    sizeof(request), false, 0);
    } else if (s_social.farm_request_pending &&
               (s_social.last_action_ms == 0 ||
                now_ms - s_social.last_action_ms >= 700u)) {
        social_farm_action_request_t request = {
            .plot_index = s_social.farm_index,
            .action = (uint8_t)
                s_social.farm_summary.plots[s_social.farm_index].action,
        };
        s_social.last_action_ms = now_ms;
        send_packet(SOCIAL_MSG_FARM_ACTION_REQUEST, &request,
                    sizeof(request), false, 0);
    }
    if (s_social.page == SOCIAL_UI_FARM_SELECT &&
        s_social.farm_request_pending &&
        now_ms - s_social.last_action_ms >= 6000u) {
        s_social.farm_request_pending = false;
        set_result(i18n_text(I18N_SOCIAL_FAILED), true);
    }
}

static void update_session_timers(uint32_t now_ms)
{
    now_ms = app_now_ms();
    bool connected_page =
        s_social.page == SOCIAL_UI_ROOM ||
        s_social.page == SOCIAL_UI_TRAVEL_TO_PEER ||
        s_social.page == SOCIAL_UI_VISIT ||
        s_social.page == SOCIAL_UI_PK_CONFIRM ||
        s_social.page == SOCIAL_UI_PK_WAIT ||
        s_social.page == SOCIAL_UI_COOP_CONFIRM ||
        s_social.page == SOCIAL_UI_COOP_WAIT ||
        s_social.page == SOCIAL_UI_FARM_DIRECTION ||
        s_social.page == SOCIAL_UI_FARM_HOST_WAIT ||
        s_social.page == SOCIAL_UI_FARM_SELECT ||
        s_social.page == SOCIAL_UI_RESULT;
    if (!connected_page || s_social.awaiting_ready) {
        return;
    }
    if (s_social.last_heartbeat_ms == 0 ||
        (now_ms - s_social.last_heartbeat_ms >= SOCIAL_HEARTBEAT_MS &&
         (s_social.last_tx_ms == 0 ||
          now_ms - s_social.last_tx_ms >= SOCIAL_HEARTBEAT_MS))) {
        s_social.last_heartbeat_ms = now_ms;
        send_packet(SOCIAL_MSG_HEARTBEAT, NULL, 0, true, 0);
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_WARNING_MS &&
        !s_social.peer_timeout_warned) {
        s_social.peer_timeout_warned = true;
        app_show_toast(i18n_text(I18N_SOCIAL_RECONNECTING), 2200);
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_TIMEOUT_MS &&
        s_social.page != SOCIAL_UI_RESULT) {
        ESP_LOGW("social", "peer timeout silence=%lu ms",
                 (unsigned long)elapsed_since(
                     now_ms, s_social.last_peer_rx_ms));
        if (s_social.page == SOCIAL_UI_COOP_CONFIRM ||
            s_social.page == SOCIAL_UI_COOP_WAIT) {
            return_to_room_from_coop(i18n_text(I18N_SOCIAL_COOP_LOST));
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        if (s_social.page == SOCIAL_UI_PK_CONFIRM ||
            s_social.page == SOCIAL_UI_PK_WAIT) {
            leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        set_result(i18n_text(I18N_SOCIAL_FAILED), false);
        s_social.awaiting_ready = false;
        return;
    }
    if (s_social.page == SOCIAL_UI_TRAVEL_TO_PEER &&
        now_ms - s_social.page_started_ms >= SOCIAL_ROOM_TRAVEL_MS) {
        s_social.page = SOCIAL_UI_ROOM;
        s_social.selection = 0;
        s_social.session_recorded = false;
        s_social.page_started_ms = now_ms;
        app_show_toast(i18n_text(I18N_SOCIAL_CONNECTED), 1200);
        audio_play(AUDIO_FX_HAPPY);
    } else if (s_social.page == SOCIAL_UI_VISIT &&
        now_ms >= s_social.visit_end_ms) {
        finish_visit(s_social.visit_affection);
    } else if ((s_social.page == SOCIAL_UI_COOP_CONFIRM ||
                s_social.page == SOCIAL_UI_COOP_WAIT) &&
               now_ms - s_social.page_started_ms >=
                   SOCIAL_COOP_INVITE_TIMEOUT_MS) {
        if (s_social.page == SOCIAL_UI_COOP_WAIT) {
            send_packet(s_social.coop_invite_sent
                            ? SOCIAL_MSG_COOP_REJECT
                            : SOCIAL_MSG_COOP_END,
                        NULL, 0, false, 0);
        } else {
            send_packet(SOCIAL_MSG_COOP_REJECT, NULL, 0, false, 0);
        }
        return_to_room_from_coop(i18n_text(I18N_OPERATION_FAILED));
        audio_play(AUDIO_FX_CANCEL);
    } else if (s_social.page == SOCIAL_UI_RESULT &&
               now_ms - s_social.page_started_ms >=
                   SOCIAL_RESULT_HOLD_MS) {
        if (s_social.result_return_room) {
            s_social.page = SOCIAL_UI_ROOM;
            s_social.selection = 0;
            s_social.session_recorded = false;
            s_social.page_started_ms = now_ms;
        } else {
            disconnect_to_social_menu();
        }
    }
}

static void update_coop_game(uint32_t now_ms)
{
    now_ms = app_now_ms();
    if (!social_service_active()) {
        s_social.coop_suppress_end = true;
        cancel_coop_game_without_reward();
        return;
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_WARNING_MS &&
        !s_social.peer_timeout_warned) {
        s_social.peer_timeout_warned = true;
        app_show_toast(i18n_text(I18N_SOCIAL_RECONNECTING), 2200);
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_TIMEOUT_MS) {
        ESP_LOGW("social", "co-op peer timeout silence=%lu ms",
                 (unsigned long)elapsed_since(
                     now_ms, s_social.last_peer_rx_ms));
        s_social.coop_suppress_end = true;
        app_show_toast(i18n_text(I18N_SOCIAL_COOP_LOST), 1600);
        cancel_coop_game_without_reward();
        return;
    }
    if (s_social.last_heartbeat_ms == 0 ||
        (now_ms - s_social.last_heartbeat_ms >= SOCIAL_HEARTBEAT_MS &&
         (s_social.last_tx_ms == 0 ||
          now_ms - s_social.last_tx_ms >= SOCIAL_HEARTBEAT_MS))) {
        s_social.last_heartbeat_ms = now_ms;
        send_packet(SOCIAL_MSG_HEARTBEAT, NULL, 0, true, 0);
    }
    if (s_social.coop_game_kind == SOCIAL_COOP_GAME_BREAKOUT) {
        if (s_social.coop_game_authority) {
            if (s_social.last_breakout_state_ms == 0 ||
                now_ms - s_social.last_breakout_state_ms >= 50u) {
                coop_breakout_snapshot_t snapshot;
                if (coop_breakout_export_snapshot(
                        &s_game.breakout, &snapshot)) {
                    send_packet(SOCIAL_MSG_BREAKOUT_STATE, &snapshot,
                                sizeof(snapshot), false, 0);
                }
                s_social.last_breakout_state_ms = now_ms;
            }
        } else {
            uint8_t input = breakout_input_mask();
            if (input != s_social.breakout_last_input ||
                s_social.last_breakout_input_ms == 0 ||
                now_ms - s_social.last_breakout_input_ms >= 50u) {
                social_breakout_input_t packet = {
                    .paddle_x = (int16_t)lroundf(
                        s_game.breakout.paddle_x[
                            s_game.breakout.local_player]),
                    .input = input,
                };
                send_packet(SOCIAL_MSG_BREAKOUT_INPUT, &packet,
                            sizeof(packet), false, 0);
                s_social.breakout_last_input = input;
                s_social.last_breakout_input_ms = now_ms;
            }
        }
        return;
    }
    survivor_game_set_local_waiting(&s_game.survivor, s_pet.asleep);
    uint8_t input = coop_input_mask();
    uint8_t previous_revive_target = s_social.coop_revive_target;
    uint8_t revive_event =
        survivor_game_take_remote_revive_event(&s_game.survivor);
    if (revive_event > 0) {
        s_social.coop_revive_target = revive_event;
        s_social.coop_revive_until_ms = now_ms + 1500u;
    } else if (s_social.coop_revive_until_ms != 0 &&
               (int32_t)(now_ms - s_social.coop_revive_until_ms) >= 0) {
        s_social.coop_revive_target = 0;
        s_social.coop_revive_until_ms = 0;
    }
    if (input != s_social.coop_last_input ||
        s_social.coop_revive_target != previous_revive_target ||
        s_social.last_coop_input_ms == 0 ||
        now_ms - s_social.last_coop_input_ms >= 500u) {
        social_coop_input_t packet = {
            .input = input,
            .revive_target = s_social.coop_revive_target,
            .defense_hp = s_game.survivor.defense_hp,
            .alive_mask =
                (uint8_t)((s_game.survivor.players[0].alive ? 1u : 0u) |
                          (s_game.survivor.players[1].alive ? 2u : 0u)),
            .flags =
                (uint8_t)((!s_game.survivor.complete &&
                           s_game.survivor.defense_hp > 0)
                              ? SOCIAL_COOP_FLAG_ACTIVE : 0u),
            .wave = s_game.survivor.wave,
            .kills = s_game.survivor.kills,
            .score = s_game.survivor.score,
        };
        send_packet(SOCIAL_MSG_COOP_INPUT, &packet, sizeof(packet),
                    false, 0);
        s_social.coop_last_input = input;
        s_social.last_coop_input_ms = now_ms;
    }
}

static void update_pk_game(uint32_t now_ms)
{
    now_ms = app_now_ms();
    if (!social_service_active()) {
        s_social.pk_suppress_end = true;
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        return;
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_WARNING_MS &&
        !s_social.peer_timeout_warned) {
        s_social.peer_timeout_warned = true;
        app_show_toast(i18n_text(I18N_SOCIAL_RECONNECTING), 2200);
    }
    if (s_social.last_peer_rx_ms != 0 &&
        elapsed_since(now_ms, s_social.last_peer_rx_ms) >=
            SOCIAL_PEER_TIMEOUT_MS) {
        ESP_LOGW("social", "pk peer timeout silence=%lu ms",
                 (unsigned long)elapsed_since(
                     now_ms, s_social.last_peer_rx_ms));
        s_social.pk_suppress_end = true;
        leave_pk_to_room(i18n_text(I18N_SOCIAL_PK_LOST));
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_social.last_heartbeat_ms == 0 ||
        (now_ms - s_social.last_heartbeat_ms >= SOCIAL_HEARTBEAT_MS &&
         (s_social.last_tx_ms == 0 ||
          now_ms - s_social.last_tx_ms >= SOCIAL_HEARTBEAT_MS))) {
        s_social.last_heartbeat_ms = now_ms;
        send_packet(SOCIAL_MSG_HEARTBEAT, NULL, 0, true, 0);
    }

    if (s_social.pk_last_round_ms != 0) {
        uint32_t animation_elapsed =
            elapsed_since(now_ms, s_social.pk_last_round_ms);
        if (!s_social.pk_impact_sound_played &&
            animation_elapsed >= SOCIAL_PK_IMPACT_MS) {
            s_social.pk_impact_sound_played = true;
            play_pk_round_sound(&s_social.pk_match.last_round);
        }
        if (s_social.pk_match.complete &&
            !s_social.pk_final_sound_played &&
            animation_elapsed >= SOCIAL_PK_FINAL_SOUND_MS) {
            s_social.pk_final_sound_played = true;
            play_pk_final_sound();
        }
    }

    if (s_social.role == SOCIAL_ROLE_HOST &&
        s_social.pk_shot_pending &&
        now_ms - s_social.pk_last_round_tx_ms >= SOCIAL_PK_RETRY_MS) {
        s_social.pk_last_round_tx_ms = now_ms;
        send_packet(SOCIAL_MSG_PK_ROUND, &s_social.pk_match.last_round,
                    sizeof(s_social.pk_match.last_round), false, 0);
    }
    if (!s_social.pk_match.complete &&
        !s_social.pk_local_ready &&
        !s_social.pk_shot_pending &&
        s_social.pk_command_started_ms != 0 &&
        (int32_t)(now_ms - s_social.pk_command_started_ms) >=
            (int32_t)SOCIAL_PK_COMMAND_TIMEOUT_MS) {
        s_social.pk_local_action = PET_PK_ACTION_GUARD;
        s_social.pk_selection = PET_PK_ACTION_GUARD;
        s_social.pk_local_ready = true;
        if (s_social.pk_match.local_player == PET_PK_PLAYER_GUEST) {
            send_pk_command();
        }
        resolve_pk_round();
    }
    if (s_social.pk_match.local_player == PET_PK_PLAYER_GUEST &&
        s_social.pk_local_ready && !s_social.pk_match.complete &&
        now_ms - s_social.pk_last_packet_ms >= SOCIAL_PK_RETRY_MS) {
        send_pk_command();
    }
}

void app_social_update(uint32_t now_ms)
{
    if (!s_social.active) {
        return;
    }
    social_service_event_t event;
    while (social_service_receive(&event)) {
        handle_packet(&event);
    }
    now_ms = app_now_ms();
    if (social_service_active() &&
        (s_social.last_radio_keepalive_ms == 0 ||
         now_ms - s_social.last_radio_keepalive_ms >= 1000u)) {
        s_social.last_radio_keepalive_ms = now_ms;
        social_service_keepalive_radio();
    }
    if (s_social.coop_game_active) {
        update_coop_game(now_ms);
        return;
    }
    if (s_social.pk_game_active) {
        update_pk_game(now_ms);
        return;
    }
    if (!social_service_active()) {
        return;
    }
    update_discovery(now_ms);
    update_session_timers(now_ms);
}

bool app_social_coop_game_active(void)
{
    return s_social.active && s_social.coop_game_active;
}

void app_social_coop_game_finished(void)
{
    if (!s_social.coop_game_active) {
        return;
    }
    if (!s_social.coop_suppress_end && social_service_active()) {
        send_packet(SOCIAL_MSG_COOP_END, NULL, 0, false, 0);
    }
    if (s_social.coop_game_kind == SOCIAL_COOP_GAME_BREAKOUT &&
        s_game.breakout.score > 0) {
        record_friend(SOCIAL_MODE_COOP);
    }
    social_coop_game_t finished_game = s_social.coop_game_kind;
    s_social.coop_game_active = false;
    s_social.coop_suppress_end = false;
    s_social.coop_game_authority = false;
    s_social.coop_invite_sent = false;
    s_social.coop_last_input = 0;
    s_social.last_coop_input_ms = 0;
    s_social.last_coop_retry_ms = 0;
    s_social.breakout_last_input = 0;
    s_social.last_breakout_input_ms = 0;
    s_social.last_breakout_state_ms = 0;
    s_social.coop_game_kind = SOCIAL_COOP_GAME_HORDE;
    s_social.page = SOCIAL_UI_ROOM;
    s_social.selection =
        finished_game == SOCIAL_COOP_GAME_BREAKOUT ? 3u : 2u;
    s_social.page_started_ms = app_now_ms();
    s_social.last_peer_rx_ms = app_now_ms();
    s_social.last_heartbeat_ms = 0;
    s_screen = APP_SCREEN_SOCIAL;
}

void app_social_render(void)
{
    social_card_t nearby_cards[SOCIAL_MAX_NEARBY];
    for (uint8_t i = 0; i < s_social.nearby_count; ++i) {
        nearby_cards[i] = s_social.nearby[i].card;
    }
    social_ui_model_t model = {
        .page = s_social.page,
        .base = &s_view,
        .peer = social_card_valid(&s_social.peer_card)
                    ? &s_social.peer_card : NULL,
        .nearby = s_social.nearby_count > 0 ? nearby_cards : NULL,
        .friends = &s_social_state,
        .farm = s_social.farm_summary_valid
                    ? &s_social.farm_summary : NULL,
        .nearby_count = s_social.nearby_count,
        .nearby_index = s_social.nearby_index,
        .selection = s_social.selection,
        .friend_index = s_social.friend_index,
        .farm_index = s_social.farm_index,
        .visit_affection = s_social.visit_affection,
        .pk_selection = s_social.pk_selection,
        .coop_game = s_social.coop_game_kind,
        .pk_command_ready = s_social.pk_local_ready,
        .pk_waiting_remote =
            s_social.pk_local_ready || s_social.pk_shot_pending,
        .visit_touch_local = s_social.visit_touch_local,
        .visit_touch_started_ms = s_social.visit_touch_started_ms,
        .pk_animation_started_ms = s_social.pk_last_round_ms,
        .page_started_ms = s_social.page_started_ms,
        .now_ms = app_now_ms(),
        .pk = s_social.pk_game_active ? &s_social.pk_match : NULL,
        .notice = s_social.notice,
    };
    social_ui_draw(&model);
}
