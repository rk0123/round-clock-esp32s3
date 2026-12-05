#include "ui.h"

#include <stddef.h>
#include <stdio.h>

#include "display.h"
#include "time_service.h"

const char *ui_career_name(pet_career_t career)
{
    static const i18n_key_t keys[PET_CAREER_COUNT] = {
        I18N_CAREER_NONE_DESC,
        I18N_CAREER_EXPLORER,
        I18N_CAREER_CHEF,
        I18N_CAREER_ARTIST,
        I18N_CAREER_MEDIC,
        I18N_CAREER_ATHLETE,
        I18N_CAREER_SCHOLAR,
    };
    return career < PET_CAREER_COUNT ? i18n_text(keys[career]) : "";
}

const char *ui_career_description(pet_career_t career)
{
    static const i18n_key_t keys[PET_CAREER_COUNT] = {
        I18N_CAREER_NONE,
        I18N_CAREER_EXPLORER_DESC,
        I18N_CAREER_CHEF_DESC,
        I18N_CAREER_ARTIST_DESC,
        I18N_CAREER_MEDIC_DESC,
        I18N_CAREER_ATHLETE_DESC,
        I18N_CAREER_SCHOLAR_DESC,
    };
    return career < PET_CAREER_COUNT ? i18n_text(keys[career]) : "";
}

static uint16_t career_color(pet_career_t career)
{
    static const uint16_t colors[PET_CAREER_COUNT] = {
        DISPLAY_GRAY,
        DISPLAY_GREEN,
        DISPLAY_ORANGE,
        DISPLAY_PINK,
        DISPLAY_SKY,
        DISPLAY_CORAL,
        DISPLAY_PURPLE,
    };
    return career < PET_CAREER_COUNT ? colors[career] : DISPLAY_GRAY;
}

static void format_work_time(uint32_t seconds, char *buffer, size_t size)
{
    snprintf(buffer, size, "%02u:%02u",
             (unsigned)(seconds / 60u), (unsigned)(seconds % 60u));
}

