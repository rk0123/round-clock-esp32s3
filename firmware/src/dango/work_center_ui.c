#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "display.h"
#include "i18n.h"
#include "time_service.h"

#define WORK_CENTER_PAGE_COUNT 3

static size_t utf8_character_size(uint8_t first)
{
    if ((first & 0x80u) == 0) {
        return 1;
    }
    if ((first & 0xE0u) == 0xC0u) {
        return 2;
    }
    return (first & 0xF0u) == 0xE0u ? 3 : 4;
}

static size_t wrapped_line_bytes(const char *text, int max_width)
{
    char candidate[80];
    size_t cursor = 0;
    size_t last_space = 0;
    while (text[cursor] != '\0' && text[cursor] != '\n') {
        size_t bytes = utf8_character_size((uint8_t)text[cursor]);
        if (cursor + bytes >= sizeof(candidate)) {
            break;
        }
        memcpy(candidate, text, cursor + bytes);
        candidate[cursor + bytes] = '\0';
        if (display_text_width(candidate, 1) > max_width) {
            if (last_space > 0) {
                return last_space;
            }
            return cursor > 0 ? cursor : bytes;
        }
        cursor += bytes;
        if (text[cursor - bytes] == ' ') {
            last_space = cursor;
        }
    }
    return cursor;
}

/*
 * Work descriptions differ substantially between Chinese and English. Wrap
 * them on UTF-8 character boundaries so both languages stay complete.
 */
static void draw_text_center_wrapped(int center_x, int y, const char *text,
                                     uint16_t color, int max_width)
{
    if (text == NULL || text[0] == '\0' || max_width <= 0) {
        return;
    }

    const char *cursor = text;
    for (uint8_t line = 0; line < 2 && *cursor != '\0'; ++line) {
        while (*cursor == ' ') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        size_t bytes = wrapped_line_bytes(cursor, max_width);
        if (bytes == 0) {
            break;
        }
        char line_text[80];
        if (bytes >= sizeof(line_text)) {
            bytes = sizeof(line_text) - 1u;
        }
        memcpy(line_text, cursor, bytes);
        line_text[bytes] = '\0';
        size_t length = bytes;
        while (length > 0 && line_text[length - 1u] == ' ') {
            line_text[--length] = '\0';
        }
        display_text_center(center_x, y + line * 17, line_text, color, 1);
        cursor += bytes;
        if (*cursor == '\n') {
            ++cursor;
        }
    }
}

static void format_duration(uint32_t seconds, char *text, size_t size)
{
    snprintf(text, size, "%02u:%02u",
             (unsigned)(seconds / 60u), (unsigned)(seconds % 60u));
}

static void draw_header(uint8_t page)
{
    display_clear(DISPLAY_RGB565(255, 241, 219));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_WORK_CENTER), DISPLAY_YELLOW, 1);
    char count[8];
    snprintf(count, sizeof(count), "%u/%u", page + 1u,
             WORK_CENTER_PAGE_COUNT);
    display_text_right(231, 6, count, DISPLAY_MINT, 1);

    static const i18n_key_t tabs[WORK_CENTER_PAGE_COUNT] = {
        I18N_WORK_OVERVIEW, I18N_WORK_SCHEDULE, I18N_WORK_PAYROLL,
    };
    for (uint8_t i = 0; i < WORK_CENTER_PAGE_COUNT; ++i) {
        int x = 8 + i * 76;
        bool selected = i == page;
        display_round_rect(x, 33, 72, 20, 5,
                           selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_text_center(x + 36, 37, i18n_text(tabs[i]),
                            selected ? DISPLAY_NAVY : DISPLAY_PURPLE, 1);
        if (selected) {
            display_fill_circle(x + 36, 54, 2, DISPLAY_ORANGE);
        }
    }
}

static i18n_key_t readiness_key(const ui_view_t *view,
                                work_readiness_t readiness)
{
    if (view->travel != NULL && view->travel->active) {
        return I18N_TRAVELING;
    }
    if (view->travel != NULL &&
        view->travel->report_ready != TRAVEL_REPORT_NONE) {
        return I18N_TRAVEL_REPORT_FIRST;
    }
    switch (readiness) {
    case WORK_READY:
        return I18N_WORK_READY;
    case WORK_READY_BUSY:
        return view->work->status == WORK_STATUS_REPORT
                   ? I18N_WORK_REPORT : I18N_WORKING;
    case WORK_READY_CAREER_LOCKED:
        return I18N_WORK_LOCKED;
    case WORK_READY_IDLE_MODE:
        return I18N_IDLE_MODE;
    case WORK_READY_NOT_SCHEDULED:
        return I18N_REST_DAY;
    case WORK_READY_OUTSIDE_WINDOW:
        return I18N_WORK_WINDOW_CLOSED;
    case WORK_READY_ALREADY_DONE:
        return I18N_WORK_DONE_TODAY;
    case WORK_READY_CONDITION:
        return I18N_WORK_NOT_READY;
    case WORK_READY_INVALID:
    default:
        return I18N_REFUSED;
    }
}

