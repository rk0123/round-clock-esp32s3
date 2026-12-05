#include "ui_internal.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "personality.h"
#include "profile.h"
#include "time_service.h"

enum {
    STATUS_STAT_HUNGER = 0,
    STATUS_STAT_HAPPY,
    STATUS_STAT_ENERGY,
    STATUS_STAT_HYGIENE,
    STATUS_STAT_HEALTH,
    STATUS_STAT_DISCIPLINE,
    STATUS_STAT_COUNT,
};

static const pet_state_t *s_stat_animation_pet;
static uint16_t s_stat_animation_values[STATUS_STAT_COUNT];

static uint16_t stat_bar_color(uint8_t index, uint16_t value,
                               uint16_t accent_color)
{
    if (accent_color != 0) {
        return accent_color;
    }
    if (index == STATUS_STAT_ENERGY) {
        if (value <= PET_AUTO_SLEEP_ENERGY) {
            return DISPLAY_CORAL;
        }
        if (value < 400) {
            return DISPLAY_ORANGE;
        }
        if (value < PET_AUTO_WAKE_ENERGY) {
            return DISPLAY_YELLOW;
        }
        return DISPLAY_BLUE;
    }
    return display_stat_color(value, PET_STAT_MAX);
}

static void reset_stat_animation_if_needed(const pet_state_t *pet)
{
    if (s_stat_animation_pet == pet) {
        return;
    }
    s_stat_animation_pet = pet;
    uint16_t values[STATUS_STAT_COUNT] = {
        pet->hunger, pet->happiness, pet->energy,
        pet->hygiene, pet->health, pet->discipline,
    };
    for (uint8_t i = 0; i < STATUS_STAT_COUNT; ++i) {
        s_stat_animation_values[i] = values[i];
    }
}

static void draw_stat_row(int x, int y, uint8_t index, i18n_key_t label_key,
                          uint16_t value, uint16_t accent_color,
                          uint32_t now_ms)
{
    uint16_t *shown = &s_stat_animation_values[index];
    int delta = (int)value - (int)*shown;
    if (delta > 0) {
        *shown = (uint16_t)(*shown + (uint16_t)((delta + 3) / 4));
    } else if (delta < 0) {
        int step = (-delta + 3) / 4;
        *shown = (uint16_t)(*shown > step ? *shown - step : 0);
    }

    uint16_t bar_color = stat_bar_color(index, value, accent_color);
    const char *label = i18n_text(
        index == STATUS_STAT_DISCIPLINE
            ? I18N_DISCIPLINE_SHORT : label_key);
    display_text(x, y, label,
                 accent_color != 0 ? accent_color : DISPLAY_NAVY, 1);
    int bar_x = x + 56;
    display_round_rect(bar_x, y + 2, 36, 11, 4, DISPLAY_LIGHT_GRAY);
    int fill_width = pet_stat_percent(*shown) * 32 / 100;
    display_fill_rect(bar_x + 2, y + 4, fill_width, 7, bar_color);
    for (uint8_t segment = 1; segment < 4; ++segment) {
        display_fill_rect(bar_x + 2 + segment * 8, y + 4, 1, 7,
                          DISPLAY_LIGHT_GRAY);
    }
    if (fill_width > 5) {
        int shine = (int)(now_ms / 70u) % (fill_width + 6) - 3;
        if (shine >= 0 && shine + 2 <= fill_width) {
            display_fill_rect(bar_x + 2 + shine, y + 4, 2, 7,
                              display_blend(bar_color, DISPLAY_WHITE, 105));
        }
    }
    char value_text[8];
    snprintf(value_text, sizeof(value_text), "%u", value);
    display_text_right(x + 132, y, value_text, bar_color, 1);
}

const char *ui_network_state_text(uint8_t state)
{
    switch ((time_service_state_t)state) {
    case TIME_SERVICE_DISABLED:
        return i18n_text(I18N_WIFI_CLOSED);
    case TIME_SERVICE_SYNCED:
        return i18n_text(I18N_TIME_SYNCED);
    case TIME_SERVICE_CONNECTING:
        return i18n_text(I18N_WIFI_LINKING);
    case TIME_SERVICE_PORTAL:
        return i18n_text(I18N_WIFI_SETUP);
    case TIME_SERVICE_SOCIAL:
        return i18n_text(I18N_WIFI_LINKING);
    default:
        return i18n_text(I18N_WIFI_OFFLINE);
    }
}

