#include "diary_ui.h"

#include <stdio.h>
#include <string.h>

#include "display.h"
#include "i18n.h"
#include "time_service.h"

void diary_ui_draw(const ui_view_t *view, const char *text)
{
    (void)view;
    display_clear(DISPLAY_CREAM);
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_DIARY), DISPLAY_YELLOW, 1);

    struct tm local_time;
    char date[32] = "";
    if (time_service_get_local_tm(&local_time)) {
        snprintf(date, sizeof(date), "%04d-%02d-%02d",
                 local_time.tm_year + 1900, local_time.tm_mon + 1,
                 local_time.tm_mday);
        display_text_right(232, 7, date, DISPLAY_WHITE, 1);
    }

    display_round_rect(10, 39, 220, 172, 7, DISPLAY_WHITE);
    display_rect(12, 41, 216, 168, DISPLAY_LIGHT_GRAY);
    display_fill_rect(22, 50, 4, 146, DISPLAY_PINK);

    char copy[384];
    snprintf(copy, sizeof(copy), "%s", text != NULL ? text : "");
    char *line = copy;
    for (uint8_t i = 0; i < 5 && line != NULL; ++i) {
        char *next = strchr(line, '\n');
        if (next != NULL) {
            *next = '\0';
            ++next;
        }
        display_text(34, 52 + i * 25, line, DISPLAY_NAVY, 1);
        line = next;
    }
    display_text_center(120, 220,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_DIARY_HINT_COMPACT
                                      : I18N_DIARY_HINT),
                        DISPLAY_PURPLE, 1);
}
