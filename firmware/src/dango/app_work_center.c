#include "app_internal.h"

#include <stddef.h>

#include "audio.h"
#include "time_service.h"

#define WORK_CENTER_PAGE_COUNT 3

static uint8_t s_work_center_page;

static bool work_center_career_ready(void)
{
    return s_pet_count > 0 &&
           pet_career_get(&s_pet) != PET_CAREER_NONE &&
           pet_career_level(&s_pet) >= 5 &&
           s_pet.stage >= PET_STAGE_ADULT;
}

void app_open_work_center(void)
{
    if (s_pet_count == 0) {
        return;
    }
    s_work_center_page = 0;
    s_screen = APP_SCREEN_WORK_CENTER;
    audio_play(AUDIO_FX_CONFIRM);
}

static void toggle_work_mode(void)
{
    if (s_work.status == WORK_STATUS_WORKING) {
        app_show_toast(i18n_text(I18N_WORKING), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_work.status == WORK_STATUS_REPORT) {
        app_show_toast(i18n_text(I18N_WORK_REPORT), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (!work_center_career_ready()) {
        app_show_toast(i18n_text(I18N_WORK_LOCKED), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    s_work.auto_work = !s_work.auto_work;
    app_save_pet(false);
    app_show_toast(i18n_text(s_work.auto_work
                                 ? I18N_WORK_MODE : I18N_IDLE_MODE),
                   1400);
    audio_play(AUDIO_FX_CONFIRM);
}

static void handle_work_center_action(void)
{
    if (s_work.status == WORK_STATUS_REPORT) {
        work_dismiss_report(&s_work);
        app_save_pet(false);
        app_show_toast(i18n_text(I18N_WORK_REPORT), 1200);
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    if (s_work.status == WORK_STATUS_WORKING) {
        app_show_toast(i18n_text(I18N_WORKING), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_travel.active) {
        app_show_toast(i18n_text(I18N_TRAVELING), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_travel.report_ready != TRAVEL_REPORT_NONE) {
        app_show_toast(i18n_text(I18N_TRAVEL_REPORT_FIRST), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }

    time_t epoch;
    struct tm local_time;
    if (!time_service_get_epoch(&epoch) ||
        !time_service_get_local_tm(&local_time)) {
        app_show_toast(i18n_text(I18N_WORK_TIME_SYNC), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    pet_career_t career = pet_career_get(&s_pet);
    work_readiness_t readiness =
        work_check_start(&s_work, &s_pet, career, epoch, &local_time);
    switch (readiness) {
    case WORK_READY:
        break;
    case WORK_READY_BUSY:
        app_show_toast(i18n_text(s_work.status == WORK_STATUS_REPORT
                                     ? I18N_WORK_REPORT : I18N_WORKING),
                       1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_CAREER_LOCKED:
        app_show_toast(i18n_text(I18N_WORK_LOCKED), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_IDLE_MODE:
        app_show_toast(i18n_text(I18N_IDLE_MODE), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_NOT_SCHEDULED:
        app_show_toast(i18n_text(I18N_REST_DAY), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_OUTSIDE_WINDOW:
        app_show_toast(i18n_text(I18N_WORK_WINDOW_CLOSED), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_ALREADY_DONE:
        app_show_toast(i18n_text(I18N_WORK_DONE_TODAY), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    case WORK_READY_CONDITION:
        app_show_toast(i18n_text(I18N_REST_FIRST), 1500);
        audio_play(AUDIO_FX_ALERT);
        return;
    case WORK_READY_INVALID:
    default:
        app_show_toast(i18n_text(I18N_REFUSED), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }

    work_start_result_t result =
        work_start(&s_work, &s_pet, career, epoch, &local_time);
    switch (result) {
    case WORK_START_OK:
        app_save_pet(false);
        app_show_toast(i18n_text(I18N_WORKING), 1600);
        audio_play(AUDIO_FX_HAPPY);
        break;
    case WORK_START_LOCKED:
        app_show_toast(i18n_text(I18N_WORK_LOCKED), 1600);
        audio_play(AUDIO_FX_CANCEL);
        break;
    case WORK_START_NOT_SCHEDULED:
        app_show_toast(i18n_text(I18N_WORKDAY), 1500);
        audio_play(AUDIO_FX_CANCEL);
        break;
    case WORK_START_BUSY:
        app_show_toast(i18n_text(I18N_WORKING), 1400);
        audio_play(AUDIO_FX_CANCEL);
        break;
    case WORK_START_NOT_READY:
    default:
        app_show_toast(i18n_text(I18N_REST_FIRST), 1500);
        audio_play(AUDIO_FX_ALERT);
        break;
    }
}

void app_handle_work_center(const input_event_t *event)
{
    if (event == NULL) {
        return;
    }
    switch (event->key) {
    case INPUT_KEY_LEFT:
        s_work_center_page =
            s_work_center_page == 0
                ? WORK_CENTER_PAGE_COUNT - 1u : s_work_center_page - 1u;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        s_work_center_page =
            (uint8_t)((s_work_center_page + 1u) % WORK_CENTER_PAGE_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (event->type != INPUT_EVENT_REPEAT) {
            handle_work_center_action();
        }
        break;
    case INPUT_KEY_SELECT:
        if (event->type != INPUT_EVENT_REPEAT) {
            toggle_work_mode();
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

void app_work_center_render(void)
{
    ui_draw_work_center(&s_view, s_work_center_page);
}