static const char *profile_period_name(uint8_t period)
{
    return i18n_text(period == 0 ? I18N_MORNING :
                     period == 1 ? I18N_DAYTIME : I18N_NIGHT);
}

static const char *disease_name(uint8_t type)
{
    return i18n_text(type == PET_DISEASE_COLD ? I18N_DISEASE_COLD :
                     type == PET_DISEASE_STOMACH ? I18N_DISEASE_STOMACH :
                     I18N_DISEASE_FEVER);
}

static const char *medicine_name(uint8_t medicine)
{
    return i18n_text(medicine == PET_MEDICINE_COLD ? I18N_COLD_MED :
                     medicine == PET_MEDICINE_STOMACH ? I18N_STOMACH_MED :
                     I18N_FEVER_MED);
}

static const char *disease_phase_name(uint8_t phase)
{
    return i18n_text(phase == PET_DISEASE_PHASE_HOSPITAL ? I18N_HOSPITAL :
                     phase == PET_DISEASE_PHASE_POST_HOSPITAL
                         ? I18N_POST_HOSPITAL :
                     phase == PET_DISEASE_PHASE_REVIEW
                         ? (APP_COMPACT_INPUT ? I18N_CHECKUP_READY_COMPACT
                                              : I18N_CHECKUP_READY) :
                     phase == PET_DISEASE_PHASE_TREATING ? I18N_TREATING :
                     I18N_SICK);
}