static void draw_footer_hint(const ui_view_t *view)
{
    char hint[64];
#if APP_COMPACT_INPUT
    snprintf(hint, sizeof(hint), "%s",
             i18n_text(I18N_WORK_CENTER_HINT_COMPACT));
#else
    if (view->work->status == WORK_STATUS_REPORT) {
        snprintf(hint, sizeof(hint), "A %s  B %s",
                 i18n_text(I18N_STATUS_REPORT),
                 i18n_text(I18N_BACK));
    } else if (view->work->status == WORK_STATUS_WORKING ||
               (view->travel != NULL &&
                (view->travel->active ||
                 view->travel->report_ready != TRAVEL_REPORT_NONE))) {
        snprintf(hint, sizeof(hint), "B %s", i18n_text(I18N_BACK));
    } else {
        snprintf(hint, sizeof(hint), "A %s  S %s  B %s",
                 i18n_text(I18N_WORK_START),
                 i18n_text(I18N_WORK_MODE),
                 i18n_text(I18N_BACK));
    }
#endif
    display_text_center(120, 224, hint, DISPLAY_NAVY, 1);
}

static void draw_readiness_line(int y, i18n_key_t label, uint16_t value,
                                uint16_t color)
{
    display_text(14, y, i18n_text(label), DISPLAY_NAVY, 1);
    display_round_rect(99, y + 5, 108, 6, 3, DISPLAY_LIGHT_GRAY);
    int fill = value >= PET_STAT_MAX
                   ? 104 : (int)((uint32_t)value * 104u / PET_STAT_MAX);
    if (fill > 0) {
        display_fill_rect(101, y + 7, fill, 2, color);
    }
    char amount[8];
    snprintf(amount, sizeof(amount), "%u", value);
    display_text_right(230, y, amount, color, 1);
}

