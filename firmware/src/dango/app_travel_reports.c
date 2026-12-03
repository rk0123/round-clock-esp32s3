#include "app_internal.h"

#include "audio.h"

#define TRAVEL_REPORT_PAGE_COUNT 3

void app_open_travel_reports(void)
{
    s_view.travel_report_page = 0;
    s_screen = APP_SCREEN_TRAVEL_REPORTS;
    audio_play(AUDIO_FX_CONFIRM);
}

bool app_mark_travel_report_read(void)
{
    if (!travel_report_has_unread(&s_travel_report)) {
        return false;
    }
    travel_report_mark_read(&s_travel_report);
    app_save_pet(true);
    return true;
}

void app_handle_travel_reports(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
        s_view.travel_report_page =
            s_view.travel_report_page == 0
                ? TRAVEL_REPORT_PAGE_COUNT - 1
                : (uint8_t)(s_view.travel_report_page - 1u);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        s_view.travel_report_page =
            (uint8_t)((s_view.travel_report_page + 1u) %
                      TRAVEL_REPORT_PAGE_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_SELECT:
        if (app_mark_travel_report_read()) {
            app_show_toast(i18n_text(I18N_TRAVEL_REPORT_READ), 1600);
        }
        s_screen = APP_SCREEN_TRAVEL;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}