void ui_draw_status(const ui_view_t *view)
{
    /* Bars ease toward model values so background changes remain visible. */
    const pet_profile_t *profile = &view->pet->profile;
    bool traveling = view->travel != NULL && view->travel->active;
    bool working = view->work != NULL &&
                   view->work->status == WORK_STATUS_WORKING;
    bool frail = view->pet->frailty_seconds > 0;
    if (pet_is_hospitalized(view->pet)) {
        display_sprite(&g_sprite_hospital, 0, 0, 1);
        display_overlay_blend(DISPLAY_RGB565(217, 244, 255), 190);
    } else {
        display_clear(DISPLAY_RGB565(217, 244, 255));
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_STATUS), DISPLAY_YELLOW, 1);
    char line[64];
    char age[20];
    display_text_right(231, 6, ui_short_age(view->pet, age, sizeof(age)),
                       DISPLAY_WHITE, 1);
    if (view->clock_text[0] != '\0') {
        display_text_center(112, 6, view->clock_text, DISPLAY_WHITE, 1);
    }

    display_round_rect(7, 34, 86, 111, 8, DISPLAY_MINT);
    display_round_rect(11, 39, 78, 17, 5, DISPLAY_NAVY);
    display_text_center(50, 40, ui_pet_stage_name(view->pet),
                        DISPLAY_YELLOW, 1);
    display_round_rect(10, 58, 80, 16, 4, DISPLAY_WHITE);
    display_text_center(50, 60, ui_career_name(pet_career_get(view->pet)),
                        DISPLAY_DARK_GREEN, 1);
    ui_draw_pet(view->pet, view->weapons, 48, 141, view->now_ms,
             view->grumpy, false, view->pet->asleep && !traveling,
             UI_PET_REACTION_NONE, 100, ui_view_pet_dirt_percent(view));

    reset_stat_animation_if_needed(view->pet);
    uint16_t happiness_accent =
        frail || view->grumpy ? DISPLAY_ORANGE : 0;
    uint16_t energy_accent =
        view->pet->asleep ? DISPLAY_RGB565(0, 170, 210) :
        frail ? DISPLAY_ORANGE : 0;
    draw_stat_row(99, 36, STATUS_STAT_HUNGER, I18N_HUNGER,
                  view->pet->hunger, 0, view->now_ms);
    draw_stat_row(99, 54, STATUS_STAT_HAPPY, I18N_HAPPY,
                  view->pet->happiness, happiness_accent, view->now_ms);
    draw_stat_row(99, 72, STATUS_STAT_ENERGY, I18N_ENERGY,
                  view->pet->energy, energy_accent, view->now_ms);
    draw_stat_row(99, 90, STATUS_STAT_HYGIENE, I18N_HYGIENE,
                  view->pet->hygiene, 0, view->now_ms);
    draw_stat_row(99, 108, STATUS_STAT_HEALTH, I18N_HEALTH,
                  view->pet->health, view->pet->sick ? DISPLAY_CORAL : 0,
                  view->now_ms);
    draw_stat_row(99, 126, STATUS_STAT_DISCIPLINE, I18N_DISCIPLINE,
                  view->pet->discipline, 0, view->now_ms);

    snprintf(line, sizeof(line), "%s %u   %s %uD",
             i18n_text(I18N_BOND), profile->bond,
             i18n_text(I18N_STREAK), profile->streak_days);
    display_text_center(120, 147, line, DISPLAY_NAVY, 1);
    if (working) {
        char timer[12];
        ui_format_clock(view->work->remaining_seconds, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s %s",
                 i18n_text(I18N_WORKING), timer);
        display_text_center(120, 163, line, DISPLAY_CORAL, 1);
    } else if (traveling) {
        char timer[12];
        ui_format_clock(view->travel->remaining_seconds, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s %s",
                 i18n_text(I18N_TRAVELING), timer);
        display_text_center(120, 163, line, DISPLAY_MINT, 1);
    } else if (view->pet->sick) {
        snprintf(line, sizeof(line), "%s: %s  %s",
                 i18n_text(I18N_SYMPTOM),
                 disease_name(view->pet->disease_type),
                 disease_phase_name(view->pet->disease_phase));
        display_text_center(120, 163, line, DISPLAY_CORAL, 1);
    } else if (frail) {
        display_text_center(120, 163, i18n_text(I18N_FRAIL),
                            DISPLAY_ORANGE, 1);
    } else if (view->grumpy) {
        display_text_center(120, 163, i18n_text(I18N_WAKE_GRUMPY),
                            DISPLAY_ORANGE, 1);
    } else {
        const char *food = ui_food_name(pet_food_desired(view->pet));
        const char *game = profile->favorite_game < UI_ARCADE_COUNT
                               ? ui_arcade_name((ui_arcade_item_t)profile->favorite_game)
                               : i18n_text(I18N_UNKNOWN);
        snprintf(line, sizeof(line), "W:%s  G:%s", food, game);
        display_text_center(120, 163, line, DISPLAY_PURPLE, 1);
    }

    uint8_t daily_feed = profile->daily_feed < PET_DAILY_FEED_TARGET
                             ? profile->daily_feed : PET_DAILY_FEED_TARGET;
    uint8_t daily_clean = profile->daily_clean < PET_DAILY_CLEAN_TARGET
                              ? profile->daily_clean : PET_DAILY_CLEAN_TARGET;
    uint8_t daily_play = profile->daily_play < PET_DAILY_PLAY_TARGET
                             ? profile->daily_play : PET_DAILY_PLAY_TARGET;
    uint8_t daily_done = daily_feed + daily_clean + daily_play;
    uint8_t daily_total =
        PET_DAILY_FEED_TARGET + PET_DAILY_CLEAN_TARGET + PET_DAILY_PLAY_TARGET;
    if (working) {
        snprintf(line, sizeof(line), "%s", i18n_text(I18N_WORKING));
    } else if (traveling) {
        snprintf(line, sizeof(line), "%s",
                 i18n_text(I18N_TRAVEL_CARE_PAUSED));
    } else if (view->pet->sick) {
        uint32_t remaining = 0;
        if (view->pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL) {
            remaining = view->pet->treatment_seconds <
                                PET_DISEASE_HOSPITAL_STAY_SECONDS
                            ? PET_DISEASE_HOSPITAL_STAY_SECONDS -
                                  view->pet->treatment_seconds : 0;
        } else if (view->pet->disease_phase == PET_DISEASE_PHASE_TREATING) {
            remaining = view->pet->treatment_seconds <
                                PET_DISEASE_REVIEW_SECONDS
                            ? PET_DISEASE_REVIEW_SECONDS -
                                  view->pet->treatment_seconds : 0;
        } else if (view->pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
            remaining = view->pet->treatment_seconds <
                                PET_DISEASE_POST_HOSPITAL_SECONDS
                            ? PET_DISEASE_POST_HOSPITAL_SECONDS -
                                  view->pet->treatment_seconds : 0;
        }
        char timer[12];
        ui_format_clock(remaining, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s %s",
                 disease_phase_name(view->pet->disease_phase), timer);
    } else if (frail) {
        char timer[12];
        ui_format_clock(view->pet->frailty_seconds, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s %s",
                 i18n_text(I18N_FRAIL), timer);
    } else {
        snprintf(line, sizeof(line), "C%u P%u E%u  %s %u/%u",
                 pet_profile_care_level(profile),
                 pet_profile_play_level(profile),
                 pet_profile_explore_level(profile, view->pet),
                 profile_period_name(profile->favorite_period),
                 daily_done, daily_total);
    }
    display_text_center(120, 179, line,
                        frail && !view->pet->sick && !traveling
                            ? DISPLAY_CORAL : DISPLAY_NAVY,
                        1);

    for (int i = 0; i < UI_STATS_ACTION_COUNT; ++i) {
        int x = 2 + i * 39;
        int width = 37;
        bool selected = i == view->stats_index;
        uint16_t color = i == 0 ? DISPLAY_CORAL :
                         i == 1 ? DISPLAY_BLUE :
                         i == 3 ? DISPLAY_PINK :
                         i == 4 ? DISPLAY_PURPLE :
                         i == 5 ? DISPLAY_SKY :
                         profile->daily_claimed ? DISPLAY_GRAY :
                         pet_profile_daily_ready(profile)
                             ? DISPLAY_GREEN : DISPLAY_ORANGE;
        if ((traveling || working) && i != UI_STATS_DIARY &&
            i != UI_STATS_PERSONALITY && i != UI_STATS_CAREER) {
            color = DISPLAY_GRAY;
        }
        if (selected) {
            ui_draw_focus_frame(x, 196, width, 22, view->now_ms);
        }
        display_round_rect(x, 196, width, 22, 6,
                           selected ? DISPLAY_YELLOW : color);
        if (i == 2) {
            /* v3.10：原来是 "D 0/7"（已领时 "D 完成"）。ASCII 8px 步进下 "D 0/7"
               宽 44px，塞进 37px 的格子，左右各溢出 3px 压到邻格的管教/日记上，
               截图里就是一团红字糊在页签上。改成两字名称 + 底部 3px 进度条：
               名称和其它页签一样宽，进度一眼可读，颜色沿用状态色。 */
            if (i18n_language() == APP_LANGUAGE_ZH) {
                display_text_center(x + width / 2, 199, "每日",
                                    selected ? DISPLAY_NAVY : DISPLAY_WHITE, 1);
            } else {
                snprintf(line, sizeof(line), "%u/%u", daily_done, daily_total);
                display_text_center(x + width / 2, 199, line,
                                    selected ? DISPLAY_NAVY : DISPLAY_WHITE, 1);
            }
            int bar_w = 0;
            if (daily_total > 0) {
                bar_w = 29 * (int)daily_done / (int)daily_total;
            }
            if (profile->daily_claimed) {
                bar_w = 29;
            }
            if (bar_w > 0) {
                display_fill_rect(x + 4, 213, bar_w, 3,
                                  selected ? DISPLAY_NAVY : DISPLAY_WHITE);
            }
        } else {
            const char *label =
                i == 0 ? i18n_text(I18N_MEDICINE_SHORT) :
                i == 1 ? i18n_text(I18N_DISCIPLINE_SHORT) :
                i == 3 ? i18n_text(I18N_DIARY_SHORT) :
                i == 4 ? i18n_text(I18N_PERSONALITY_SHORT) :
                i18n_text(I18N_JOB_SHORT);
            display_text_center(x + width / 2, 199, label,
                                selected ? DISPLAY_NAVY : DISPLAY_WHITE, 1);
        }
    }
    display_text_center(120, 222,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_STATS_HINT_COMPACT
                                      : I18N_STATS_HINT),
                        DISPLAY_NAVY, 1);
}