void ui_draw_career(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }
    pet_career_t current = pet_career_get(view->pet);
    uint8_t selected = view->career_index < PET_CAREER_COUNT
                           ? view->career_index : PET_CAREER_NONE;

    display_clear(DISPLAY_RGB565(255, 239, 211));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_CAREER), DISPLAY_YELLOW, 1);
    // v3.9：底部只剩 48px，放不下"说明 + 红字 + 状态 + 提示"四行（16px 中文字模），
    // 提示挪到标题栏右侧；操作是 UP/DOWN 选、A 确认入职。
    display_text_right(231, 6,
                       APP_COMPACT_INPUT ? "确定选择 长按返回"
                                         : ui_career_name(current),
                       DISPLAY_MINT, 1);

    for (uint8_t i = 0; i < PET_CAREER_COUNT; ++i) {
        int y = 31 + (int)i * 20;
        bool is_selected = i == selected;
        if (is_selected) {
            display_round_rect(9, y - 2, 222, 22, 6, DISPLAY_YELLOW);
        }
        display_round_rect(12, y, 216, 18, 5,
                           is_selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_fill_circle(25, y + 9, 6, career_color((pet_career_t)i));
        display_text(38, y + 2, ui_career_name((pet_career_t)i),
                     is_selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
        if (current == (pet_career_t)i) {
            char level[16];
            snprintf(level, sizeof(level), "Lv%u",
                     pet_career_level(view->pet));
            display_text_right(218, y + 2, level,
                               is_selected ? DISPLAY_MINT : DISPLAY_DARK_GREEN,
                               1);
        }
    }

    display_round_rect(10, 173, 220, 19, 5, DISPLAY_WHITE);
    display_text_center(120, 177,
                        ui_career_description((pet_career_t)selected),
                        DISPLAY_NAVY, 1);

    char line[48];
    if (!pet_career_available(view->pet)) {
        display_text_center(120, 196, i18n_text(I18N_CAREER_LOCKED),
                            DISPLAY_CORAL, 1);
    } else if (current == PET_CAREER_NONE) {
        display_text_center(120, 196, ui_career_name(current),
                            DISPLAY_GRAY, 1);
    } else {
        uint8_t next = pet_career_next_level_mastery(view->pet);
        if (next == 0) {
            snprintf(line, sizeof(line), "Lv%u  %s MAX  +%u%%",
                     pet_career_level(view->pet),
                     i18n_text(I18N_CAREER_MASTERY),
                     pet_career_bonus_percent(view->pet));
        } else {
            snprintf(line, sizeof(line), "Lv%u  %s %u/%u  +%u%%",
                     pet_career_level(view->pet),
                     i18n_text(I18N_CAREER_MASTERY),
                     pet_career_mastery(view->pet), next,
                     pet_career_bonus_percent(view->pet));
        }
        display_text_center(120, 196, line, DISPLAY_DARK_GREEN, 1);
    }

    const work_state_t *work = view->work;
    if (!pet_career_available(view->pet)) {
        return;     // 红字已经说明"什么时候解锁"，状态行和提示都不必再出现
    }
    bool career_ready =
        current != PET_CAREER_NONE &&
        pet_career_level(view->pet) >= 5 &&
        view->pet->stage >= PET_STAGE_ADULT;
    if (work != NULL && work->status == WORK_STATUS_WORKING) {
        char timer[12];
        format_work_time(work->remaining_seconds, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s %s",
                 i18n_text(I18N_WORKING), timer);
        display_text_center(120, 212, line, DISPLAY_CORAL, 1);
    } else if (work != NULL && work->status == WORK_STATUS_REPORT) {
        snprintf(line, sizeof(line), "%s  %s +%u",
                 i18n_text(I18N_WORK_REPORT), i18n_text(I18N_SALARY),
                 work->last_salary);
        display_text_center(120, 212, line, DISPLAY_DARK_GREEN, 1);
    } else if (!career_ready && pet_career_available(view->pet)) {
        // v3.9：职业本身还没解锁时，上一行红字已经说清楚什么时候能玩，
        // 这条灰字再叠一遍只会和下面那条提示行挤在一起（16px 中文字模，
        // 192..240 这 48px 里放不下三行）。
        display_text_center(120, 212, i18n_text(I18N_WORK_LOCKED),
                            DISPLAY_GRAY, 1);
    } else {
        time_t epoch;
        bool has_time = time_service_get_epoch(&epoch);
        const char *day = !has_time ? i18n_text(I18N_UNKNOWN) :
                          work_is_scheduled_day(current, epoch)
                              ? i18n_text(I18N_WORKDAY)
                              : i18n_text(I18N_REST_DAY);
        snprintf(line, sizeof(line), "%s  %s", day,
                 i18n_text(work != NULL && work->auto_work
                               ? I18N_WORK_MODE : I18N_IDLE_MODE));
        display_text_center(120, 212, line,
                            work != NULL && work->auto_work
                                ? DISPLAY_DARK_GREEN : DISPLAY_PURPLE, 1);
    }
}

void ui_draw_work_home(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL || view->work == NULL) {
        return;
    }
    pet_career_t career = pet_career_get(view->pet);
    uint16_t accent = career_color(career);
    if (career > PET_CAREER_NONE && career < PET_CAREER_COUNT) {
        uint8_t variant = view->work->scene_variant % 3u;
        display_sprite(&g_sprites_work[(career - 1) * 3 + variant],
                       0, 0, 1);
        display_overlay_blend(DISPLAY_NAVY, 64);
    } else {
        display_clear(DISPLAY_RGB565(43, 62, 88));
    }
    display_fill_rect(0, 91, DISPLAY_WIDTH, 3, accent);
    display_fill_rect(0, 94, DISPLAY_WIDTH, 2, DISPLAY_WHITE);

    display_text_center(120, 35, i18n_text(I18N_WORKING),
                        DISPLAY_YELLOW, 2);
    display_text_center(120, 58, ui_career_name(career),
                        DISPLAY_WHITE, 1);
    char timer[12];
    format_work_time(view->work->remaining_seconds, timer, sizeof(timer));
    display_text_center(120, 76, timer, DISPLAY_MINT, 1);
    ui_draw_pet_preview(view, 120, 151);
}
