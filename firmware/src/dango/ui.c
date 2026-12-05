#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "esp_log.h"
#include "i18n.h"
#include "input.h"
#include "pet_ai.h"
#include "personality.h"
#include "profile.h"
#include "sprites.h"
#include "time_service.h"
#include "travel_shop.h"
#include "weather_ui.h"
#include "weapon.h"
#include "world_event.h"

static const uint16_t s_dock_colors[UI_ACTION_COUNT] = {
    [UI_ACTION_FEED] = DISPLAY_ORANGE,
    [UI_ACTION_CLEAN] = DISPLAY_PINK,
    [UI_ACTION_PLAY] = DISPLAY_GREEN,
    [UI_ACTION_FARM] = DISPLAY_BLUE,
    [UI_ACTION_STATUS] = DISPLAY_YELLOW,
    [UI_ACTION_SHOP] = DISPLAY_ORANGE,
#if APP_BOARD_DANGO_BOY
    [UI_ACTION_PETS] = DISPLAY_PURPLE,
#else
    [UI_ACTION_ARMORY] = DISPLAY_PURPLE,
#endif
#if APP_COMPACT_INPUT
    [UI_ACTION_INTERACT] = DISPLAY_PINK,
#endif
    [UI_ACTION_SOCIAL] = DISPLAY_CORAL,
    [UI_ACTION_TRAVEL] = DISPLAY_SKY,
    [UI_ACTION_SLEEP] = DISPLAY_MINT,
};

typedef struct {
    const pet_state_t *pet;
    bool initialized;
    bool asleep;
    bool transition_active;
    bool entering_bed;
    uint32_t transition_started_ms;
} home_bed_animation_t;

static home_bed_animation_t s_home_bed_animation;

void ui_reset_home_animation(void)
{
    s_home_bed_animation = (home_bed_animation_t){0};
}

void ui_draw_focus_frame(int x, int y, int width, int height,
                         uint32_t now_ms)
{
    uint16_t accent = (now_ms / 260u) % 2u == 0
                          ? DISPLAY_YELLOW : DISPLAY_ORANGE;
    display_rect(x - 2, y - 2, width + 4, height + 4, accent);
    display_rect(x - 1, y - 1, width + 2, height + 2, DISPLAY_NAVY);
    int center_x = x + width / 2;
    int arrow_y = y + height + 1;
    display_line(center_x - 5, arrow_y, center_x, arrow_y + 2, accent);
    display_line(center_x, arrow_y + 2, center_x + 5, arrow_y, accent);
}

const char *ui_travel_region_name(uint8_t destination);

static uint16_t weapon_glow_color(pet_weapon_t weapon)
{
    static const uint16_t colors[PET_WEAPON_COUNT] = {
        DISPLAY_WHITE, DISPLAY_SKY, DISPLAY_YELLOW,
        DISPLAY_PINK, DISPLAY_MINT,
    };
    return weapon < PET_WEAPON_COUNT ? colors[weapon] : DISPLAY_WHITE;
}

void ui_draw_weapon_glow(int x, int y, pet_weapon_t weapon, uint32_t now_ms)
{
    uint16_t color = weapon_glow_color(weapon);
    int phase = (int)((now_ms / 80u) % 12u);
    for (int i = 0; i < 6; ++i) {
        int offset = (phase + i * 2) % 12;
        int px = x + (i % 3 - 1) * 16 + (offset - 6) / 3;
        int py = y + (i / 3 * 18 - 9) + (offset % 3);
        display_fill_circle(px, py, offset % 4 == 0 ? 2 : 1, color);
    }
    display_circle(x, y, 17 + (phase % 3), color);
}

void ui_draw_weapon_icon(pet_weapon_t weapon, int x, int y)
{
    switch (weapon) {
    case PET_WEAPON_BUBBLE_WAND:
        display_line(x - 8, y + 10, x + 3, y - 7, DISPLAY_ORANGE);
        display_circle(x + 7, y - 9, 5, DISPLAY_SKY);
        display_fill_circle(x + 5, y - 11, 1, DISPLAY_WHITE);
        display_fill_rect(x - 4, y + 7, 5, 2, DISPLAY_PINK);
        break;
    case PET_WEAPON_STAR_HAMMER:
        display_line(x - 7, y + 11, x + 4, y - 7, DISPLAY_BROWN);
        display_fill_rect(x + 1, y - 10, 12, 8, DISPLAY_YELLOW);
        display_fill_circle(x + 12, y - 6, 3, DISPLAY_ORANGE);
        display_fill_circle(x + 3, y - 6, 3, DISPLAY_ORANGE);
        break;
    case PET_WEAPON_RAINBOW_BLADE:
        display_line(x - 8, y + 10, x + 8, y - 10, DISPLAY_CORAL);
        display_line(x - 5, y + 10, x + 10, y - 8, DISPLAY_YELLOW);
        display_line(x - 9, y + 7, x + 7, y - 13, DISPLAY_SKY);
        display_line(x - 11, y + 5, x - 3, y + 12, DISPLAY_PURPLE);
        break;
    case PET_WEAPON_ANCIENT_FANG:
        display_line(x - 7, y - 10, x + 7, y - 10, DISPLAY_CREAM);
        display_line(x - 7, y - 10, x + 1, y + 12, DISPLAY_WHITE);
        display_line(x + 1, y + 12, x + 7, y - 10, DISPLAY_GRAY);
        display_line(x - 3, y - 6, x + 2, y + 4, DISPLAY_YELLOW);
        break;
    default:
        break;
    }
}

void ui_draw_battery(int x, int y, uint8_t percent, bool charging)
{
    display_rect(x, y, 25, 12, DISPLAY_WHITE);
    display_fill_rect(x + 25, y + 3, 3, 6, DISPLAY_WHITE);
    int fill = percent * 21 / 100;
    uint16_t color = percent > 40 ? DISPLAY_GREEN : percent > 15 ? DISPLAY_YELLOW : DISPLAY_CORAL;
    display_fill_rect(x + 2, y + 2, fill, 8, color);
    if (charging) {
        /* Overlay a small bolt while CHRG reports an active charge. */
        display_fill_rect(x + 13, y + 2, 2, 4, DISPLAY_WHITE);
        display_fill_rect(x + 11, y + 5, 4, 2, DISPLAY_WHITE);
        display_fill_rect(x + 12, y + 7, 2, 3, DISPLAY_WHITE);
    }
}

static void draw_wifi_arc(int center_x, int center_y, int radius_x,
                          int radius_y, uint16_t color)
{
    enum { ARC_STEPS = 16 };
    const float pi = 3.14159265f;
    int previous_x = center_x;
    int previous_y = center_y - radius_y;
    for (int step = 1; step <= ARC_STEPS; ++step) {
        float angle = (-145.0f + 110.0f * step / ARC_STEPS) * pi / 180.0f;
        int x = center_x + (int)lroundf(radius_x * cosf(angle));
        int y = center_y + (int)lroundf(radius_y * sinf(angle));
        display_line(previous_x, previous_y, x, y, color);
        previous_x = x;
        previous_y = y;
    }
}

void ui_draw_wifi_status(int x, int y, uint8_t state, uint32_t now_ms)
{
    uint16_t color = state == TIME_SERVICE_SYNCED ? DISPLAY_GREEN :
                     state == TIME_SERVICE_SOCIAL ? DISPLAY_MINT :
                     state == TIME_SERVICE_CONNECTING ? DISPLAY_YELLOW :
                     state == TIME_SERVICE_PORTAL ? DISPLAY_SKY : DISPLAY_GRAY;
    if (state == TIME_SERVICE_CONNECTING &&
        (now_ms / 350u) % 2u != 0) {
        color = DISPLAY_ORANGE;
    }

    int center_x = x + 11;
    int center_y = y + 8;
    draw_wifi_arc(center_x, center_y, 12, 8, color);
    draw_wifi_arc(center_x, center_y, 7, 5, color);
    display_fill_circle(center_x, y + 10, 2, color);
    if (state == TIME_SERVICE_OFFLINE) {
        display_line(x, y, x + 21, y + 12, DISPLAY_CORAL);
    }
}