void ui_draw_personality(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }
    static const i18n_key_t left_keys[PET_PERSONALITY_AXIS_COUNT] = {
        I18N_PERSONALITY_OUTGOING,
        I18N_PERSONALITY_SENSING,
        I18N_PERSONALITY_THINKING,
        I18N_PERSONALITY_ORDERED,
    };
    static const i18n_key_t right_keys[PET_PERSONALITY_AXIS_COUNT] = {
        I18N_PERSONALITY_INWARD,
        I18N_PERSONALITY_INTUITION,
        I18N_PERSONALITY_FEELING,
        I18N_PERSONALITY_SPONTANEOUS,
    };

    display_clear(DISPLAY_RGB565(217, 244, 255));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_PERSONALITY_PROFILE),
                 DISPLAY_YELLOW, 1);
    display_text_right(231, 6, i18n_text(I18N_PERSONALITY),
                       DISPLAY_MINT, 1);

    char code[5];
    char line[40];
    personality_code(&view->pet->profile.personality, code);
    display_text_center(120, 37, code, DISPLAY_CORAL, 3);
    uint8_t confidence =
        personality_confidence(&view->pet->profile.personality);
    snprintf(line, sizeof(line), "%s %u%%",
             i18n_text(personality_stable(&view->pet->profile.personality)
                           ? I18N_PERSONALITY_STABLE
                           : I18N_PERSONALITY_OBSERVING),
             confidence);
    display_text_center(120, 88, line, DISPLAY_NAVY, 1);

    for (uint8_t axis = 0; axis < PET_PERSONALITY_AXIS_COUNT; ++axis) {
        int y = 106 + axis * 27;
        int16_t score =
            personality_score(&view->pet->profile.personality,
                              (pet_personality_axis_t)axis);
        bool positive = score >= 0;
        display_text(8, y, i18n_text(left_keys[axis]),
                     positive ? DISPLAY_CORAL : DISPLAY_GRAY, 1);
        display_text_right(232, y, i18n_text(right_keys[axis]),
                           positive ? DISPLAY_DARK_GREEN : DISPLAY_GRAY, 1);
        display_round_rect(38, y + 18, 164, 7, 3, DISPLAY_LIGHT_GRAY);
        int strength = score < 0 ? -score : score;
        strength = strength * 82 / PET_PERSONALITY_SCORE_MAX;
        if (score > 0) {
            display_fill_rect(120, y + 18, strength, 7,
                              DISPLAY_DARK_GREEN);
        } else if (score < 0) {
            display_fill_rect(120 - strength, y + 18, strength, 7,
                              DISPLAY_CORAL);
        }
        display_fill_rect(119, y + 18, 2, 7, DISPLAY_NAVY);
    }
    display_text_center(120, 222,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_PROFILE_HINT_COMPACT
                                      : I18N_MENU_HINT),
                        DISPLAY_NAVY, 1);
}