static void draw_overview(const ui_view_t *view)
{
    pet_career_t career = pet_career_get(view->pet);
    const work_schedule_t *schedule = work_schedule(career);
    char line[64];
    char timer[12];
    snprintf(line, sizeof(line), "%s  Lv%u",
             ui_career_name(career), pet_career_level(view->pet));
    draw_text_center_wrapped(120, 61, line, DISPLAY_NAVY, 218);

    display_round_rect(8, 80, 224, 84, 6, DISPLAY_WHITE);
    i18n_key_t state;
    uint16_t state_color = DISPLAY_DARK_GREEN;
    time_t epoch = 0;
    bool has_time = time_service_get_epoch(&epoch);
    if (view->work->status == WORK_STATUS_WORKING) {
        format_duration(view->work->remaining_seconds, timer, sizeof(timer));
        snprintf(line, sizeof(line), "%s  %s",
                 i18n_text(I18N_WORKING), timer);
        state_color = DISPLAY_CORAL;
    } else if (view->work->status == WORK_STATUS_REPORT) {
        snprintf(line, sizeof(line), "%s  +%u", i18n_text(I18N_WORK_REPORT),
                 view->work->last_salary);
        state_color = DISPLAY_ORANGE;
    } else {
        state = view->work->auto_work ? I18N_WORK_MODE : I18N_IDLE_MODE;
        snprintf(line, sizeof(line), "%s  %s  %02u:00",
                 i18n_text(state),
                 schedule != NULL && has_time &&
                         work_is_scheduled_day(career, epoch)
                     ? i18n_text(I18N_WORKDAY)
                     : i18n_text(I18N_REST_DAY),
                 schedule != NULL ? schedule->start_hour : 0u);
    }
    draw_text_center_wrapped(120, 82, line, state_color, 212);

    struct tm local_time;
    bool has_local_time = time_service_get_local_tm(&local_time);
    int next_day = has_time && has_local_time
                       ? work_next_scheduled_day_offset(
                             view->work, career, epoch, &local_time)
                       : -1;
    if (!has_time) {
        draw_text_center_wrapped(120, 103, i18n_text(I18N_WORK_TIME_SYNC),
                                 DISPLAY_CORAL, 212);
    } else if (next_day >= 0) {
        const char *day = next_day == 0 ? i18n_text(I18N_WORK_TODAY) :
                          next_day == 1 ? i18n_text(I18N_WORK_TOMORROW) :
                          NULL;
        if (day != NULL) {
            snprintf(line, sizeof(line), "%s  %s  %02u:00",
                     i18n_text(I18N_WORK_NEXT_SHIFT), day,
                     schedule != NULL ? schedule->start_hour : 0u);
        } else {
            char later[24];
            snprintf(later, sizeof(later),
                     i18n_text(I18N_WORK_DAYS_LATER), next_day);
            snprintf(line, sizeof(line), "%s  %s  %02u:00",
                     i18n_text(I18N_WORK_NEXT_SHIFT), later,
                     schedule != NULL ? schedule->start_hour : 0u);
        }
        draw_text_center_wrapped(120, 103, line, DISPLAY_PURPLE, 212);
    } else {
        draw_text_center_wrapped(120, 103, i18n_text(I18N_WORK_LOCKED),
                                 DISPLAY_GRAY, 212);
    }

    work_readiness_t readiness =
        has_time && has_local_time
            ? work_check_start(view->work, view->pet, career, epoch,
                               &local_time)
            : WORK_READY_INVALID;
    i18n_key_t reason = readiness_key(view, readiness);
    bool ready = reason == I18N_WORK_READY;
    snprintf(line, sizeof(line), "%s: %s",
             i18n_text(I18N_WORK_READINESS), i18n_text(reason));
    draw_text_center_wrapped(120, 125, line,
                             ready ? DISPLAY_DARK_GREEN : DISPLAY_CORAL,
                             218);

    draw_readiness_line(167, I18N_HUNGER, view->pet->hunger,
                        DISPLAY_ORANGE);
    draw_readiness_line(184, I18N_ENERGY, view->pet->energy,
                        DISPLAY_YELLOW);
    draw_readiness_line(201, I18N_HYGIENE, view->pet->hygiene,
                        DISPLAY_SKY);
    draw_footer_hint(view);
}

static void draw_schedule(const ui_view_t *view)
{
    pet_career_t career = pet_career_get(view->pet);
    const work_schedule_t *schedule = work_schedule(career);
    time_t epoch = 0;
    bool has_time = time_service_get_epoch(&epoch);
    char line[64];

    if (!has_time || career == PET_CAREER_NONE || schedule == NULL) {
        display_round_rect(12, 82, 216, 78, 8, DISPLAY_WHITE);
        draw_text_center_wrapped(
            120, 98,
            i18n_text(!has_time ? I18N_WORK_TIME_SYNC : I18N_WORK_LOCKED),
            DISPLAY_CORAL, 204);
        draw_text_center_wrapped(120, 128,
                                 i18n_text(I18N_CAREER_NONE_DESC),
                                 DISPLAY_GRAY, 204);
        draw_footer_hint(view);
        return;
    }

    for (uint8_t day = 0; day < 7; ++day) {
        int x = 9 + day * 32;
        bool workday = work_is_scheduled_day(career, epoch + day * 86400);
        uint16_t color = workday ? DISPLAY_GREEN : DISPLAY_GRAY;
        display_round_rect(x, 68, 29, 39, 5, workday ? DISPLAY_MINT
                                                      : DISPLAY_LIGHT_GRAY);
        time_t candidate = epoch + day * 86400;
        struct tm day_time;
        if (localtime_r(&candidate, &day_time) != NULL) {
            char date[10];
            snprintf(date, sizeof(date), "%u/%u",
                     (unsigned)(day_time.tm_mon + 1),
                     (unsigned)day_time.tm_mday);
            display_text_center(x + 14, 72, date, DISPLAY_NAVY, 1);
        }
        display_text_center(
            x + 14, 88,
            i18n_text(workday ? I18N_WORKDAY_SHORT : I18N_REST_DAY_SHORT),
            color, 1);
    }

    snprintf(line, sizeof(line), "%s %u  %s %u",
             i18n_text(I18N_WORKDAY), schedule->work_days,
             i18n_text(I18N_REST_DAY), schedule->rest_days);
    draw_text_center_wrapped(120, 119, line, DISPLAY_NAVY, 218);
    snprintf(line, sizeof(line), "%s  %02u:00",
             i18n_text(I18N_WORK_START), schedule->start_hour);
    display_text_center(120, 145, line, DISPLAY_DARK_GREEN, 1);
    snprintf(line, sizeof(line), "%s  %u %s",
             i18n_text(I18N_WORK_DURATION), schedule->duration_minutes,
             i18n_text(I18N_MINUTE_SHORT));
    display_text_center(120, 166, line, DISPLAY_BLUE, 1);

    struct tm local_time;
    int next_day = time_service_get_local_tm(&local_time)
                       ? work_next_scheduled_day_offset(
                             view->work, career, epoch, &local_time)
                       : -1;
    const char *day_text = next_day == 0 ? i18n_text(I18N_WORK_TODAY) :
                           next_day == 1 ? i18n_text(I18N_WORK_TOMORROW) :
                           NULL;
    if (day_text != NULL) {
        snprintf(line, sizeof(line), "%s  %s",
                 i18n_text(I18N_WORK_NEXT_SHIFT), day_text);
    } else {
        char later[24];
        snprintf(later, sizeof(later),
                 i18n_text(I18N_WORK_DAYS_LATER),
                 next_day > 0 ? (unsigned)next_day : 0u);
        snprintf(line, sizeof(line), "%s  %s",
                 i18n_text(I18N_WORK_NEXT_SHIFT), later);
    }
    draw_text_center_wrapped(120, 186, line, DISPLAY_PURPLE, 218);
    draw_footer_hint(view);
}