void ui_draw_heart(int x, int y, uint16_t color)
{
    display_fill_circle(x - 4, y, 4, color);
    display_fill_circle(x + 4, y, 4, color);
    display_line(x - 8, y + 1, x, y + 9, color);
    display_line(x + 8, y + 1, x, y + 9, color);
}

static void draw_bolt(int x, int y, uint16_t color)
{
    display_line(x + 4, y - 7, x - 4, y + 1, color);
    display_line(x - 4, y + 1, x + 2, y + 1, color);
    display_line(x + 2, y + 1, x - 2, y + 8, color);
}

static void draw_bubble(int x, int y, uint16_t color)
{
    display_circle(x, y, 6, color);
    display_fill_circle(x - 3, y - 3, 1, DISPLAY_WHITE);
    display_fill_circle(x + 7, y + 7, 2, color);
    display_fill_circle(x - 8, y + 5, 1, color);
}

static void draw_apple(int x, int y, uint16_t color)
{
    display_fill_circle(x, y + 2, 7, color);
    display_fill_rect(x, y - 8, 3, 8, DISPLAY_DARK_GREEN);
    display_fill_rect(x + 3, y - 8, 6, 3, DISPLAY_GREEN);
}

static uint16_t blanket_display_color(pet_bedding_t color)
{
    switch (color) {
    case PET_BEDDING_MINT:
        return DISPLAY_MINT;
    case PET_BEDDING_LAVENDER:
        return DISPLAY_PURPLE;
    case PET_BEDDING_LEMON:
        return DISPLAY_YELLOW;
    case PET_BEDDING_SKY:
        return DISPLAY_SKY;
    case PET_BEDDING_CHERRY:
        return DISPLAY_CORAL;
    case PET_BEDDING_OCEAN:
        return DISPLAY_BLUE;
    case PET_BEDDING_FOREST:
        return DISPLAY_DARK_GREEN;
    case PET_BEDDING_GALAXY:
        return DISPLAY_NAVY;
    case PET_BEDDING_RAINBOW:
        return DISPLAY_YELLOW;
    default:
        return DISPLAY_CORAL;
    }
}

void ui_draw_blanket_swatch(int x, int y, int width, int height,
                            pet_bedding_t color)
{
    display_round_rect(x, y, width, height, 4,
                       blanket_display_color(color));
    display_fill_rect(x + 1, y + 1, width - 2, 2, DISPLAY_YELLOW);
    if (width >= 36) {
        display_fill_circle(x + width / 4, y + height / 2, 1, DISPLAY_WHITE);
        display_fill_circle(x + width / 2, y + height / 2 + 2, 1,
                            DISPLAY_WHITE);
        display_fill_circle(x + width * 3 / 4, y + height / 2 - 1, 1,
                            DISPLAY_WHITE);
    }
    if (color == PET_BEDDING_RAINBOW && width >= 17) {
        int stripe = width / 5;
        display_fill_rect(x + stripe, y + 4, stripe, height - 6,
                          DISPLAY_CORAL);
        display_fill_rect(x + stripe * 2, y + 4, stripe, height - 6,
                          DISPLAY_MINT);
        display_fill_rect(x + stripe * 3, y + 4, stripe, height - 6,
                          DISPLAY_SKY);
        display_fill_rect(x + stripe * 4, y + 4, stripe, height - 6,
                          DISPLAY_PINK);
    }
    display_fill_rect(x + 1, y + height - 2, width - 2, 2, DISPLAY_NAVY);
}

static void draw_action_icon(ui_action_t action, int x, int y, uint16_t color,
                             int icon_size)
{
    static const uint8_t sprite_index[UI_ACTION_COUNT] = {
        [UI_ACTION_FEED] = 0,
        [UI_ACTION_CLEAN] = 5,
        [UI_ACTION_PLAY] = 2,
        [UI_ACTION_FARM] = 0xFF,
        [UI_ACTION_STATUS] = 7,
        [UI_ACTION_SHOP] = 0xFF,
#if APP_BOARD_DANGO_BOY
        [UI_ACTION_PETS] = 0xFF,
#else
        [UI_ACTION_ARMORY] = 0xFF,
#endif
#if APP_COMPACT_INPUT
        [UI_ACTION_INTERACT] = 0xFF,
#endif
        [UI_ACTION_SOCIAL] = 0xFF,
        [UI_ACTION_TRAVEL] = 8,
        [UI_ACTION_SLEEP] = 6,
    };
    if (action < UI_ACTION_COUNT && sprite_index[action] != 0xFF) {
        uint8_t percent = (uint8_t)((icon_size * 100 + 16) / 32);
        int origin = icon_size / 2;
        display_sprite_sized(&g_sprites_action[sprite_index[action]],
                             x - origin, y - origin, percent, percent);
        return;
    }
    if (action == UI_ACTION_FARM) {
        display_fill_rect(x - 8, y + 5, 17, 4, DISPLAY_BROWN);
        display_line(x, y + 6, x, y - 7, DISPLAY_GREEN);
        display_fill_circle(x - 5, y - 4, 3, DISPLAY_GREEN);
        display_fill_circle(x + 5, y - 5, 3, DISPLAY_GREEN);
#if APP_BOARD_DANGO_BOY
    } else if (action == UI_ACTION_PETS) {
        display_fill_circle(x, y + 2, 5, color);
        display_fill_circle(x - 7, y - 5, 3, color);
        display_fill_circle(x - 2, y - 9, 3, color);
        display_fill_circle(x + 5, y - 8, 3, color);
        display_fill_circle(x + 9, y - 1, 3, color);
#else
    } else if (action == UI_ACTION_ARMORY) {
        display_line(x - 7, y + 8, x + 7, y - 8, color);
        display_line(x - 4, y + 9, x + 9, y - 6, DISPLAY_WHITE);
        display_fill_rect(x - 9, y + 6, 7, 3, color);
#endif
#if APP_COMPACT_INPUT
    } else if (action == UI_ACTION_INTERACT) {
        display_fill_circle(x - 4, y - 1, 3, DISPLAY_CORAL);
        display_fill_circle(x + 4, y - 1, 3, DISPLAY_CORAL);
        display_line(x - 7, y + 1, x, y + 8, DISPLAY_CORAL);
        display_line(x + 7, y + 1, x, y + 8, DISPLAY_CORAL);
#endif
    } else if (action == UI_ACTION_SOCIAL) {
        display_round_rect(x - 8, y - 7, 9, 8, 2, color);
        display_line(x - 5, y + 1, x - 3, y + 4, color);
        display_round_rect(x + 1, y - 3, 8, 8, 2, color);
        display_line(x + 4, y + 5, x + 6, y + 7, color);
        display_fill_circle(x - 5, y - 3, 1, color);
        display_fill_circle(x + 5, y + 1, 1, color);
    } else {
        display_fill_rect(x - 6, y - 2, 13, 9, color);
        display_circle(x, y - 3, 4, color);
        display_fill_circle(x - 5, y + 7, 2, color);
        display_fill_circle(x + 5, y + 7, 2, color);
    }
}

