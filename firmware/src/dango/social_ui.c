#include "social_ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "career.h"
#include "display.h"
#include "sprites.h"

#define SOCIAL_HEADER_HEIGHT 28
#define SOCIAL_IDLE_INTERACTION_PERIOD_MS 3800u
#define SOCIAL_IDLE_INTERACTION_MS 1100u
#define SOCIAL_TOUCH_ANIMATION_MS 900u

static const uint16_t k_background = DISPLAY_RGB565(221, 244, 255);

static bool animation_active(uint32_t started_ms, uint32_t now_ms,
                             uint32_t duration_ms)
{
    return started_ms != 0 && now_ms - started_ms < duration_ms;
}

static bool idle_interaction_active(uint32_t now_ms, uint32_t *elapsed_ms)
{
    uint32_t elapsed =
        now_ms % SOCIAL_IDLE_INTERACTION_PERIOD_MS;
    if (elapsed >= SOCIAL_IDLE_INTERACTION_MS) {
        return false;
    }
    if (elapsed_ms != NULL) {
        *elapsed_ms = elapsed;
    }
    return true;
}

static void draw_social_heart(int x, int y, uint16_t color)
{
    display_fill_circle(x - 3, y - 2, 3, color);
    display_fill_circle(x + 3, y - 2, 3, color);
    display_fill_rect(x - 6, y - 1, 12, 4, color);
    display_line(x - 6, y + 2, x, y + 8, color);
    display_line(x + 6, y + 2, x, y + 8, color);
}

static void draw_heart_burst(int center_x, int center_y, uint32_t elapsed_ms,
                             uint32_t duration_ms)
{
    int rise = (int)(elapsed_ms * 24u / duration_ms);
    uint16_t color = elapsed_ms < duration_ms / 2u
                         ? DISPLAY_PINK : DISPLAY_CORAL;
    draw_social_heart(center_x - 13, center_y - rise, color);
    draw_social_heart(center_x, center_y - 7 - rise, DISPLAY_CORAL);
    draw_social_heart(center_x + 14, center_y - rise, DISPLAY_YELLOW);
}

static void draw_petting_hand(int x, int y, uint32_t now_ms)
{
    int sway = (int)(sinf((float)now_ms / 70.0f) * 5.0f);
    uint16_t skin = DISPLAY_RGB565(255, 211, 174);
    uint16_t sleeve = DISPLAY_RGB565(91, 170, 255);
    int hand_x = x + sway;
    display_fill_rect(hand_x - 9, y, 18, 9, skin);
    display_fill_rect(hand_x - 12, y + 6, 24, 6, skin);
    for (int i = 0; i < 4; ++i) {
        display_fill_rect(hand_x - 10 + i * 5, y - 5 + (i & 1),
                          3, 8, skin);
    }
    display_fill_rect(hand_x - 14, y + 12, 28, 6, sleeve);
    display_line(hand_x - 18, y, hand_x - 23, y - 4, DISPLAY_WHITE);
    display_line(hand_x + 18, y + 1, hand_x + 23, y - 3,
                 DISPLAY_YELLOW);
}

static void draw_header(const char *title, const char *status)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, SOCIAL_HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 7, title, DISPLAY_YELLOW, 1);
    if (status != NULL && status[0] != '\0') {
        display_text_right(231, 7, status, DISPLAY_WHITE, 1);
    }
}

static void draw_footer(bool compact)
{
    display_fill_rect(0, 224, DISPLAY_WIDTH, 16, DISPLAY_NAVY);
    display_text_center(
        120, 228,
        i18n_text(compact ? I18N_SOCIAL_HINT_COMPACT : I18N_SOCIAL_HINT),
        DISPLAY_WHITE, 1);
}

static const char *stage_name(uint8_t stage)
{
    static const i18n_key_t keys[] = {
        I18N_STAGE_EGG, I18N_STAGE_BABY, I18N_STAGE_CHILD,
        I18N_STAGE_TEEN, I18N_STAGE_ADULT,
    };
    return stage < sizeof(keys) / sizeof(keys[0])
               ? i18n_text(keys[stage]) : i18n_text(I18N_UNKNOWN);
}

static const char *path_name(uint8_t path)
{
    return i18n_text(path == PET_PATH_CARING ? I18N_CARE_PATH :
                     path == PET_PATH_BATTLE ? I18N_BATTLE_PATH :
                     I18N_BALANCED_PATH);
}

static const char *platform_name(uint8_t platform)
{
    return platform == SOCIAL_PLATFORM_DANGO_BOY ? "DANGO" :
           platform == SOCIAL_PLATFORM_RETRO_BOY ? "RETRO" : "?";
}

static void draw_card_summary(const social_card_t *card, int y,
                              bool selected, uint32_t now_ms)
{
    if (card == NULL) {
        return;
    }
    char id[8];
    char mbti[8];
    char line[48];
    social_format_device_id(card->device_id, id, sizeof(id));
    social_format_mbti(card, mbti, sizeof(mbti));
    if (selected) {
        display_fill_rect(8, y - 3, 224, 45, DISPLAY_YELLOW);
        display_rect(8, y - 3, 224, 45, DISPLAY_NAVY);
    } else {
        display_round_rect(8, y - 3, 224, 45, 4, DISPLAY_WHITE);
    }
    display_text(16, y + 3, platform_name(card->platform),
                 DISPLAY_PURPLE, 1);
    display_text_right(225, y + 3, id, DISPLAY_NAVY, 1);
    snprintf(line, sizeof(line), "%s  %s  %s",
             stage_name(card->stage), path_name(card->path), mbti);
    display_text(16, y + 18, line, DISPLAY_NAVY, 1);
    if (selected && ((now_ms / 350u) & 1u) != 0) {
        display_fill_circle(220, y + 25, 3, DISPLAY_CORAL);
    }
}