static void draw_payroll(const ui_view_t *view)
{
    pet_career_t career = (pet_career_t)view->work->last_career;
    char line[64];

    if (view->work->status == WORK_STATUS_REPORT) {
        display_round_rect(8, 58, 224, 18, 5, DISPLAY_GREEN);
        display_text_center(120, 59, i18n_text(I18N_WORK_REPORT),
                            DISPLAY_WHITE, 1);
    }

    snprintf(line, sizeof(line), "%s +%u  %s",
             i18n_text(I18N_SALARY), view->work->last_salary,
             ui_career_name(career));
    draw_text_center_wrapped(
        120, view->work->status == WORK_STATUS_REPORT ? 79 : 70,
        line, DISPLAY_ORANGE, 218);

    snprintf(line, sizeof(line), "%s %u  %s +%u  %s +%u",
             i18n_text(I18N_WORK_BASE_SALARY),
             view->work->last_base_salary,
             i18n_text(I18N_CAREER_BONUS),
             view->work->last_career_bonus,
             i18n_text(I18N_WORK_PERFORMANCE_BONUS),
             view->work->last_performance_bonus);
    draw_text_center_wrapped(
        120, view->work->status == WORK_STATUS_REPORT ? 99 : 94,
        line, DISPLAY_NAVY, 218);

    int y = view->work->status == WORK_STATUS_REPORT ? 136 : 132;
    snprintf(line, sizeof(line), "%s  %u",
             i18n_text(I18N_WORK_TOTAL_SHIFTS), view->work->shifts_completed);
    draw_text_center_wrapped(120, y, line, DISPLAY_DARK_GREEN, 218);
    snprintf(line, sizeof(line), "%s  %u",
             i18n_text(I18N_WORK_TOTAL_SALARY), view->work->total_salary);
    draw_text_center_wrapped(120, y + 17, line, DISPLAY_PURPLE, 218);
    snprintf(line, sizeof(line), "%s  %u%%",
             i18n_text(I18N_WORK_LAST_PERFORMANCE), view->work->performance);
    draw_text_center_wrapped(120, y + 34, line, DISPLAY_BLUE, 218);
    snprintf(line, sizeof(line), "%s  H-120 E-160 C-100 M+40",
             i18n_text(I18N_WORK_COST));
    draw_text_center_wrapped(120, y + 51, line, DISPLAY_CORAL, 218);
    draw_footer_hint(view);
}

void ui_draw_work_center(const ui_view_t *view, uint8_t page)
{
    if (view == NULL || view->pet == NULL || view->work == NULL) {
        return;
    }
    if (page >= WORK_CENTER_PAGE_COUNT) {
        page = 0;
    }
    draw_header(page);
    if (page == 0) {
        draw_overview(view);
    } else if (page == 1) {
        draw_schedule(view);
    } else {
        draw_payroll(view);
    }
}