#define HOME_NOTICE_MAX 5u
#define HOME_NOTICE_INTERVAL_MS 3200u
#define HOME_NOTICE_BLINK_MS 450u
#define HOME_NOTICE_SPEAKER_X 14
#define HOME_NOTICE_TEXT_X 31
#define HOME_AGE_MAX_WIDTH 72
#define HOME_AGE_MIN_X 102
#define HOME_HEADER_RIGHT_X 207

typedef enum {
    HOME_NOTICE_TRAVEL = 0,
    HOME_NOTICE_FARM,
    HOME_NOTICE_HEALTH,
    HOME_NOTICE_WORK,
    HOME_NOTICE_DAILY,
} home_notice_kind_t;

static void add_home_notice(home_notice_kind_t *notices, uint8_t *count,
                            home_notice_kind_t kind)
{
    if (*count >= HOME_NOTICE_MAX) {
        return;
    }
    notices[(*count)++] = kind;
}

static uint16_t home_unread_travel_reports(const ui_view_t *view)
{
    uint16_t total = 0;
    for (uint8_t i = 0;
         view->roster_travel_reports != NULL && i < view->roster_count; ++i) {
        const travel_report_state_t *report =
            &view->roster_travel_reports[i];
        if (!travel_report_has_unread(report)) {
            continue;
        }
        total = total > UINT16_MAX - report->trips
                    ? UINT16_MAX : (uint16_t)(total + report->trips);
    }
    return total;
}

static uint8_t build_home_notices(const ui_view_t *view,
                                  home_notice_kind_t notices[HOME_NOTICE_MAX])
{
    uint8_t count = 0;
    const pet_state_t *pet = view->pet;

    if (pet_is_hospitalized(pet)) {
        add_home_notice(notices, &count, HOME_NOTICE_HEALTH);
    } else if (pet->disease_phase == PET_DISEASE_PHASE_REVIEW ||
               pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
        add_home_notice(notices, &count, HOME_NOTICE_HEALTH);
    } else if (pet->sick &&
               pet->disease_phase == PET_DISEASE_PHASE_ACTIVE) {
        add_home_notice(notices, &count, HOME_NOTICE_HEALTH);
    } else if (pet->sick &&
               pet->disease_phase == PET_DISEASE_PHASE_TREATING) {
        add_home_notice(notices, &count, HOME_NOTICE_HEALTH);
    } else if (pet->frailty_seconds > 0) {
        add_home_notice(notices, &count, HOME_NOTICE_HEALTH);
    }

    if (view->farm != NULL) {
        uint8_t care = 0;
        uint8_t ready = 0;
        uint8_t water = 0;
        for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
            const farm_plot_t *plot = &view->farm->plots[i];
            if (plot->crop == FARM_CROP_NONE) {
                continue;
            }
            if (plot->flags & (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) {
                ++care;
            }
            if (farm_plot_ready(plot)) {
                ++ready;
            }
            if ((plot->flags & FARM_PLOT_FLAG_WATERED) == 0) {
                ++water;
            }
        }
        if (care > 0) {
            add_home_notice(notices, &count, HOME_NOTICE_FARM);
        } else if (ready > 0) {
            add_home_notice(notices, &count, HOME_NOTICE_FARM);
        } else if (water > 0) {
            add_home_notice(notices, &count, HOME_NOTICE_FARM);
        }
    }

    uint16_t travel_reports = home_unread_travel_reports(view);
    if (travel_reports > 0) {
        add_home_notice(notices, &count, HOME_NOTICE_TRAVEL);
    }
    if (view->work != NULL &&
        view->work->status == WORK_STATUS_REPORT) {
        add_home_notice(notices, &count, HOME_NOTICE_WORK);
    }
    if (pet_profile_daily_ready(&pet->profile)) {
        add_home_notice(notices, &count, HOME_NOTICE_DAILY);
    }
    return count;
}

static i18n_key_t home_notice_label(home_notice_kind_t kind)
{
    switch (kind) {
    case HOME_NOTICE_TRAVEL:
        return I18N_HOME_NOTICE_TRAVEL;
    case HOME_NOTICE_FARM:
        return I18N_HOME_NOTICE_FARM;
    case HOME_NOTICE_HEALTH:
        return I18N_HOME_NOTICE_HEALTH;
    case HOME_NOTICE_WORK:
        return I18N_HOME_NOTICE_WORK;
    default:
        return I18N_HOME_NOTICE_DAILY;
    }
}

static void draw_home_notice_speaker(int x, int y, bool bright)
{
    uint16_t body = bright ? DISPLAY_CORAL : DISPLAY_PINK;
    uint16_t mouth = bright ? DISPLAY_YELLOW : DISPLAY_WHITE;
    uint16_t wave = bright ? DISPLAY_MINT : DISPLAY_YELLOW;
    display_round_rect(x - 7, y - 3, 5, 8, 2, body);
    display_fill_circle(x - 2, y, 3, body);
    display_fill_rect(x - 1, y - 4, 4, 9, body);
    display_round_rect(x + 2, y - 5, 5, 11, 2, mouth);
    display_line(x + 8, y - 4, x + 10, y - 2, wave);
    display_line(x + 8, y + 4, x + 10, y + 2, wave);
    display_line(x + 10, y - 6, x + 12, y - 3, wave);
    display_line(x + 10, y + 6, x + 12, y + 3, wave);
}

static void draw_home_header_status(const ui_view_t *view)
{
    home_notice_kind_t notices[HOME_NOTICE_MAX];
    uint8_t count = build_home_notices(view, notices);
    if (count == 0) {
        display_text(7, 6, i18n_text(I18N_TITLE), DISPLAY_YELLOW, 1);
        return;
    }

    uint8_t index = (uint8_t)((view->now_ms / HOME_NOTICE_INTERVAL_MS) % count);
    bool bright = (view->now_ms / HOME_NOTICE_BLINK_MS) % 2u == 0;
    uint16_t color = bright ? DISPLAY_YELLOW : DISPLAY_WHITE;
    draw_home_notice_speaker(HOME_NOTICE_SPEAKER_X, 13, bright);
    display_text(HOME_NOTICE_TEXT_X, 6,
                 i18n_text(home_notice_label(notices[index])), color, 1);
    if (bright) {
        display_fill_rect(7, 24, 58, 2, DISPLAY_CORAL);
    }
}

static const char *home_coin_text(uint16_t coins, char *text, size_t size)
{
    if (coins <= 999u) {
        snprintf(text, size, "%u", coins);
    } else {
        snprintf(text, size, "%uK", (coins + 500u) / 1000u);
    }
    return text;
}

static void draw_home_coins(const char *text, int x)
{
    display_fill_circle(x + 2, 13, 2, DISPLAY_YELLOW);
    display_text(x + 6, 6, text, DISPLAY_WHITE, 1);
}

static const char *home_shortcut_name(ui_home_shortcut_t shortcut)
{
    static const i18n_key_t keys[UI_HOME_SHORTCUT_COUNT] = {
        I18N_WORK_CENTER, I18N_PETS, I18N_DIVINATION, I18N_HIBERNATE,
    };
    return shortcut < UI_HOME_SHORTCUT_COUNT
               ? i18n_text(keys[shortcut]) : "";
}

static int home_action_icon_x(uint8_t index)
{
    int spacing = APP_COMPACT_INPUT ? 21 : 23;
    int start_x =
        (DISPLAY_WIDTH - (UI_ACTION_COUNT - 1) * spacing) / 2;
    return start_x + index * spacing;
}

