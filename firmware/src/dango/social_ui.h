#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "social.h"
#include "ui.h"

typedef enum {
    SOCIAL_UI_MENU = 0,
    SOCIAL_UI_HOST_WAIT,
    SOCIAL_UI_SCAN,
    SOCIAL_UI_HOST_CONFIRM,
    SOCIAL_UI_GUEST_WAIT,
    SOCIAL_UI_TRAVEL_TO_PEER,
    SOCIAL_UI_ROOM,
    SOCIAL_UI_VISIT,
    SOCIAL_UI_PK_CONFIRM,
    SOCIAL_UI_PK_WAIT,
    SOCIAL_UI_PK_BATTLE,
    SOCIAL_UI_COOP_CONFIRM,
    SOCIAL_UI_COOP_WAIT,
    SOCIAL_UI_FARM_DIRECTION,
    SOCIAL_UI_FARM_HOST_WAIT,
    SOCIAL_UI_FARM_SELECT,
    SOCIAL_UI_FRIENDS,
    SOCIAL_UI_RESULT,
} social_ui_page_t;

typedef struct {
    social_ui_page_t page;
    const ui_view_t *base;
    const social_card_t *peer;
    const social_card_t *nearby;
    const social_state_t *friends;
    const social_farm_summary_t *farm;
    uint8_t nearby_count;
    uint8_t nearby_index;
    uint8_t selection;
    uint8_t friend_index;
    uint8_t farm_index;
    uint8_t visit_affection;
    uint8_t pk_selection;
    social_coop_game_t coop_game;
    bool pk_command_ready;
    bool pk_waiting_remote;
    bool visit_touch_local;
    uint32_t visit_touch_started_ms;
    uint32_t pk_animation_started_ms;
    uint32_t page_started_ms;
    uint32_t now_ms;
    const pet_pk_match_t *pk;
    const char *notice;
} social_ui_model_t;

void social_ui_draw(const social_ui_model_t *model);
