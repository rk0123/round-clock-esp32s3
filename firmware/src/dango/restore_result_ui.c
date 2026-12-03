#include "ui.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

static void draw_result_icon(int center_x, int center_y, bool success)
{
    uint16_t color = success ? DISPLAY_GREEN : DISPLAY_CORAL;
    display_fill_circle(center_x, center_y, 27, color);
    display_fill_circle(center_x, center_y, 21, DISPLAY_WHITE);
    if (success) {
        display_line(center_x - 13, center_y, center_x - 3, center_y + 11,
                     DISPLAY_GREEN);
        display_line(center_x - 4, center_y + 11, center_x + 16,
                     center_y - 13, DISPLAY_GREEN);
        display_line(center_x - 12, center_y + 1, center_x - 3, center_y + 12,
                     DISPLAY_GREEN);
        display_line(center_x - 3, center_y + 12, center_x + 17,
                     center_y - 12, DISPLAY_GREEN);
    } else {
        display_line(center_x - 13, center_y - 13, center_x + 13,
                     center_y + 13, DISPLAY_CORAL);
        display_line(center_x + 13, center_y - 13, center_x - 13,
                     center_y + 13, DISPLAY_CORAL);
        display_line(center_x - 12, center_y - 14, center_x + 14,
                     center_y + 12, DISPLAY_CORAL);
        display_line(center_x + 14, center_y - 14, center_x - 12,
                     center_y + 12, DISPLAY_CORAL);
    }
}

void ui_draw_restore_result(const ui_view_t *view, bool success,
                            uint8_t seconds)
{
    uint16_t background =
        success ? DISPLAY_RGB565(221, 247, 229)
                : DISPLAY_RGB565(255, 225, 218);
    display_clear(background);
    for (int i = 0; i < 18; ++i) {
        int x = (i * 53 + (int)(view->now_ms / 90u)) % DISPLAY_WIDTH;
        int y = (i * 31 + (int)(view->now_ms / 120u)) % DISPLAY_HEIGHT;
        display_fill_rect(x, y, 2, 2,
                          success ? DISPLAY_MINT : DISPLAY_YELLOW);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text_center(120, 7, i18n_text(I18N_SD_LOAD), DISPLAY_YELLOW, 1);

    display_round_rect(18, 43, 204, 169, 10, DISPLAY_WHITE);
    display_rect(20, 45, 200, 165,
                 success ? DISPLAY_GREEN : DISPLAY_CORAL);
    draw_result_icon(120, 78, success);
    display_text_center(
        120, 113,
        i18n_text(success ? I18N_RESTORE_SUCCESS : I18N_RESTORE_FAILED),
        success ? DISPLAY_DARK_GREEN : DISPLAY_CORAL, 1);

    if (success) {
        display_text_center(120, 137, i18n_text(I18N_RESTARTING),
                            DISPLAY_NAVY, 1);
        char countdown[16];
        snprintf(countdown, sizeof(countdown), "%us", seconds);
        display_round_rect(91, 151, 58, 29, 7, DISPLAY_YELLOW);
        display_text_center(120, 158, countdown, DISPLAY_NAVY, 1);
        display_text_center(120, 190,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_RESTART_HINT_COMPACT
                                          : I18N_RESTART_HINT),
                            DISPLAY_PURPLE, 1);
    } else {
        display_text_center(120, 141, i18n_text(I18N_RESTORE_FAILED_DETAIL),
                            DISPLAY_NAVY, 1);
        display_text_center(120, 178, i18n_text(I18N_PRESS_ANY_KEY),
                            DISPLAY_PURPLE, 1);
    }
}