#if !APP_COMPACT_INPUT
static void draw_home_shortcut_icon(ui_home_shortcut_t shortcut,
                                    int x, int y, uint16_t color)
{
    if (shortcut == UI_HOME_SHORTCUT_WORK_CENTER) {
        display_round_rect(x - 7, y - 4, 15, 11, 2, color);
        display_rect(x - 3, y - 8, 7, 4, color);
        display_line(x - 6, y + 1, x + 6, y + 1, color);
    } else if (shortcut == UI_HOME_SHORTCUT_PETS) {
        display_fill_circle(x, y + 2, 4, color);
        display_fill_circle(x - 6, y - 4, 2, color);
        display_fill_circle(x - 2, y - 7, 2, color);
        display_fill_circle(x + 4, y - 6, 2, color);
        display_fill_circle(x + 7, y - 1, 2, color);
    } else if (shortcut == UI_HOME_SHORTCUT_DIVINATION) {
        display_line(x, y - 8, x - 6, y + 5, color);
        display_line(x - 6, y + 5, x, y + 9, color);
        display_line(x, y + 9, x + 6, y + 5, color);
        display_line(x + 6, y + 5, x, y - 8, color);
        display_fill_circle(x, y, 2, color);
        display_fill_circle(x + 7, y - 8, 1, color);
    } else {
        display_fill_circle(x - 1, y, 6, color);
        display_line(x + 1, y - 7, x + 4, y - 10, color);
        display_line(x + 3, y - 10, x + 8, y - 10, color);
    }
}
#endif

#if !APP_COMPACT_INPUT
static void draw_home_shortcuts(const ui_view_t *view)
{
    static const uint16_t colors[UI_HOME_SHORTCUT_COUNT] = {
        DISPLAY_ORANGE, DISPLAY_SKY, DISPLAY_PINK, DISPLAY_PURPLE,
    };
    int center_y = 176;
    int shortcut_spacing = 20;
    int last_action_x = home_action_icon_x(UI_ACTION_COUNT - 1);
    int first_shortcut_x =
        last_action_x - (UI_HOME_SHORTCUT_COUNT - 1) * shortcut_spacing;
    for (uint8_t i = 0; i < UI_HOME_SHORTCUT_COUNT; ++i) {
        int center_x = first_shortcut_x + i * shortcut_spacing;
        bool selected = view->home_shortcut_focus &&
                        view->home_shortcut_index == i;
        if (selected) {
            ui_draw_focus_frame(center_x - 10, center_y - 10, 21, 21,
                             view->now_ms);
        }
        display_round_rect(center_x - 9, center_y - 9, 19, 19, 4,
                           selected ? DISPLAY_WHITE : colors[i]);
        draw_home_shortcut_icon((ui_home_shortcut_t)i, center_x, center_y,
                                selected ? colors[i] : DISPLAY_WHITE);
    }
}
#endif

static void draw_petting_hand(int x, int y, uint32_t now_ms)
{
    int sway = (int)(sinf((float)now_ms / 85.0f) * 8.0f);
    uint16_t skin = DISPLAY_RGB565(255, 211, 174);
    uint16_t sleeve = DISPLAY_RGB565(91, 170, 255);
    int hand_x = x + sway;
    display_fill_rect(hand_x - 9, y, 18, 10, skin);
    display_fill_rect(hand_x - 12, y + 7, 24, 7, skin);
    for (int i = 0; i < 4; ++i) {
        display_fill_rect(hand_x - 10 + i * 5, y - 5 + (i & 1),
                          3, 9, skin);
    }
    display_fill_rect(hand_x - 14, y + 14, 28, 7, sleeve);
    display_line(hand_x - 18, y + 1, hand_x - 23, y - 3,
                 DISPLAY_WHITE);
    display_line(hand_x + 18, y + 2, hand_x + 23, y - 2,
                 DISPLAY_YELLOW);
}

static void draw_home_petting_effect(const ui_view_t *view, int pet_x,
                                     int baseline, uint8_t height_percent)
{
    if (view->pet->stage == PET_STAGE_EGG) {
        return;
    }
    uint8_t path = view->pet->path <= PET_PATH_BATTLE
                       ? view->pet->path : PET_PATH_BALANCED;
    uint8_t stage =
        view->pet->stage >= PET_STAGE_BABY &&
                view->pet->stage <= PET_STAGE_ADULT
            ? (uint8_t)(view->pet->stage - PET_STAGE_BABY) : 0;
    const sprite_image_t *sprite = &g_sprites_dino[path][stage];
    static const uint8_t head_offsets[4] = {18, 13, 11, 9};
    int pet_top =
        baseline - (int)sprite->height * height_percent / 100;
    int head_y =
        pet_top + head_offsets[stage] * height_percent / 100;
    draw_petting_hand(pet_x, head_y - 8, view->now_ms);
    for (int i = 0; i < 4; ++i) {
        int rise = (int)((view->now_ms / 70u + (uint32_t)i * 9u) % 24u);
        int heart_x = pet_x - 27 + i * 18;
        int heart_y = head_y - 20 - rise;
        ui_draw_heart(heart_x, heart_y,
                   i & 1 ? DISPLAY_CORAL : DISPLAY_PINK);
    }
}

static void draw_home_motion_effect(const ui_view_t *view, int pet_x,
                                    int baseline, uint8_t height_percent)
{
    (void)height_percent;
    ui_home_motion_effect_t effect =
        (ui_home_motion_effect_t)view->home_motion_effect;
    if (effect == UI_HOME_MOTION_SHAKE) {
        for (int i = 0; i < 4; ++i) {
            float angle = (float)view->now_ms / 190.0f + i * 1.57f;
            int x = pet_x + (int)(cosf(angle) * 30.0f);
            int y = baseline - 54 - (int)(sinf(angle) * 10.0f);
            display_fill_circle(x, y, 3,
                                i & 1 ? DISPLAY_YELLOW : DISPLAY_MINT);
            display_fill_circle(x - 1, y - 1, 1, DISPLAY_WHITE);
        }
    } else if (effect == UI_HOME_MOTION_PICKUP) {
        for (int i = 0; i < 3; ++i) {
            int rise = (int)((view->now_ms / 90u + (uint32_t)i * 11u) % 25u);
            ui_draw_heart(pet_x - 22 + i * 22, baseline - 65 - rise,
                       i & 1 ? DISPLAY_PINK : DISPLAY_CORAL);
        }
        display_fill_circle(pet_x + 30, baseline - 44, 3, DISPLAY_YELLOW);
        display_fill_circle(pet_x + 34, baseline - 51, 2, DISPLAY_MINT);
    } else if (effect == UI_HOME_MOTION_PLAY) {
        int ball_bounce = (int)(fabsf(
            sinf((float)view->now_ms / 110.0f)) * 24.0f);
        int ball_x = pet_x + 31;
        int ball_y = baseline - 16 - ball_bounce;
        display_fill_circle(ball_x, ball_y, 5, DISPLAY_CORAL);
        display_fill_circle(ball_x - 2, ball_y - 2, 2, DISPLAY_WHITE);
        for (int i = 0; i < 2; ++i) {
            int rise = (int)((view->now_ms / 75u + (uint32_t)i * 13u) % 20u);
            ui_draw_heart(pet_x - 12 + i * 25, baseline - 64 - rise,
                       i == 0 ? DISPLAY_PINK : DISPLAY_YELLOW);
        }
    }
}