void ui_format_clock(uint32_t seconds, char *buffer, size_t size)
{
    snprintf(buffer, size, "%02u:%02u",
             (unsigned)(seconds / 60u), (unsigned)(seconds % 60u));
}

void ui_draw_clinic(const ui_view_t *view)
{
    const pet_state_t *pet = view->pet;
    display_sprite(pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL
                       ? &g_sprite_hospital : &g_sprite_clinic,
                   0, 0, 1);
    display_overlay_blend(DISPLAY_NAVY, 176);   // v3.9：诊所页文字直接压在精灵背景上，
                                            // 42 的压暗让白字和输液袋/白床撞色，提到 88 才读得清
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_CLINIC), DISPLAY_YELLOW, 1);
    display_text_right(231, 6,
                       i18n_text(APP_COMPACT_INPUT
                                     ? I18N_CLINIC_HINT_COMPACT
                                     : I18N_MENU_HINT),
                       DISPLAY_WHITE, 1);

    char line[64];
    snprintf(line, sizeof(line), "%s: %s",
             i18n_text(I18N_SYMPTOM), disease_name(pet->disease_type));
    display_text(16, 42, line, DISPLAY_WHITE, 1);
    display_text_right(224, 62, disease_phase_name(pet->disease_phase),
                       pet->disease_phase == PET_DISEASE_PHASE_REVIEW
                           ? DISPLAY_DARK_GREEN : DISPLAY_CORAL, 1);
    snprintf(line, sizeof(line), "%s %u/%u", i18n_text(I18N_HEALTH),
             pet->health, PET_STAT_MAX);
    display_text(16, 62, line, DISPLAY_WHITE, 1);

    uint32_t progress = 0;
    uint32_t maximum = 1;
    uint32_t remaining = 0;
    if (pet->disease_phase == PET_DISEASE_PHASE_HOSPITAL) {
        progress = pet->treatment_seconds;
        maximum = PET_DISEASE_HOSPITAL_STAY_SECONDS;
        remaining = progress < maximum ? maximum - progress : 0;
    } else if (pet->disease_phase == PET_DISEASE_PHASE_TREATING) {
        progress = pet->treatment_seconds;
        maximum = PET_DISEASE_REVIEW_SECONDS;
        remaining = progress < maximum ? maximum - progress : 0;
    } else if (pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
        progress = pet->treatment_seconds;
        maximum = PET_DISEASE_POST_HOSPITAL_SECONDS;
        remaining = progress < maximum ? maximum - progress : 0;
    } else if (pet->disease_phase == PET_DISEASE_PHASE_REVIEW) {
        progress = 1;
        maximum = 1;
    } else {
        progress = pet->disease_seconds;
        maximum = PET_DISEASE_HOSPITAL_SECONDS;
        remaining = progress < maximum ? maximum - progress : 0;
    }
    display_round_rect(16, 84, 208, 9, 4, DISPLAY_LIGHT_GRAY);
    int fill = maximum == 0 ? 0 : (int)(progress * 204u / maximum);
    display_fill_rect(18, 86, fill > 204 ? 204 : fill, 5,
                      pet->disease_phase == PET_DISEASE_PHASE_REVIEW
                          ? DISPLAY_GREEN : DISPLAY_ORANGE);

    char timer[12];
    ui_format_clock(remaining, timer, sizeof(timer));
    if (pet->disease_phase == PET_DISEASE_PHASE_REVIEW ||
        pet->disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL) {
        display_text_center(120, 100,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_CHECKUP_READY_COMPACT
                                          : I18N_CHECKUP_READY),
                            DISPLAY_DARK_GREEN, 1);
    } else {
        snprintf(line, sizeof(line), "%s %s",
                 disease_phase_name(pet->disease_phase), timer);
        display_text_center(120, 100, line, DISPLAY_WHITE, 1);
    }

    bool can_choose = pet->disease_phase == PET_DISEASE_PHASE_ACTIVE;
    for (int i = 0; i < 3; ++i) {
        int y = 130 + i * 33;
        bool selected = i == view->clinic_index;
        uint16_t color = i == 0 ? DISPLAY_SKY :
                         i == 1 ? DISPLAY_MINT : DISPLAY_CORAL;
        if (!can_choose) {
            color = DISPLAY_GRAY;
        }
        if (selected) {
            ui_draw_focus_frame(15, y, 210, 27, view->now_ms);
        }
        display_round_rect(15, y, 210, 27, 6,
                           selected ? DISPLAY_YELLOW : color);
        display_text_center(120, y + 5, medicine_name((uint8_t)(i + 1)),
                            selected ? DISPLAY_NAVY : DISPLAY_WHITE, 1);
        if (can_choose) {
            snprintf(line, sizeof(line), "%u",
                     pet_medicine_price((pet_medicine_t)(i + 1)));
            display_text_right(214, y + 5, line,
                               selected ? DISPLAY_NAVY : DISPLAY_YELLOW, 1);
        }
    }
}
