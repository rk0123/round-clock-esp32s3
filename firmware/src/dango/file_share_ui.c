#include "file_share_ui.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

void file_share_ui_draw(bool active, const char *url,
                        const char *hotspot_ssid, const char *hotspot_password)
{
    display_clear(DISPLAY_RGB565(205, 244, 255));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_FILE_SHARE),
                 DISPLAY_YELLOW, 1);
    display_text_right(230, 7,
                       i18n_text(active ? I18N_ON : I18N_OFF),
                       active ? DISPLAY_GREEN : DISPLAY_CORAL, 1);

    display_round_rect(18, 48, 204, 73, 8, DISPLAY_WHITE);
    display_text(30, 59, i18n_text(I18N_FILE_URL),
                 DISPLAY_ORANGE, 1);
    display_text_center(120, 77, url != NULL && url[0] != '\0'
                                  ? url : "waiting...",
                        DISPLAY_NAVY, 1);
    display_text_center(120, 101, "SD  /  Internal FS",
                        DISPLAY_GRAY, 1);

    if (hotspot_ssid != NULL && hotspot_ssid[0] != '\0') {
        display_round_rect(18, 130, 204, 55, 8, DISPLAY_CREAM);
        char line[64];
        snprintf(line, sizeof(line), "%s %s",
                 i18n_text(I18N_HOTSPOT), hotspot_ssid);
        display_text_center(120, 141, line, DISPLAY_NAVY, 1);
        snprintf(line, sizeof(line), "%s  %s",
                 i18n_text(I18N_PASSWORD), hotspot_password);
        display_text_center(120, 163, line, DISPLAY_NAVY, 1);
    } else {
        display_round_rect(18, 130, 204, 55, 8, DISPLAY_MINT);
        display_text_center(120, 146, i18n_text(I18N_WIFI_LINKING),
                            DISPLAY_NAVY, 1);
        display_text_center(120, 166, url != NULL ? url : "",
                            DISPLAY_DARK_GREEN, 1);
    }

    display_text_center(120, 197,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_FILE_SHARE_HINT_COMPACT
                                      : I18N_FILE_SHARE_HINT),
                        DISPLAY_NAVY, 1);
    display_round_rect(57, 218, 126, 18, 5, DISPLAY_NAVY);
    display_text_center(120, 220,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_TRAVEL_BACK_HINT_COMPACT
                                      : I18N_MENU_HINT),
                        DISPLAY_WHITE, 1);
}