static void draw_micro_stat(int x, uint16_t value, uint16_t color, int icon_kind)
{
    /* v3.10：原来是"桔子/爱心/闪电/泡泡 + 一根绿条"，图标才 15px、直接压在花墙和
       窗户上，既看不清也看不出含义（用户：四个状态图标看不清楚，也不清楚表示什么）。
       中文模式下改成四张和页头同色的深色小卡片：
         图标 + 两字标签 + 底部 4px 进度条 —— 一眼能看出是饱食/心情/精力/清洁。
       英文标签在 54px 的格子里排不下（"CLEAN" 就 45px），英文模式保持原样。 */
    if (i18n_language() != APP_LANGUAGE_ZH) {
        if (icon_kind == 0) {
            draw_apple(x + 7, 40, color);
        } else if (icon_kind == 1) {
            ui_draw_heart(x + 7, 37, color);
        } else if (icon_kind == 2) {
            draw_bolt(x + 7, 37, color);
        } else {
            draw_bubble(x + 7, 37, color);
        }
        display_round_rect(x + 17, 34, 34, 9, 4, DISPLAY_NAVY);
        display_fill_rect(x + 19, 36, pet_stat_percent(value) * 30 / 100, 5,
                          display_stat_color(value, PET_STAT_MAX));
        return;
    }

    static const char *const labels[4] = {"饱食", "心情", "精力", "清洁"};
    if (icon_kind < 0 || icon_kind > 3) icon_kind = 0;

    display_round_rect(x, 30, 54, 26, 6, DISPLAY_NAVY);
    const int cx = x + 10;
    if (icon_kind == 0) {
        draw_apple(cx, 38, color);
    } else if (icon_kind == 1) {
        ui_draw_heart(cx, 38, color);
    } else if (icon_kind == 2) {
        draw_bolt(cx, 38, color);
    } else {
        draw_bubble(cx - 1, 38, color);
    }
    display_text(x + 19, 34, labels[icon_kind], DISPLAY_WHITE, 1);

    /* 4px 进度条：深槽 + 状态色填充（绿/黄/红），宽度 46 对应 0..100% */
    display_fill_rect(x + 4, 49, 46, 4, DISPLAY_RGB565(46, 58, 92));
    int fill = pet_stat_percent(value) * 46 / 100;
    if (fill > 0) {
        display_fill_rect(x + 4, 49, fill, 4,
                          display_stat_color(value, PET_STAT_MAX));
    }
}

const char *ui_short_age(const pet_state_t *pet, char *buffer, size_t size)
{
    if (pet->age_seconds < 3600) {
        snprintf(buffer, size, "%lu%s", (unsigned long)(pet->age_seconds / 60u),
                 i18n_text(I18N_MINUTE_SHORT));
    } else if (pet->age_seconds < 86400u) {
        snprintf(buffer, size, "%lu%s", (unsigned long)(pet->age_seconds / 3600u),
                 i18n_text(I18N_HOUR_SHORT));
    } else {
        unsigned long days = (unsigned long)(pet->age_seconds / 86400u);
        if (days < 365u) {
            snprintf(buffer, size, "%lu%s", days,
                     i18n_text(I18N_DAY_SHORT));
        } else {
            unsigned long years = days / 365u;
            unsigned long year_days = days % 365u;
            if (year_days == 0) {
                snprintf(buffer, size, "%lu%s", years,
                         i18n_text(I18N_YEAR_SHORT));
            } else {
                snprintf(buffer, size, "%lu%s%lu%s",
                         years, i18n_text(I18N_YEAR_SHORT),
                         year_days, i18n_text(I18N_DAY_SHORT));
            }
            if (display_text_width(buffer, 1) > HOME_AGE_MAX_WIDTH) {
                snprintf(buffer, size, "%luy%lud", years, year_days);
            }
        }
    }
    return buffer;
}

const char *ui_pet_stage_name(const pet_state_t *pet)
{
    return i18n_text(
        pet->stage == PET_STAGE_EGG ? I18N_STAGE_EGG :
        pet->stage == PET_STAGE_BABY ? I18N_STAGE_BABY :
        pet->stage == PET_STAGE_CHILD ? I18N_STAGE_CHILD :
        pet->stage == PET_STAGE_TEEN ? I18N_STAGE_TEEN : I18N_STAGE_ADULT);
}

static i18n_key_t personality_speech_key(const pet_profile_t *profile)
{
    int16_t scores[PET_PERSONALITY_AXIS_COUNT] = {
        profile->personality.energy,
        profile->personality.perception,
        profile->personality.decision,
        profile->personality.lifestyle,
    };
    static const i18n_key_t positive_keys[PET_PERSONALITY_AXIS_COUNT] = {
        I18N_PET_SAY_MBTI_E, I18N_PET_SAY_MBTI_N,
        I18N_PET_SAY_MBTI_F, I18N_PET_SAY_MBTI_P,
    };
    static const i18n_key_t negative_keys[PET_PERSONALITY_AXIS_COUNT] = {
        I18N_PET_SAY_MBTI_I, I18N_PET_SAY_MBTI_S,
        I18N_PET_SAY_MBTI_T, I18N_PET_SAY_MBTI_J,
    };
    uint8_t strongest = 0;
    int strongest_value = scores[0] < 0 ? -scores[0] : scores[0];
    for (uint8_t i = 1; i < PET_PERSONALITY_AXIS_COUNT; ++i) {
        int value = scores[i] < 0 ? -scores[i] : scores[i];
        if (value > strongest_value) {
            strongest = i;
            strongest_value = value;
        }
    }
    return scores[strongest] >= 0 ? positive_keys[strongest]
                                  : negative_keys[strongest];
}

typedef enum {
    HOME_SPEECH_NORMAL = 0,
    HOME_SPEECH_WARNING,
    HOME_SPEECH_CRITICAL,
} home_speech_level_t;

static const char *pet_home_speech(const pet_state_t *pet,
                                   const weather_state_t *weather,
                                   uint32_t now_ms,
                                   home_speech_level_t *level)
{
    if (pet->sick || pet->frailty_seconds > 0) {
        *level = HOME_SPEECH_CRITICAL;
        return i18n_text(I18N_PET_SAY_SICK);
    }
    if (pet->health < 300) {
        *level = HOME_SPEECH_CRITICAL;
        return i18n_text(I18N_PET_SAY_HEALTH_LOW);
    }
    if (pet->hunger < 300) {
        *level = HOME_SPEECH_WARNING;
        return i18n_text(I18N_PET_SAY_HUNGRY);
    }
    if (pet->hygiene < 300) {
        *level = HOME_SPEECH_WARNING;
        return i18n_text(I18N_PET_SAY_DIRTY);
    }
    if (pet->energy < 300) {
        *level = HOME_SPEECH_WARNING;
        return i18n_text(I18N_PET_SAY_TIRED);
    }
    if (pet->poops > 0) {
        *level = HOME_SPEECH_WARNING;
        return i18n_text(I18N_PET_SAY_POOP);
    }
    if (pet->happiness < 260) {
        *level = HOME_SPEECH_WARNING;
        return i18n_text(I18N_PET_SAY_BORED);
    }
    *level = HOME_SPEECH_NORMAL;
    pet_ai_decision_t decision = pet_ai_decide(pet, weather, now_ms);
    static uint32_t last_log_bucket;
    uint32_t log_bucket = now_ms / 10000u;
    if (log_bucket != last_log_bucket) {
        last_log_bucket = log_bucket;
        ESP_LOGI("pet_ai",
                 "intent=%s/%u%% recommend=%s/%u%% event=%s/%u%% tone=%s/%u%%",
                 pet_ai_intent_name(decision.intent),
                 decision.intent_confidence,
                 pet_ai_recommendation_name(decision.recommendation),
                 decision.recommendation_confidence,
                 pet_ai_event_name(decision.event_category),
                 decision.event_confidence,
                 pet_ai_tone_name(decision.tone),
                 decision.tone_confidence);
    }
    switch (decision.intent) {
    case PET_AI_INTENT_EAT:
        return i18n_text(I18N_PET_SAY_HUNGRY);
    case PET_AI_INTENT_REST:
        return i18n_text(I18N_PET_SAY_TIRED);
    case PET_AI_INTENT_CLEAN:
        return i18n_text(I18N_PET_SAY_DIRTY);
    case PET_AI_INTENT_PLAY:
        return i18n_text(I18N_PET_SAY_PLAY);
    case PET_AI_INTENT_AFFECTION:
        return i18n_text((now_ms / 10000u) & 1u
                             ? personality_speech_key(&pet->profile)
                             : I18N_PET_AI_AFFECTION);
    case PET_AI_INTENT_EXPLORE:
        return i18n_text(I18N_PET_AI_EXPLORE);
    case PET_AI_INTENT_CHAT:
    default:
        switch (decision.tone) {
        case PET_AI_TONE_CALM:
            return i18n_text(personality_speech_key(&pet->profile));
        case PET_AI_TONE_PLAYFUL:
            return i18n_text(I18N_PET_SAY_PLAY);
        case PET_AI_TONE_CONCERNED:
            return i18n_text(I18N_PET_AI_CHAT);
        case PET_AI_TONE_CHEERFUL:
        default:
            return i18n_text(I18N_PET_SAY_HAPPY);
        }
    }
}