static void draw_menu(const social_ui_model_t *model)
{
    static const i18n_key_t options[] = {
        I18N_SOCIAL_HOST, I18N_SOCIAL_FIND,
        I18N_SOCIAL_FRIENDS, I18N_BACK,
    };
    char count[24];
    snprintf(count, sizeof(count), "%u/%u",
             model->friends != NULL ? model->friends->friend_count : 0,
             SOCIAL_MAX_FRIENDS);
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL), count);
    for (uint8_t i = 0; i < sizeof(options) / sizeof(options[0]); ++i) {
        int y = 48 + i * 38;
        bool selected = i == model->selection;
        if (selected) {
            display_fill_rect(18, y - 4, 204, 30, DISPLAY_YELLOW);
            display_rect(18, y - 4, 204, 30, DISPLAY_NAVY);
        } else {
            display_round_rect(18, y - 4, 204, 30, 5, DISPLAY_WHITE);
        }
        display_text(36, y + 4, i18n_text(options[i]), DISPLAY_NAVY, 1);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_host_wait(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_HOST),
                i18n_text(I18N_SOCIAL_WAIT));
    display_fill_circle(120, 96, 31, DISPLAY_MINT);
    display_circle(120, 96, 31, DISPLAY_NAVY);
    display_text_center(120, 91, "ESP-NOW", DISPLAY_NAVY, 1);
    display_text_center(120, 145, i18n_text(I18N_SOCIAL_WAIT),
                        DISPLAY_NAVY, 1);
    char hint[40];
    snprintf(hint, sizeof(hint), "%s  B %s",
             platform_name(social_platform_for_board()),
             i18n_text(I18N_BACK));
    display_text_center(120, 177, hint, DISPLAY_PURPLE, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_scan(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_FIND),
                model->nearby_count == 0
                    ? i18n_text(I18N_SOCIAL_SCANNING) : NULL);
    if (model->nearby_count == 0) {
        display_fill_circle(120, 98, 28, DISPLAY_LIGHT_GRAY);
        display_circle(120, 98, 28, DISPLAY_GRAY);
        display_text_center(120, 94, "...", DISPLAY_NAVY, 2);
        display_text_center(120, 146,
                            i18n_text(I18N_SOCIAL_EMPTY),
                            DISPLAY_NAVY, 1);
    } else {
        for (uint8_t i = 0; i < model->nearby_count; ++i) {
            draw_card_summary(&model->nearby[i], 33 + i * 48,
                              i == model->nearby_index, model->now_ms);
        }
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_host_confirm(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_CONNECTED),
                i18n_text(I18N_CONFIRM));
    draw_card_summary(model->peer, 45, true, model->now_ms);
    display_text_center(120, 111,
                        i18n_text(I18N_SOCIAL_VISIT),
                        DISPLAY_NAVY, 1);
    display_round_rect(42, 137, 66, 42, 5, DISPLAY_GREEN);
    display_round_rect(132, 137, 66, 42, 5, DISPLAY_CORAL);
    display_text_center(75, 152, "A OK", DISPLAY_WHITE, 1);
    display_text_center(165, 152, "B NO", DISPLAY_WHITE, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_guest_wait(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_CONNECTED),
                i18n_text(I18N_WAITING));
    display_fill_circle(120, 99, 31, DISPLAY_SKY);
    display_circle(120, 99, 31, DISPLAY_NAVY);
    display_text_center(120, 94, "...", DISPLAY_WHITE, 2);
    display_text_center(120, 150, i18n_text(I18N_WAITING),
                        DISPLAY_NAVY, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_social_route(const int points[][2], uint8_t point_count)
{
    for (uint8_t i = 0; i + 1u < point_count; ++i) {
        for (int offset = -3; offset <= 3; ++offset) {
            display_line(points[i][0], points[i][1] + offset,
                         points[i + 1u][0], points[i + 1u][1] + offset,
                         DISPLAY_CREAM);
        }
        display_line(points[i][0], points[i][1],
                     points[i + 1u][0], points[i + 1u][1],
                     DISPLAY_GRAY);
    }
    for (uint8_t i = 0; i + 1u < point_count; ++i) {
        int dx = points[i + 1u][0] - points[i][0];
        int dy = points[i + 1u][1] - points[i][1];
        int length = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        for (int step = 2; step < length; step += 9) {
            int x = points[i][0] + dx * step / length;
            int y = points[i][1] + dy * step / length;
            display_fill_circle(x, y, 1, DISPLAY_YELLOW);
        }
    }
}

static void draw_social_door(int x, int y, bool peer)
{
    uint16_t wall = peer ? DISPLAY_PURPLE : DISPLAY_MINT;
    display_fill_rect(x - 3, y - 13, 42, 52, DISPLAY_NAVY);
    display_fill_rect(x, y - 10, 36, 46, wall);
    display_round_rect(x + 7, y + 2, 22, 34, 4, DISPLAY_BROWN);
    display_fill_rect(x + 10, y + 5, 16, 28, DISPLAY_NAVY);
    display_fill_circle(x + 23, y + 20, 2, DISPLAY_YELLOW);
    display_line(x - 4, y - 13, x + 20, y - 24, DISPLAY_CORAL);
    display_line(x + 20, y - 24, x + 43, y - 13, DISPLAY_CORAL);
}

static void route_position(const int points[][2], uint8_t point_count,
                           uint16_t progress, int *x, int *y)
{
    uint32_t scaled = (uint32_t)progress * (point_count - 1u);
    uint8_t index = (uint8_t)(scaled / 1000u);
    uint16_t fraction = (uint16_t)(scaled % 1000u);
    if (index >= point_count - 1u) {
        *x = points[point_count - 1u][0];
        *y = points[point_count - 1u][1];
        return;
    }
    *x = points[index][0] +
         (points[index + 1u][0] - points[index][0]) * fraction / 1000;
    *y = points[index][1] +
         (points[index + 1u][1] - points[index][1]) * fraction / 1000;
}

static void draw_travel_to_peer(const social_ui_model_t *model)
{
    static const int route[][2] = {
        {33, 160}, {55, 148}, {74, 124}, {101, 116},
        {128, 128}, {155, 118}, {179, 105}, {207, 108},
    };
    display_clear(DISPLAY_RGB565(202, 239, 255));
    draw_header(i18n_text(I18N_SOCIAL_CONNECTED),
                model->peer != NULL
                    ? platform_name(model->peer->platform) : NULL);
    display_fill_rect(0, 29, DISPLAY_WIDTH, 181, DISPLAY_RGB565(188, 232, 173));
    display_fill_circle(35, 48, 22, DISPLAY_RGB565(218, 247, 255));
    display_fill_circle(57, 48, 15, DISPLAY_RGB565(218, 247, 255));
    display_fill_circle(199, 55, 18, DISPLAY_RGB565(218, 247, 255));
    display_fill_circle(219, 55, 23, DISPLAY_RGB565(218, 247, 255));
    display_fill_circle(80, 177, 46, DISPLAY_RGB565(119, 201, 123));
    display_fill_circle(171, 183, 54, DISPLAY_RGB565(105, 190, 112));
    draw_social_route(route,
                      (uint8_t)(sizeof(route) / sizeof(route[0])));
    draw_social_door(13, 128, false);
    draw_social_door(190, 98, true);

    uint32_t elapsed =
        model->now_ms - model->page_started_ms;
    uint32_t bounded =
        elapsed < SOCIAL_ROOM_TRAVEL_MS ? elapsed : SOCIAL_ROOM_TRAVEL_MS;
    uint16_t progress =
        (uint16_t)(bounded * 1000u / SOCIAL_ROOM_TRAVEL_MS);
    int pet_x;
    int pet_y;
    route_position(route,
                   (uint8_t)(sizeof(route) / sizeof(route[0])),
                   progress, &pet_x, &pet_y);
    uint8_t height = progress > 880u
                         ? (uint8_t)(72u - (progress - 880u) / 16u)
                         : 72u;
    if (height < 55u) {
        height = 55u;
    }
    if (model->base != NULL && model->base->pet != NULL) {
        int step = (int)(elapsed / 90u) & 1;
        ui_draw_pet_motion(model->base, pet_x, pet_y - step,
                           0, 0, height);
    }
    if (progress > 930u) {
        display_fill_rect(200, 103, 16, 28, DISPLAY_NAVY);
        display_fill_circle(213, 118, 2, DISPLAY_YELLOW);
    }

    if (progress > 780u) {
        int pulse = 5 + (int)((elapsed / 90u) % 5u);
        display_circle(206, 109, pulse + 12, DISPLAY_YELLOW);
        display_circle(206, 109, pulse + 18, DISPLAY_WHITE);
    }

    const char *status =
        progress < 180u ? i18n_text(I18N_SOCIAL_DEPARTING) :
        progress < 850u ? i18n_text(I18N_SOCIAL_TO_PEER) :
        i18n_text(I18N_SOCIAL_ARRIVING);
    display_text_center(120, 198, status, DISPLAY_NAVY, 1);
    display_round_rect(30, 213, 180, 9, 3, DISPLAY_NAVY);
    display_fill_rect(33, 216, 174, 3, DISPLAY_LIGHT_GRAY);
    int progress_width = 174 * (int)progress / 1000;
    if (progress_width > 0) {
        display_fill_rect(33, 216, progress_width, 3, DISPLAY_PINK);
    }
}

static bool build_peer_view(const social_ui_model_t *model, ui_view_t *view,
                            pet_state_t *preview)
{
    if (model == NULL || view == NULL || preview == NULL ||
        model->base == NULL || model->base->pet == NULL) {
        return false;
    }
    *view = *model->base;
    *preview = *model->base->pet;
    if (model->peer != NULL) {
        preview->stage = (pet_stage_t)model->peer->stage;
        preview->path = (pet_path_t)model->peer->path;
        preview->accessories = model->peer->accessories;
    }
    preview->asleep = false;
    preview->sick = false;
    preview->frailty_seconds = 0;
    view->pet = preview;
    view->weapons = NULL;
    view->grumpy = false;
    return true;
}

static bool prepare_peer_room(
    const social_ui_model_t *model, ui_view_t *view, pet_state_t *preview,
    pet_wall_decor_state_t *wall_decor,
    pet_floor_decor_state_t *floor_decor, pet_bedding_state_t *bedding)
{
    if (!build_peer_view(model, view, preview) ||
        wall_decor == NULL || floor_decor == NULL || bedding == NULL) {
        return false;
    }
    pet_wall_decor_default(wall_decor);
    pet_floor_decor_default(floor_decor);
    pet_bedding_default(bedding);
    if (model->peer != NULL) {
        if (model->peer->room.wall_decor < PET_WALL_DECOR_COUNT) {
            wall_decor->active = model->peer->room.wall_decor;
            wall_decor->owned_mask =
                (uint16_t)(1u << wall_decor->active);
        }
        if (model->peer->room.floor_decor < PET_FLOOR_DECOR_COUNT) {
            floor_decor->active = model->peer->room.floor_decor;
            floor_decor->owned_mask =
                (uint16_t)(1u << floor_decor->active);
        }
        if (model->peer->room.bedding < PET_BEDDING_COUNT) {
            bedding->active = model->peer->room.bedding;
            bedding->owned_mask =
                (uint16_t)(1u << bedding->active);
        }
    }
    view->wall_decor = wall_decor;
    view->floor_decor = floor_decor;
    view->bedding = bedding;
    view->travel = NULL;
    return true;
}

static void draw_peer_pet(const social_ui_model_t *model, int x, int baseline,
                          uint8_t height_percent)
{
    ui_view_t peer_view;
    pet_state_t preview;
    if (build_peer_view(model, &peer_view, &preview)) {
        ui_draw_pet_motion(&peer_view, x, baseline, 0, 0,
                           height_percent);
    }
}

static void draw_room(const social_ui_model_t *model)
{
    enum { VISIBLE_ROWS = 3 };
    static const i18n_key_t options[] = {
        I18N_SOCIAL_VISIT, I18N_SOCIAL_PK,
        I18N_SOCIAL_COOP, I18N_SOCIAL_BREAKOUT,
        I18N_SOCIAL_FARM_HELP, I18N_BACK,
    };
    uint8_t option_count =
        (uint8_t)(sizeof(options) / sizeof(options[0]));
    uint8_t selected = model->selection < option_count
                           ? model->selection : 0;
    int first = selected < VISIBLE_ROWS
                    ? 0 : selected - VISIBLE_ROWS + 1;
    if (first > (int)option_count - VISIBLE_ROWS) {
        first = option_count > VISIBLE_ROWS
                    ? option_count - VISIBLE_ROWS : 0;
    }
    ui_view_t room_view;
    pet_state_t room_pet;
    pet_wall_decor_state_t wall_decor;
    pet_floor_decor_state_t floor_decor;
    pet_bedding_state_t bedding;
    display_clear(k_background);
    if (prepare_peer_room(model, &room_view, &room_pet, &wall_decor,
                          &floor_decor, &bedding)) {
        ui_draw_room_shell(
            &room_view,
            model->peer != NULL &&
                (model->peer->room.flags &
                 SOCIAL_ROOM_FLAG_CABINET) != 0);
        ui_draw_room_wall_decor(
            &room_view,
            model->peer != NULL ? model->peer->room.wall_hanging : 0);
    }
    char position[16];
    snprintf(position, sizeof(position), "%u/%u",
             selected + 1u, option_count);
    draw_header(i18n_text(I18N_SOCIAL_ROOM), position);
    uint32_t idle_elapsed = 0;
    bool interacting =
        idle_interaction_active(model->now_ms, &idle_elapsed);
    int lean = interacting
                   ? 3 + (int)(sinf((float)idle_elapsed / 150.0f) * 2.0f)
                   : 0;
    int hop = interacting
                  ? (int)(fabsf(sinf((float)idle_elapsed / 135.0f)) * 3.0f)
                  : 0;
    if (model->base != NULL && model->base->pet != NULL) {
        ui_draw_pet_motion(model->base, 59, 145, lean, -hop, 82);
    }
    draw_peer_pet(model, 181 - lean, 145 - hop, 82);
    if (interacting) {
        draw_heart_burst(120, 118, idle_elapsed, SOCIAL_IDLE_INTERACTION_MS);
    } else {
        draw_social_heart(120, 117, DISPLAY_PINK);
    }
    for (int row = 0; row < VISIBLE_ROWS && first + row < option_count;
         ++row) {
        uint8_t index = (uint8_t)(first + row);
        int y = 148 + row * 24;
        bool is_selected = index == selected;
        if (is_selected) {
            display_round_rect(8, y - 2, 224, 23, 5, DISPLAY_YELLOW);
        }
        display_round_rect(11, y, 218, 19, 4,
                           is_selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_text_center(120, y + 5, i18n_text(options[index]),
                            is_selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
    }
    if (option_count > VISIBLE_ROWS) {
        int track_y = 151;
        int track_h = 62;
        int thumb_h = track_h * VISIBLE_ROWS / option_count;
        int thumb_y = track_y +
                      (track_h - thumb_h) * first /
                          (option_count - VISIBLE_ROWS);
        display_fill_rect(233, track_y, 2, track_h, DISPLAY_LIGHT_GRAY);
        display_fill_rect(233, thumb_y, 2, thumb_h, DISPLAY_PURPLE);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_pk_confirm(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_PK),
                i18n_text(I18N_SOCIAL_CONNECTED));
    draw_card_summary(model->peer, 43, true, model->now_ms);
    display_text_center(120, 104,
                        i18n_text(I18N_SOCIAL_PK_INVITE),
                        DISPLAY_NAVY, 1);
    display_round_rect(42, 130, 66, 42, 5, DISPLAY_GREEN);
    display_round_rect(132, 130, 66, 42, 5, DISPLAY_CORAL);
    display_text_center(75, 145, "A OK", DISPLAY_WHITE, 1);
    display_text_center(165, 145, "B NO", DISPLAY_WHITE, 1);
    display_text_center(120, 188, i18n_text(I18N_SOCIAL_PK_FORMAT),
                        DISPLAY_PURPLE, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_pk_wait(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_PK),
                i18n_text(I18N_WAITING));
    display_fill_circle(120, 91, 30, DISPLAY_PINK);
    display_circle(120, 91, 30, DISPLAY_NAVY);
    display_text_center(120, 85, "...", DISPLAY_WHITE, 2);
    display_text_center(120, 137,
                        i18n_text(I18N_SOCIAL_PK_WAIT),
                        DISPLAY_NAVY, 1);
    if (model->peer != NULL) {
        draw_card_summary(model->peer, 159, false, model->now_ms);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_peer_pk_pet(const social_ui_model_t *model, int x,
                             int baseline, uint8_t height_percent)
{
    ui_view_t peer_view;
    pet_state_t preview;
    if (!build_peer_view(model, &peer_view, &preview)) {
        return;
    }
    weapon_state_t peer_weapons = {0};
    uint8_t weapon = PET_WEAPON_NONE;
    if (model->pk != NULL) {
        pet_pk_player_t local_player =
            (pet_pk_player_t)model->pk->local_player;
        pet_pk_player_t remote_player =
            pet_pk_other_player(local_player);
        if (remote_player < PET_PK_PLAYER_COUNT) {
            weapon = model->pk->players[remote_player].weapon_kind;
        }
    }
    if (weapon > PET_WEAPON_NONE && weapon < PET_WEAPON_COUNT) {
        peer_weapons.owned_mask = (uint8_t)(1u << weapon);
        peer_weapons.equipped = weapon;
        peer_weapons.durability[weapon] = 1;
        peer_view.weapons = &peer_weapons;
    }
    ui_draw_pet_motion(&peer_view, x, baseline, 0, 0, height_percent);
}

static const char *pk_action_name(uint8_t action)
{
    static const i18n_key_t keys[PET_PK_ACTION_COUNT] = {
        I18N_SOCIAL_PK_ATTACK,
        I18N_SOCIAL_PK_GUARD,
        I18N_SOCIAL_PK_CHARGE,
    };
    return action < PET_PK_ACTION_COUNT
               ? i18n_text(keys[action]) : i18n_text(I18N_UNKNOWN);
}

static void draw_pk_health_bar(int x, int y, int width, uint8_t hp,
                               bool right_aligned)
{
    display_round_rect(x, y, width, 10, 3, DISPLAY_NAVY);
    display_fill_rect(x + 2, y + 2, width - 4, 6, DISPLAY_WHITE);
    int segment_width = (width - 7) / PET_PK_SHOTS_TO_WIN;
    uint16_t color = hp > 1 ? DISPLAY_GREEN :
                     hp == 1 ? DISPLAY_YELLOW : DISPLAY_CORAL;
    for (uint8_t i = 0; i < PET_PK_SHOTS_TO_WIN; ++i) {
        if (i >= hp) {
            break;
        }
        int segment_x = right_aligned
                            ? x + width - 3 -
                                  (int)(i + 1u) * segment_width
                            : x + 3 + (int)i * segment_width;
        display_fill_rect(segment_x, y + 3, segment_width - 1, 4, color);
    }
}

static uint8_t pk_displayed_wins(const social_ui_model_t *model,
                                 pet_pk_player_t player,
                                 uint32_t animation_elapsed,
                                 bool animating)
{
    uint8_t wins = model->pk->wins[player];
    if (animating && animation_elapsed < SOCIAL_PK_IMPACT_MS &&
        model->pk->last_round.winner == player && wins > 0) {
        --wins;
    }
    return wins;
}

static void draw_pk_battle(const social_ui_model_t *model)
{
    const pet_pk_match_t *match = model->pk;
    if (match == NULL) {
        display_clear(k_background);
        draw_header(i18n_text(I18N_SOCIAL_PK), NULL);
        display_text_center(120, 108, i18n_text(I18N_WAITING),
                            DISPLAY_NAVY, 1);
        draw_footer(APP_COMPACT_INPUT);
        return;
    }
    /* Protocol sides are absolute; UI always draws the local pet on the left. */
    pet_pk_player_t local_player = (pet_pk_player_t)match->local_player;
    pet_pk_player_t remote_player =
        pet_pk_other_player(local_player);
    if (remote_player == PET_PK_PLAYER_NONE) {
        remote_player = PET_PK_PLAYER_HOST;
    }

    display_clear(DISPLAY_RGB565(222, 246, 255));
    uint32_t animation_elapsed =
        model->pk_animation_started_ms != 0
            ? model->now_ms - model->pk_animation_started_ms : UINT32_MAX;
    bool animating =
        match->last_round.shot > 0 &&
        model->pk_animation_started_ms != 0 &&
        animation_elapsed < SOCIAL_PK_ANIMATION_MS;
    char status[24];
    uint8_t display_shot = animating
                               ? match->last_round.shot :
                           match->shot < PET_PK_MAX_SHOTS
                               ? match->shot + 1u : PET_PK_MAX_SHOTS;
    snprintf(status, sizeof(status), "%s %u/%u",
             i18n_text(I18N_SOCIAL_PK_ROUND), display_shot,
             PET_PK_MAX_SHOTS);
    draw_header(i18n_text(I18N_SOCIAL_PK), status);
    display_fill_rect(0, 29, DISPLAY_WIDTH, 111,
                      DISPLAY_RGB565(171, 231, 255));
    display_fill_circle(212, 51, 16, DISPLAY_YELLOW);
    display_fill_rect(0, 132, DISPLAY_WIDTH, 8, DISPLAY_GREEN);
    display_fill_rect(0, 140, DISPLAY_WIDTH, 84, DISPLAY_LIGHT_GRAY);

    uint8_t displayed_local_wins =
        pk_displayed_wins(model, local_player,
                          animation_elapsed, animating);
    uint8_t displayed_remote_wins =
        pk_displayed_wins(model, remote_player,
                          animation_elapsed, animating);
    uint8_t local_hp =
        (uint8_t)(PET_PK_SHOTS_TO_WIN - displayed_remote_wins);
    uint8_t remote_hp =
        (uint8_t)(PET_PK_SHOTS_TO_WIN - displayed_local_wins);

    display_text(13, 32, "HP", DISPLAY_NAVY, 1);
    display_text_right(227, 32, "HP", DISPLAY_NAVY, 1);
    draw_pk_health_bar(12, 39, 92, local_hp, false);
    draw_pk_health_bar(136, 39, 92, remote_hp, true);

    int local_x = 62;
    int peer_x = 178;
    int local_y = 133;
    int peer_y = 133;
    uint8_t winner = match->last_round.winner;
    uint8_t local_action = match->last_round.action[local_player];
    uint8_t remote_action = match->last_round.action[remote_player];
    bool both_attack =
        local_action == PET_PK_ACTION_ATTACK &&
        remote_action == PET_PK_ACTION_ATTACK;
    bool both_charge =
        local_action == PET_PK_ACTION_CHARGE &&
        remote_action == PET_PK_ACTION_CHARGE;
    bool both_guard =
        local_action == PET_PK_ACTION_GUARD &&
        remote_action == PET_PK_ACTION_GUARD;
    uint8_t winner_action =
        winner < PET_PK_PLAYER_COUNT
            ? match->last_round.action[winner] : PET_PK_ACTION_ATTACK;
    int reach = both_attack
                    ? 18 :
                winner_action == PET_PK_ACTION_ATTACK
                    ? 34 : winner_action == PET_PK_ACTION_CHARGE ? 22 : 14;
    int lunge = 0;
    int shake = 0;
    if (animating) {
        if (animation_elapsed >= 260u &&
            animation_elapsed < SOCIAL_PK_IMPACT_MS) {
            lunge = 8 + reach *
                            (int)(animation_elapsed - 260u) /
                            (int)(SOCIAL_PK_IMPACT_MS - 260u);
        } else if (animation_elapsed >= SOCIAL_PK_IMPACT_MS &&
                   animation_elapsed < 1050u) {
            lunge = 8 + reach;
        } else if (animation_elapsed >= 1050u) {
            lunge = (8 + reach) *
                    (int)(SOCIAL_PK_ANIMATION_MS - animation_elapsed) /
                    (int)(SOCIAL_PK_ANIMATION_MS - 1050u);
        }
        if (animation_elapsed >= SOCIAL_PK_IMPACT_MS &&
            animation_elapsed < 1100u) {
            shake = ((animation_elapsed / 24u) & 1u) != 0 ? 4 : -4;
        }
        if (both_attack) {
            local_x += lunge;
            peer_x -= lunge;
            if (animation_elapsed >= SOCIAL_PK_IMPACT_MS) {
                int recoil =
                    (int)(animation_elapsed - SOCIAL_PK_IMPACT_MS) / 6;
                if (recoil > 12) {
                    recoil = 12;
                }
                local_x -= recoil;
                peer_x += recoil;
                if (winner == local_player) {
                    peer_x += shake;
                } else if (winner == remote_player) {
                    local_x += shake;
                }
            }
        } else if (both_charge || both_guard) {
            /* Status moves stay in place and build their effect on both sides. */
        } else if (winner == local_player) {
            local_x += lunge;
            if (animation_elapsed >= SOCIAL_PK_IMPACT_MS) {
                peer_x += shake;
            }
        } else if (winner == remote_player) {
            peer_x -= lunge;
            if (animation_elapsed >= SOCIAL_PK_IMPACT_MS) {
                local_x += shake;
            }
        } else {
            local_x += lunge / 2;
            peer_x -= lunge / 2;
        }
    }
    if (model->base != NULL && model->base->pet != NULL) {
        ui_draw_pet_motion(model->base, local_x, local_y, 0, 0, 78);
    }
    draw_peer_pk_pet(model, peer_x, peer_y, 78);

    if (animating) {
        display_text_center(60, 57,
                            pk_action_name(local_action),
                            DISPLAY_NAVY, 1);
        display_text_center(180, 57,
                            pk_action_name(remote_action),
                            DISPLAY_NAVY, 1);
        if (both_charge) {
            int pulse = 20 + (int)((animation_elapsed / 70u) % 11u);
            for (int side = 0; side < 2; ++side) {
                int center_x = side == 0 ? local_x : peer_x;
                display_circle(center_x, 91, pulse, DISPLAY_PURPLE);
                display_circle(center_x, 91, pulse - 6, DISPLAY_MINT);
                for (int i = 0; i < 5; ++i) {
                    float angle = (float)i * 1.256637f +
                                  (float)animation_elapsed / 150.0f;
                    display_fill_circle(
                        center_x + (int)(cosf(angle) * 29.0f),
                        91 + (int)(sinf(angle) * 20.0f),
                        i & 1 ? 2 : 3, DISPLAY_PURPLE);
                }
            }
        } else if (both_guard) {
            display_circle(local_x, 91, 28, DISPLAY_BLUE);
            display_circle(local_x, 91, 23, DISPLAY_MINT);
            display_circle(peer_x, 91, 28, DISPLAY_BLUE);
            display_circle(peer_x, 91, 23, DISPLAY_MINT);
        }
        if (both_attack &&
            animation_elapsed >= SOCIAL_PK_IMPACT_MS - 60u &&
            animation_elapsed < SOCIAL_PK_IMPACT_MS + 360u) {
            uint32_t impact_elapsed =
                animation_elapsed - (SOCIAL_PK_IMPACT_MS - 60u);
            int shockwave = (int)(impact_elapsed / 5u);
            if (shockwave > 44) {
                shockwave = 44;
            }
            uint16_t burst_color =
                ((impact_elapsed / 45u) & 1u) != 0
                    ? DISPLAY_CORAL : DISPLAY_YELLOW;
            for (int i = 0; i < 12; ++i) {
                float angle = (float)i * 0.523599f;
                int inner = 18 + shockwave / 2;
                int outer = 30 + shockwave;
                display_line(
                    120 + (int)(cosf(angle) * (float)inner),
                    91 + (int)(sinf(angle) * (float)inner),
                    120 + (int)(cosf(angle) * (float)outer),
                    91 + (int)(sinf(angle) * (float)outer),
                    i & 1 ? DISPLAY_WHITE : burst_color);
            }
            display_fill_circle(120, 91, shockwave / 3 + 5,
                                impact_elapsed < 120u
                                    ? DISPLAY_WHITE : DISPLAY_YELLOW);
            display_circle(120, 91, 19 + shockwave / 3,
                           burst_color);
            display_circle(120, 91, 25 + shockwave / 2,
                           DISPLAY_WHITE);
            if (impact_elapsed < 120u) {
                display_overlay_blend(DISPLAY_YELLOW, 66);
            } else if (impact_elapsed < 180u) {
                display_overlay_blend(DISPLAY_WHITE, 42);
            }
            if (impact_elapsed < 300u) {
                display_text_center(
                    120, 108,
                    i18n_text(I18N_SOCIAL_PK_CLASH),
                    DISPLAY_NAVY, 1);
            }
        }
        if (winner < PET_PK_PLAYER_COUNT &&
            animation_elapsed >= 330u &&
            animation_elapsed < 1080u) {
            int effect_x = both_attack
                               ? DISPLAY_WIDTH / 2
                               : winner == local_player ? peer_x : local_x;
            int effect_y = 91;
            if (winner_action == PET_PK_ACTION_ATTACK) {
                uint16_t color = ((animation_elapsed / 80u) & 1u) != 0
                                     ? DISPLAY_YELLOW : DISPLAY_CORAL;
                for (int i = 0; i < 8; ++i) {
                    float angle = (float)i * 0.785398f;
                    display_line(
                        effect_x, effect_y,
                        effect_x + (int)(cosf(angle) * 27.0f),
                        effect_y + (int)(sinf(angle) * 22.0f), color);
                }
            } else if (winner_action == PET_PK_ACTION_GUARD) {
                display_circle(
                    winner == local_player ? local_x : peer_x,
                    effect_y, 28, DISPLAY_BLUE);
                display_circle(
                    winner == local_player ? local_x : peer_x,
                    effect_y, 23, DISPLAY_MINT);
            } else {
                int aura_x =
                    winner == local_player ? local_x : peer_x;
                for (int i = 0; i < 6; ++i) {
                    float angle = (float)i * 1.047198f +
                                  (float)animation_elapsed / 180.0f;
                    display_fill_circle(
                        aura_x + (int)(cosf(angle) * 24.0f),
                        effect_y + (int)(sinf(angle) * 19.0f),
                        i % 2 == 0 ? 3 : 2, DISPLAY_PURPLE);
                }
            }
        }
        if (winner < PET_PK_PLAYER_COUNT &&
            animation_elapsed >= SOCIAL_PK_IMPACT_MS &&
            animation_elapsed < SOCIAL_PK_IMPACT_MS + 110u) {
            display_overlay_blend(DISPLAY_CORAL, 48);
        }
        if (winner < PET_PK_PLAYER_COUNT &&
            animation_elapsed >= SOCIAL_PK_IMPACT_MS + 80u &&
            animation_elapsed < 1120u) {
            int loser_x = winner == local_player ? peer_x : local_x;
            display_text_center(loser_x, 74, "-1 HP",
                                DISPLAY_CORAL, 1);
        }
    }

    if (!animating && match->shot > 0) {
        char score[32];
        snprintf(score, sizeof(score), "%u : %u",
                 match->last_round.score[local_player],
                 match->last_round.score[remote_player]);
        display_text_center(120, 151, score, DISPLAY_NAVY, 1);
    } else if (!animating) {
        display_text_center(120, 151,
                            i18n_text(I18N_SOCIAL_PK_READY),
                            DISPLAY_NAVY, 1);
    }

    static const i18n_key_t actions[PET_PK_ACTION_COUNT] = {
        I18N_SOCIAL_PK_ATTACK,
        I18N_SOCIAL_PK_GUARD,
        I18N_SOCIAL_PK_CHARGE,
    };
    if (!animating && !match->complete) {
        for (uint8_t i = 0; i < PET_PK_ACTION_COUNT; ++i) {
            int x = 36 + i * 60;
            bool selected = i == model->pk_selection;
            uint16_t fill = selected ? DISPLAY_YELLOW : DISPLAY_WHITE;
            if (model->pk_command_ready &&
                model->pk_selection == i) {
                fill = DISPLAY_MINT;
            }
            display_fill_rect(x, 171, 48, 26, fill);
            display_rect(x, 171, 48, 26, DISPLAY_NAVY);
            display_text_center(x + 24, 181, i18n_text(actions[i]),
                                DISPLAY_NAVY, 1);
        }
    }

    if (match->complete && !animating) {
        pet_pk_player_t winner = pet_pk_match_winner(match);
        const char *result =
            winner == PET_PK_PLAYER_NONE
                ? i18n_text(I18N_SOCIAL_PK_DRAW) :
            winner == match->local_player
                ? i18n_text(I18N_SOCIAL_PK_WIN)
                : i18n_text(I18N_SOCIAL_PK_LOSE);
        display_fill_rect(35, 78, 170, 55, DISPLAY_NAVY);
        display_text_center(120, 88, result, DISPLAY_YELLOW, 1);
        char wins[24];
        snprintf(wins, sizeof(wins), "%u - %u",
                 match->wins[local_player],
                 match->wins[remote_player]);
        display_text_center(120, 104, wins, DISPLAY_WHITE, 1);
        display_text_center(120, 118,
                            i18n_text(I18N_SOCIAL_PK_CONTINUE),
                            DISPLAY_GREEN, 1);
    } else if (animating) {
        display_text_center(
            120, 207,
            both_charge
                ? i18n_text(I18N_SOCIAL_PK_CHARGE) :
            both_guard
                ? i18n_text(I18N_SOCIAL_PK_GUARD) :
            winner == PET_PK_PLAYER_NONE || both_attack
                ? i18n_text(I18N_SOCIAL_PK_CLASH)
                : i18n_text(I18N_HIT),
            winner == PET_PK_PLAYER_NONE ? DISPLAY_PURPLE : DISPLAY_CORAL,
            1);
    } else if (model->pk_command_ready || model->pk_waiting_remote) {
        display_text_center(120, 207,
                            i18n_text(I18N_SOCIAL_PK_WAIT),
                            DISPLAY_PURPLE, 1);
    } else {
        display_text_center(120, 207,
                            i18n_text(I18N_SOCIAL_PK_READY),
                            DISPLAY_NAVY, 1);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_coop_confirm(const social_ui_model_t *model)
{
    bool breakout = model->coop_game == SOCIAL_COOP_GAME_BREAKOUT;
    display_clear(k_background);
    draw_header(i18n_text(breakout ? I18N_SOCIAL_BREAKOUT
                                   : I18N_SOCIAL_COOP),
                i18n_text(I18N_SOCIAL_CONNECTED));
    draw_card_summary(model->peer, 43, true, model->now_ms);
    display_text_center(120, 104,
                        i18n_text(breakout ? I18N_BREAKOUT_INVITE
                                           : I18N_SOCIAL_COOP_INVITE),
                        DISPLAY_NAVY, 1);
    display_round_rect(42, 130, 66, 42, 5, DISPLAY_GREEN);
    display_round_rect(132, 130, 66, 42, 5, DISPLAY_CORAL);
    display_text_center(75, 145, APP_COMPACT_INPUT ? "OK YES" : "A OK",
                        DISPLAY_WHITE, 1);
    display_text_center(165, 145, APP_COMPACT_INPUT ? "HOLD NO" : "B NO",
                        DISPLAY_WHITE, 1);
    display_text_center(120, 188,
                        i18n_text(breakout ? I18N_SOCIAL_BREAKOUT
                                           : I18N_SOCIAL_COOP),
                        DISPLAY_PURPLE, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_coop_wait(const social_ui_model_t *model)
{
    bool breakout = model->coop_game == SOCIAL_COOP_GAME_BREAKOUT;
    display_clear(k_background);
    draw_header(i18n_text(breakout ? I18N_SOCIAL_BREAKOUT
                                   : I18N_SOCIAL_COOP),
                i18n_text(I18N_WAITING));
    display_fill_circle(120, 91, 30, DISPLAY_DARK_GREEN);
    display_circle(120, 91, 30, DISPLAY_NAVY);
    display_text_center(120, 85, "...", DISPLAY_WHITE, 2);
    display_text_center(120, 137,
                        i18n_text(I18N_SOCIAL_COOP_WAIT),
                        DISPLAY_NAVY, 1);
    if (model->peer != NULL) {
        draw_card_summary(model->peer, 159, false, model->now_ms);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_visit(const social_ui_model_t *model)
{
    char progress[24];
    ui_view_t room_view;
    pet_state_t room_pet;
    pet_wall_decor_state_t wall_decor;
    pet_floor_decor_state_t floor_decor;
    pet_bedding_state_t bedding;
    display_clear(k_background);
    if (prepare_peer_room(model, &room_view, &room_pet, &wall_decor,
                          &floor_decor, &bedding)) {
        ui_draw_room_shell(
            &room_view,
            model->peer != NULL &&
                (model->peer->room.flags &
                 SOCIAL_ROOM_FLAG_CABINET) != 0);
        ui_draw_room_wall_decor(
            &room_view,
            model->peer != NULL ? model->peer->room.wall_hanging : 0);
    }
    draw_header(i18n_text(I18N_SOCIAL_VISIT),
                i18n_text(I18N_SOCIAL_CONNECTED));
    snprintf(progress, sizeof(progress), "%u/5", model->visit_affection);
    display_text_center(120, 34, progress, DISPLAY_NAVY, 1);
    bool touch_active =
        animation_active(model->visit_touch_started_ms, model->now_ms,
                         SOCIAL_TOUCH_ANIMATION_MS);
    uint32_t touch_elapsed =
        touch_active ? model->now_ms - model->visit_touch_started_ms : 0;
    bool touch_local = touch_active && model->visit_touch_local;
    bool touch_peer = touch_active && !model->visit_touch_local;
    uint32_t idle_elapsed = 0;
    bool interacting =
        !touch_active &&
        idle_interaction_active(model->now_ms, &idle_elapsed);
    int local_x = 0;
    int local_y = 0;
    int peer_x = 0;
    int peer_y = 0;
    uint8_t local_height = 100;
    uint8_t peer_height = 100;
    if (interacting) {
        int lean =
            2 + (int)(sinf((float)idle_elapsed / 150.0f) * 2.0f);
        int hop =
            (int)(fabsf(sinf((float)idle_elapsed / 135.0f)) * 3.0f);
        local_x = lean;
        peer_x = -lean;
        local_y = -hop;
        peer_y = -hop;
    } else if (touch_peer) {
        local_x = 2;
        peer_x = -4 + (int)(sinf((float)touch_elapsed / 28.0f) * 3.0f);
        peer_y = -5 - (int)(fabsf(
            sinf((float)touch_elapsed / 70.0f)) * 3.0f);
        peer_height = 94;
    } else if (touch_local) {
        peer_x = -2;
        local_x = 4 + (int)(sinf((float)touch_elapsed / 28.0f) * 3.0f);
        local_y = -5 - (int)(fabsf(
            sinf((float)touch_elapsed / 70.0f)) * 3.0f);
        local_height = 94;
    }
    if (model->base != NULL && model->base->pet != NULL) {
        ui_draw_pet_motion(model->base, 66, 157, local_x, local_y,
                           local_height);
    }
    draw_peer_pet(model, 176 + peer_x, 157 + peer_y, peer_height);
    if (interacting) {
        draw_heart_burst(121, 113, idle_elapsed,
                         SOCIAL_IDLE_INTERACTION_MS);
    } else if (touch_active) {
        draw_heart_burst(touch_local ? 77 : 165, 108, touch_elapsed,
                         SOCIAL_TOUCH_ANIMATION_MS);
        draw_petting_hand(touch_local ? 66 + local_x : 176 + peer_x,
                          touch_local ? 101 + local_y : 101 + peer_y,
                          model->now_ms);
    }
    for (uint8_t i = 0; i < 5; ++i) {
        int x = 72 + i * 24;
        uint16_t color = i < model->visit_affection
                             ? DISPLAY_PINK : DISPLAY_LIGHT_GRAY;
        display_fill_circle(x - 3, 177, 3, color);
        display_fill_circle(x + 3, 177, 3, color);
        display_fill_rect(x - 6, 179, 13, 3, color);
        display_line(x - 6, 181, x, 188, color);
        display_line(x + 6, 181, x, 188, color);
    }
    display_text_center(120, 199,
                        i18n_text(I18N_SOCIAL_VISIT_PROMPT),
                        DISPLAY_NAVY, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_farm_direction(const social_ui_model_t *model)
{
    static const i18n_key_t options[] = {
        I18N_SOCIAL_HELP_PEER, I18N_SOCIAL_HELP_ME, I18N_BACK,
    };
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL_FARM_DIRECTION), NULL);
    display_text_center(120, 47, i18n_text(I18N_SOCIAL_FARM_HELP),
                        DISPLAY_PURPLE, 1);
    for (uint8_t i = 0; i < sizeof(options) / sizeof(options[0]); ++i) {
        int y = 73 + i * 42;
        bool selected = i == model->selection;
        display_fill_rect(18, y, 204, 31,
                          selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_rect(18, y, 204, 31,
                     selected ? DISPLAY_NAVY : DISPLAY_GRAY);
        display_text_center(120, y + 9, i18n_text(options[i]),
                            DISPLAY_NAVY, 1);
    }
    draw_footer(APP_COMPACT_INPUT);
}

static uint16_t crop_color(uint8_t crop)
{
    static const uint16_t colors[] = {
        DISPLAY_LIGHT_GRAY, DISPLAY_GREEN, DISPLAY_PINK, DISPLAY_CORAL,
        DISPLAY_YELLOW, DISPLAY_ORANGE, DISPLAY_ORANGE, DISPLAY_MINT,
        DISPLAY_GREEN, DISPLAY_CREAM, DISPLAY_BROWN, DISPLAY_YELLOW,
        DISPLAY_BROWN, DISPLAY_PURPLE, DISPLAY_GREEN, DISPLAY_YELLOW,
    };
    return crop < sizeof(colors) / sizeof(colors[0])
               ? colors[crop] : DISPLAY_PURPLE;
}

static const char *farm_action_label(uint8_t action)
{
    if (action == SOCIAL_FARM_ACTION_WATER) {
        return i18n_text(I18N_FARM_WATER);
    }
    if (action == SOCIAL_FARM_ACTION_CLEAR_WEEDS) {
        return i18n_text(I18N_FARM_WEEDS);
    }
    if (action == SOCIAL_FARM_ACTION_CLEAR_PESTS) {
        return i18n_text(I18N_FARM_PESTS);
    }
    return "--";
}

static void draw_farm_grid(const social_ui_model_t *model, bool selectable,
                           const char *title, const char *status)
{
    display_clear(k_background);
    draw_header(title, status);
    if (model->farm == NULL) {
        display_text_center(120, 108, i18n_text(I18N_WAITING),
                            DISPLAY_NAVY, 1);
        draw_footer(APP_COMPACT_INPUT);
        return;
    }
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        int x = 18 + (i % 4) * 53;
        int y = 48 + (i / 4) * 69;
        const social_farm_plot_t *plot = &model->farm->plots[i];
        bool selected = selectable && i == model->farm_index;
        display_round_rect(x, y, 45, 51, 5,
                           crop_color(plot->crop));
        display_rect(x, y, 45, 51,
                     selected ? DISPLAY_YELLOW : DISPLAY_NAVY);
        if (selected) {
            display_rect(x - 2, y - 2, 49, 55, DISPLAY_CORAL);
        }
        char number[4];
        snprintf(number, sizeof(number), "%u", i + 1u);
        display_text(x + 4, y + 4, number, DISPLAY_NAVY, 1);
        const char *action = farm_action_label(plot->action);
        display_text_center(x + 22, y + 31, action, DISPLAY_WHITE, 1);
    }
    display_text_center(
        120, 192,
        selectable ? i18n_text(I18N_SOCIAL_FARM_SELECT)
                   : i18n_text(I18N_SOCIAL_FARM_WAIT),
        DISPLAY_NAVY, 1);
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_friends(const social_ui_model_t *model)
{
    display_clear(k_background);
    char count[20];
    snprintf(count, sizeof(count), "%u/%u",
             model->friends != NULL ? model->friends->friend_count : 0,
             SOCIAL_MAX_FRIENDS);
    draw_header(i18n_text(I18N_SOCIAL_FRIENDS), count);
    if (model->friends == NULL || model->friends->friend_count == 0) {
        display_text_center(120, 108, i18n_text(I18N_SOCIAL_EMPTY),
                            DISPLAY_NAVY, 1);
    } else {
        uint8_t first = model->friend_index >= 4
                            ? (uint8_t)(model->friend_index - 3) : 0;
        for (uint8_t row = 0; row < 4 && first + row <
                 model->friends->friend_count; ++row) {
            uint8_t index = (uint8_t)(first + row);
            const social_friend_t *friend = &model->friends->friends[index];
            int y = 35 + row * 40;
            bool selected = index == model->friend_index;
            if (selected) {
                display_fill_rect(9, y - 3, 222, 34, DISPLAY_YELLOW);
                display_rect(9, y - 3, 222, 34, DISPLAY_NAVY);
            } else {
                display_round_rect(9, y - 3, 222, 34, 4, DISPLAY_WHITE);
            }
            char id[8];
            social_format_device_id(friend->peer_device_id, id, sizeof(id));
            char line[48];
            snprintf(line, sizeof(line), "%s  %s  %s",
                     platform_name(friend->platform), id,
                     stage_name(friend->stage));
            display_text(16, y + 3, line, DISPLAY_NAVY, 1);
            snprintf(line, sizeof(line), "%s %u   %s %u",
                     i18n_text(I18N_SOCIAL_INTERACTIONS),
                     friend->meet_count,
                     i18n_text(I18N_SOCIAL_FARM_HELP),
                     friend->farm_help_count);
            display_text(16, y + 17, line, DISPLAY_PURPLE, 1);
        }
    }
    draw_footer(APP_COMPACT_INPUT);
}

static void draw_result(const social_ui_model_t *model)
{
    display_clear(k_background);
    draw_header(i18n_text(I18N_SOCIAL), NULL);
    display_fill_circle(120, 90, 34, DISPLAY_MINT);
    display_circle(120, 90, 34, DISPLAY_NAVY);
    display_text_center(120, 84, "OK", DISPLAY_NAVY, 2);
    display_text_center(120, 143,
                        model->notice != NULL ? model->notice :
                        i18n_text(I18N_SOCIAL_VISIT_DONE),
                        DISPLAY_NAVY, 1);
    draw_footer(APP_COMPACT_INPUT);
}

void social_ui_draw(const social_ui_model_t *model)
{
    if (model == NULL) {
        return;
    }
    switch (model->page) {
    case SOCIAL_UI_MENU:
        draw_menu(model);
        break;
    case SOCIAL_UI_HOST_WAIT:
        draw_host_wait(model);
        break;
    case SOCIAL_UI_SCAN:
        draw_scan(model);
        break;
    case SOCIAL_UI_HOST_CONFIRM:
        draw_host_confirm(model);
        break;
    case SOCIAL_UI_GUEST_WAIT:
        draw_guest_wait(model);
        break;
    case SOCIAL_UI_TRAVEL_TO_PEER:
        draw_travel_to_peer(model);
        break;
    case SOCIAL_UI_ROOM:
        draw_room(model);
        break;
    case SOCIAL_UI_VISIT:
        draw_visit(model);
        break;
    case SOCIAL_UI_PK_CONFIRM:
        draw_pk_confirm(model);
        break;
    case SOCIAL_UI_PK_WAIT:
        draw_pk_wait(model);
        break;
    case SOCIAL_UI_PK_BATTLE:
        draw_pk_battle(model);
        break;
    case SOCIAL_UI_COOP_CONFIRM:
        draw_coop_confirm(model);
        break;
    case SOCIAL_UI_COOP_WAIT:
        draw_coop_wait(model);
        break;
    case SOCIAL_UI_FARM_DIRECTION:
        draw_farm_direction(model);
        break;
    case SOCIAL_UI_FARM_HOST_WAIT:
        draw_farm_grid(model, false, i18n_text(I18N_SOCIAL_FARM_HELP),
                       i18n_text(I18N_SOCIAL_FARM_WAIT));
        break;
    case SOCIAL_UI_FARM_SELECT:
        draw_farm_grid(model, true, i18n_text(I18N_SOCIAL_FARM_HELP),
                       i18n_text(I18N_SOCIAL_FARM_SELECT));
        break;
    case SOCIAL_UI_FRIENDS:
        draw_friends(model);
        break;
    case SOCIAL_UI_RESULT:
        draw_result(model);
        break;
    default:
        draw_menu(model);
        break;
    }
}