static int home_awake_pet_x(const pet_state_t *pet, uint32_t now_ms)
{
    int pet_x = HOME_FLOOR_CENTER_X;
    if (pet->stage == PET_STAGE_EGG) {
        return pet_x;
    }
    bool frail = pet->frailty_seconds > 0;
    int movement = 28 +
        (pet->profile.personality.energy +
         PET_PERSONALITY_SCORE_MAX) * 16 /
            (PET_PERSONALITY_SCORE_MAX * 2);
    float period = pet->profile.personality.lifestyle < 0
                       ? 2200.0f : 1700.0f;
    if (frail) {
        movement = movement / 3;
        period *= 1.8f;
    }
    pet_x += (int)(sinf(now_ms / period + pet->path * 1.7f) * 34.0f);
    return HOME_FLOOR_CENTER_X +
           (pet_x - HOME_FLOOR_CENTER_X) * movement / 44;
}

static float clamp_unit(float value)
{
    if (value < 0.0f) {
        return 0.0f;
    }
    return value > 1.0f ? 1.0f : value;
}

static float smooth_unit(float value)
{
    value = clamp_unit(value);
    return value * value * (3.0f - 2.0f * value);
}

static int lerp_int(int start, int end, float progress)
{
    return start + (int)((end - start) * clamp_unit(progress));
}

static uint8_t lerp_u8(uint8_t start, uint8_t end, float progress)
{
    return (uint8_t)lerp_int(start, end, progress);
}

static void update_home_bed_animation(const ui_view_t *view)
{
    if (view->pet == NULL) {
        return;
    }
    if (!s_home_bed_animation.initialized ||
        s_home_bed_animation.pet != view->pet) {
        s_home_bed_animation.pet = view->pet;
        s_home_bed_animation.initialized = true;
        s_home_bed_animation.asleep = view->pet->asleep;
        s_home_bed_animation.transition_active = false;
        return;
    }
    if (view->pet->asleep != s_home_bed_animation.asleep) {
        s_home_bed_animation.asleep = view->pet->asleep;
        s_home_bed_animation.entering_bed = view->pet->asleep;
        s_home_bed_animation.transition_started_ms = view->now_ms;
        s_home_bed_animation.transition_active = true;
    }
    if (s_home_bed_animation.transition_active &&
        view->now_ms - s_home_bed_animation.transition_started_ms >=
            HOME_BED_TRANSITION_MS) {
        s_home_bed_animation.transition_active = false;
    }
}

static void home_pet_pose(const ui_view_t *view, bool room_visible,
                          int *pet_x, int *baseline, bool *bed_pose,
    bool *sleeping_pose, uint8_t *height_percent)
{
    if (view->pet->stage == PET_STAGE_EGG) {
        *pet_x = HOME_BED_CENTER_X;
        *baseline = HOME_BED_BASELINE;
        *bed_pose = true;
        *sleeping_pose = false;
        *height_percent = 100;
        return;
    }
    if (!room_visible) {
        *pet_x = view->pet->asleep
                     ? HOME_BED_CENTER_X
                     : home_awake_pet_x(view->pet, view->now_ms);
        *baseline = 148;
        *bed_pose = false;
        *sleeping_pose = view->pet->asleep;
        *height_percent = 100;
        return;
    }

    update_home_bed_animation(view);
    if (!s_home_bed_animation.transition_active) {
        *pet_x = view->pet->asleep
                     ? HOME_BED_CENTER_X
                     : home_awake_pet_x(view->pet, view->now_ms);
        *baseline = view->pet->asleep
                        ? HOME_BED_BASELINE : HOME_FLOOR_BASELINE;
        *bed_pose = view->pet->asleep;
        *sleeping_pose = view->pet->asleep;
        *height_percent = view->pet->asleep ? HOME_BED_SQUASH : 100;
        return;
    }

    uint32_t elapsed =
        view->now_ms - s_home_bed_animation.transition_started_ms;
    float progress =
        clamp_unit((float)elapsed / (float)HOME_BED_TRANSITION_MS);
    *bed_pose = true;
    if (s_home_bed_animation.entering_bed) {
        int start_x = home_awake_pet_x(
            view->pet, s_home_bed_animation.transition_started_ms);
        int middle_x = lerp_int(start_x, HOME_BED_CENTER_X, 0.56f);
        if (progress < 0.18f) {
            float crouch = smooth_unit(progress / 0.18f);
            *pet_x = start_x;
            *baseline = HOME_FLOOR_BASELINE;
            *sleeping_pose = false;
            *height_percent = lerp_u8(100, 86, crouch);
        } else if (progress < 0.50f) {
            float hop = (progress - 0.18f) / 0.32f;
            *pet_x = lerp_int(start_x, middle_x, smooth_unit(hop));
            *baseline = HOME_FLOOR_BASELINE -
                        (int)(sinf(hop * 3.14159265f) * 24.0f);
            *sleeping_pose = false;
            *height_percent = hop < 0.20f
                                  ? lerp_u8(86, 100, hop / 0.20f) : 100;
        } else if (progress < 0.60f) {
            float landing = (progress - 0.50f) / 0.10f;
            *pet_x = middle_x;
            *baseline = HOME_FLOOR_BASELINE;
            *sleeping_pose = false;
            *height_percent =
                lerp_u8(100, 86, sinf(landing * 3.14159265f));
        } else if (progress < 0.92f) {
            float hop = (progress - 0.60f) / 0.32f;
            *pet_x = lerp_int(middle_x, HOME_BED_CENTER_X,
                              smooth_unit(hop));
            *baseline = lerp_int(HOME_FLOOR_BASELINE, HOME_BED_BASELINE,
                                 smooth_unit(hop));
            *baseline -= (int)(sinf(hop * 3.14159265f) * 22.0f);
            *sleeping_pose = hop >= 0.62f;
            *height_percent = 100;
        } else {
            float settle = (progress - 0.92f) / 0.08f;
            *pet_x = HOME_BED_CENTER_X;
            *baseline = HOME_BED_BASELINE;
            *sleeping_pose = true;
            *height_percent =
                lerp_u8(86, HOME_BED_SQUASH, smooth_unit(settle));
        }
    } else {
        int target_x = home_awake_pet_x(
            view->pet,
            s_home_bed_animation.transition_started_ms +
                HOME_BED_TRANSITION_MS);
        int middle_x = lerp_int(HOME_BED_CENTER_X, target_x, 0.42f);
        if (progress < 0.18f) {
            float wake = smooth_unit(progress / 0.18f);
            *pet_x = HOME_BED_CENTER_X;
            *baseline = HOME_BED_BASELINE;
            *sleeping_pose = true;
            *height_percent =
                lerp_u8(HOME_BED_SQUASH, 100, wake);
        } else if (progress < 0.52f) {
            float hop = (progress - 0.18f) / 0.34f;
            *pet_x = lerp_int(HOME_BED_CENTER_X, middle_x,
                              smooth_unit(hop));
            *baseline = lerp_int(HOME_BED_BASELINE, HOME_FLOOR_BASELINE,
                                 smooth_unit(hop));
            *baseline -= (int)(sinf(hop * 3.14159265f) * 24.0f);
            *sleeping_pose = progress < 0.24f;
            *height_percent = 100;
        } else if (progress < 0.64f) {
            float landing = (progress - 0.52f) / 0.12f;
            *pet_x = middle_x;
            *baseline = HOME_FLOOR_BASELINE;
            *sleeping_pose = false;
            *height_percent =
                lerp_u8(100, 86, sinf(landing * 3.14159265f));
        } else {
            float walk = smooth_unit((progress - 0.64f) / 0.36f);
            *pet_x = lerp_int(middle_x, target_x, walk);
            *baseline = HOME_FLOOR_BASELINE -
                        (int)(fabsf(sinf(walk * 6.2831853f)) * 3.0f);
            *sleeping_pose = false;
            *height_percent = 100;
        }
    }
}

static void draw_bed_transition_sparkles(const ui_view_t *view,
                                         int pet_x, int baseline)
{
    if (!s_home_bed_animation.transition_active) {
        return;
    }
    uint32_t elapsed =
        view->now_ms - s_home_bed_animation.transition_started_ms;
    float progress =
        clamp_unit((float)elapsed / (float)HOME_BED_TRANSITION_MS);
    bool landing = s_home_bed_animation.entering_bed
                       ? ((progress >= 0.50f && progress < 0.60f) ||
                          progress >= 0.92f)
                       : progress >= 0.52f && progress < 0.64f;
    if (!landing || (view->now_ms / 90u) % 2u != 0) {
        return;
    }
    display_fill_circle(pet_x - 24, baseline - 3, 2, DISPLAY_WHITE);
    display_fill_circle(pet_x + 25, baseline - 5, 1, DISPLAY_YELLOW);
    display_fill_circle(pet_x - 17, baseline - 8, 1, DISPLAY_MINT);
}

static void draw_home_bed_blanket(const ui_view_t *view, bool bed_pose,
                                  bool sleeping_pose)
{
    if (!bed_pose || !sleeping_pose) {
        return;
    }
    bool visible = !s_home_bed_animation.transition_active;
    if (s_home_bed_animation.transition_active) {
        uint32_t elapsed =
            view->now_ms - s_home_bed_animation.transition_started_ms;
        float progress =
            clamp_unit((float)elapsed / (float)HOME_BED_TRANSITION_MS);
        visible = s_home_bed_animation.entering_bed
                      ? progress >= 0.92f : progress < 0.18f;
    }
    if (!visible ||
        (!view->pet->asleep &&
         !s_home_bed_animation.transition_active)) {
        return;
    }
    pet_bedding_t bedding =
        view->bedding != NULL ? (pet_bedding_t)view->bedding->active
                              : (pet_bedding_t)pet_blanket_color(view->pet);
    ui_draw_blanket_swatch(HOME_BED_BLANKET_X, HOME_BED_BLANKET_Y,
                        HOME_BED_BLANKET_WIDTH, HOME_BED_BLANKET_HEIGHT,
                        bedding);
}

static void draw_home_pet_speech(const ui_view_t *view, int pet_x,
                                 bool sleeping_pose)
{
    if (view->pet->stage == PET_STAGE_EGG || sleeping_pose) {
        return;
    }
    if (view->home_speech_until_ms <= view->now_ms) {
        return;
    }
    home_speech_level_t level = HOME_SPEECH_NORMAL;
    char food_text[64];
    const char *text;
    if (view->grumpy) {
        text = i18n_text(I18N_WAKE_GRUMPY);
        level = HOME_SPEECH_WARNING;
    } else if (!view->pet->sick && view->pet->frailty_seconds == 0 &&
               view->pet->health >= 300 && view->pet->hunger < 450) {
        snprintf(food_text, sizeof(food_text), "%s: %s",
                 i18n_text(I18N_FEED_WANTS),
                 ui_food_name(pet_food_desired(view->pet)));
        text = food_text;
        level = HOME_SPEECH_WARNING;
    } else {
        text = pet_home_speech(view->pet, view->weather, view->now_ms, &level);
    }
    uint16_t border = level == HOME_SPEECH_CRITICAL ? DISPLAY_CORAL :
                      level == HOME_SPEECH_WARNING ? DISPLAY_ORANGE :
                                                     DISPLAY_NAVY;
    int width = display_text_width(text, 1) + 20 +
                (level != HOME_SPEECH_NORMAL ? 10 : 0);
    if (width > 216) {
        width = 216;
    }
    int x = pet_x < 120 ? pet_x + 27 : pet_x - width - 27;
    if (x < 8) {
        x = 8;
    } else if (x + width > 232) {
        x = 232 - width;
    }
    int y = 55 + (level == HOME_SPEECH_NORMAL ? 0 :
                  (int)((view->now_ms / 220u) & 1u));
    display_round_rect(x, y, width, 23, 7, DISPLAY_WHITE);
    display_rect(x + 1, y + 1, width - 2, 21, border);
    display_fill_circle(pet_x < x ? x + 3 : x + width - 3, y + 22,
                        3, DISPLAY_WHITE);
    if (level != HOME_SPEECH_NORMAL) {
        display_fill_circle(x + width - 7, y + 2, 5, border);
        display_text_center(x + width - 7, y - 2, "!", DISPLAY_WHITE, 1);
    }
    display_text_center(x + width / 2 -
                            (level != HOME_SPEECH_NORMAL ? 3 : 0),
                        y + 4, text, DISPLAY_NAVY, 1);
}

void ui_draw_toast_at_y(const char *text, int y)
{
    if (text == NULL || text[0] == '\0') {
        return;
    }
    int width = display_text_width(text, 1) + 22;
    if (width > 218) {
        width = 218;
    }
    display_round_rect(120 - width / 2, y, width, 25, 7, DISPLAY_NAVY);
    display_text_center(120, y + 4, text, DISPLAY_YELLOW, 1);
}

void ui_draw_home(const ui_view_t *view)
{
    /* Compose scene, weather, HUD, pet, then the two-row home control dock. */
    bool traveling = view->travel != NULL && view->travel->active;
    bool hospitalized = pet_is_hospitalized(view->pet);
    bool clinic = view->pet->sick && !hospitalized;
    bool working = view->work != NULL &&
                   view->work->status == WORK_STATUS_WORKING &&
                   !hospitalized && !clinic;
    bool room_visible = !traveling && !working && !hospitalized && !clinic;
    update_home_bed_animation(view);
    if (hospitalized) {
        display_sprite(&g_sprite_hospital, 0, 0, 1);
        display_overlay_blend(DISPLAY_NAVY, 24);
    } else if (clinic) {
        display_sprite(&g_sprite_clinic, 0, 0, 1);
        display_overlay_blend(DISPLAY_RGB565(217, 244, 255), 18);
    } else if (working) {
        ui_draw_work_home(view);
    } else if (traveling) {
        display_sprite(&g_sprites_travel_card[view->travel->destination],
                       0, 0, 1);
        display_overlay_blend(DISPLAY_NAVY, 32);
    } else {
        ui_draw_room(view);
    }
    weather_ui_draw_overlay(view, room_visible);
    if (room_visible && view->travel != NULL) {
        ui_draw_selected_wall_decor(view);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    draw_home_header_status(view);
    weather_ui_draw_home_badge(view);
    char age[20];
    const char *age_text =
        ui_short_age(view->pet, age, sizeof(age));
    char coins[8];
    const char *coin_text =
        home_coin_text(view->pet->coins, coins, sizeof(coins));
    int age_width = display_text_width(age_text, 1);
    int coin_width = display_text_width(coin_text, 1);
    int coin_x = HOME_HEADER_RIGHT_X - 5 - coin_width;
    int age_x = coin_x - age_width;
    if (age_x < HOME_AGE_MIN_X) {
        age_x = HOME_AGE_MIN_X;
        coin_x = age_x + age_width;
    }
    display_text(age_x, 6, age_text, DISPLAY_WHITE, 1);
    draw_home_coins(coin_text, coin_x);
    ui_draw_battery(209, 8, view->battery_percent, view->charging);

    draw_micro_stat(6, view->pet->hunger, DISPLAY_ORANGE, 0);
    draw_micro_stat(64, view->pet->happiness, DISPLAY_PINK, 1);
    draw_micro_stat(122, view->pet->energy, DISPLAY_YELLOW, 2);
    draw_micro_stat(180, view->pet->hygiene, DISPLAY_SKY, 3);

    if (working) {
        /* The work scene fills this area; status icons remain below. */
    } else if (traveling) {
        char timer[12];
        ui_format_clock(view->travel->remaining_seconds, timer, sizeof(timer));
        display_text_center(120, 74, i18n_text(I18N_TRAVELING),
                            DISPLAY_YELLOW, 2);
        display_text_center(120, 112,
                            ui_travel_region_name(view->travel->destination),
                            DISPLAY_WHITE, 1);
        display_text_center(120, 136, timer, DISPLAY_MINT, 1);
    } else {
        int pet_x;
        int pet_baseline;
        bool bed_pose;
        bool sleeping_pose;
        uint8_t pet_height_percent;
        home_pet_pose(view, room_visible, &pet_x, &pet_baseline, &bed_pose,
                      &sleeping_pose, &pet_height_percent);
        bool motion_active =
            (int32_t)(view->home_motion_until_ms - view->now_ms) > 0;
        ui_home_motion_effect_t motion_effect =
            motion_active ? (ui_home_motion_effect_t)view->home_motion_effect
                          : UI_HOME_MOTION_NONE;
        if (!sleeping_pose && motion_effect == UI_HOME_MOTION_SHAKE) {
            pet_x += (int)(sinf((float)view->now_ms / 34.0f) * 4.0f);
            pet_baseline -= (int)((view->now_ms / 75u) & 1u) * 2;
            pet_height_percent = 97;
        } else if (!sleeping_pose &&
                   motion_effect == UI_HOME_MOTION_PICKUP) {
            pet_baseline -= 3 + (int)(fabsf(
                sinf((float)view->now_ms / 110.0f)) * 4.0f);
            pet_height_percent = 98;
        } else if (!sleeping_pose &&
                   motion_effect == UI_HOME_MOTION_PLAY) {
            pet_x += (int)(sinf((float)view->now_ms / 82.0f) * 7.0f);
            pet_baseline -= (int)(fabsf(
                sinf((float)view->now_ms / 115.0f)) * 9.0f);
        }
        bool petting =
            !sleeping_pose &&
            (int32_t)(view->home_pet_anim_until_ms - view->now_ms) > 0;
        if (petting) {
            pet_x += (int)(sinf((float)view->now_ms / 48.0f) * 2.0f);
            pet_baseline -= 2 + (int)((view->now_ms / 110u) & 1u);
            pet_height_percent = 96;
        }
        ui_draw_pet(view->pet, view->weapons, pet_x, pet_baseline,
                 view->now_ms, view->grumpy, bed_pose, sleeping_pose,
                 UI_PET_REACTION_NONE, pet_height_percent,
                 ui_view_pet_dirt_percent(view));
        if (petting) {
            draw_home_petting_effect(view, pet_x, pet_baseline,
                                     pet_height_percent);
        }
        if (motion_effect != UI_HOME_MOTION_NONE) {
            draw_home_motion_effect(view, pet_x, pet_baseline,
                                    pet_height_percent);
        }
        if (room_visible) {
            draw_home_bed_blanket(view, bed_pose, sleeping_pose);
        }
        draw_bed_transition_sparkles(view, pet_x, pet_baseline);
        ui_draw_poop_alert(view->pet, pet_x, view->now_ms);
        draw_home_pet_speech(view, pet_x, sleeping_pose);
    }

    if (view->toast != NULL && view->toast[0] != '\0') {
        ui_draw_toast_at_y(view->toast, HOME_ROOM_END - 27);
    }

    display_fill_rect(0, HOME_ROOM_END, DISPLAY_WIDTH, DISPLAY_HEIGHT - HOME_ROOM_END,
                      DISPLAY_RGB565(255, 239, 211));
    display_fill_rect(0, HOME_ROOM_END, DISPLAY_WIDTH, 3, DISPLAY_ORANGE);
    const char *name = view->home_shortcut_focus
                           ? home_shortcut_name(
                                 (ui_home_shortcut_t)view->home_shortcut_index)
                           : ui_action_name((ui_action_t)view->action_index);
    int label_width = display_text_width(name, 1) + 16;
    int label_center_x = view->home_shortcut_focus ? 82 : 120;
    if (label_width > 116) {
        label_width = 116;
    }
    display_round_rect(label_center_x - label_width / 2, 166,
                       label_width, 17, 5, DISPLAY_NAVY);
    display_text_center(label_center_x, 167, name, DISPLAY_YELLOW, 1);

    int icon_size = APP_COMPACT_INPUT ? 20 : 21;
    int icon_half = icon_size / 2;
    for (int i = 0; i < UI_ACTION_COUNT; ++i) {
        int x = home_action_icon_x((uint8_t)i);
        bool selected = !view->home_shortcut_focus &&
                        i == view->action_index;
        if (selected) {
            ui_draw_focus_frame(x - icon_half - 1, ICON_Y - icon_half - 1,
                                icon_size + 2, icon_size + 2, view->now_ms);
        }
        display_round_rect(x - icon_half, ICON_Y - icon_half,
                           icon_size, icon_size, 4,
                           selected ? DISPLAY_WHITE : s_dock_colors[i]);
        draw_action_icon((ui_action_t)i, x, ICON_Y,
                         selected ? s_dock_colors[i] : DISPLAY_WHITE,
                         icon_size);
        if (i == UI_ACTION_TRAVEL && view->travel_report != NULL &&
            travel_report_has_unread(view->travel_report)) {
            char badge[4];
            uint16_t trips = view->travel_report->trips;
            snprintf(badge, sizeof(badge), "%u%s",
                     trips > 9u ? 9u : trips, trips > 9u ? "+" : "");
            display_round_rect(x - 9, ICON_Y - 20, 19, 13, 4,
                               DISPLAY_CORAL);
            display_text_center(x, ICON_Y - 18, badge, DISPLAY_WHITE, 1);
        }
    }
#if !APP_COMPACT_INPUT
    draw_home_shortcuts(view);
#endif
    display_text_center(
        120, 222,
        i18n_text(APP_COMPACT_INPUT ? I18N_HOME_HINT_COMPACT
                                    : I18N_HOME_HINT),
        DISPLAY_NAVY, 1);
}
