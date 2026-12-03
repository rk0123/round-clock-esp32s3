#include "ui.h"

#include <stdio.h>

#include "display.h"

#define REPORT_PAGE_COUNT 3
#define REPORT_ROWS_PER_PAGE 8
#define REPORT_HEADER_HEIGHT 28

static void draw_report_header(uint8_t page)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, REPORT_HEADER_HEIGHT,
                      DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_TRAVEL_REPORT_STATS),
                 DISPLAY_YELLOW, 1);
    char page_text[12];
    snprintf(page_text, sizeof(page_text), "%u/%u",
             page + 1u, REPORT_PAGE_COUNT);
    display_text_right(231, 6, page_text, DISPLAY_WHITE, 1);
}

static void draw_report_summary(const travel_report_state_t *report)
{
    char line[64];
    display_round_rect(8, 33, 224, 103, 7, DISPLAY_WHITE);
    display_text(18, 44, i18n_text(I18N_TRAVEL_REPORT_UNREAD),
                 DISPLAY_NAVY, 1);
    snprintf(line, sizeof(line), "x%u", report->trips);
    display_text_right(221, 44, line, DISPLAY_CORAL, 1);

    snprintf(line, sizeof(line), "%s %lu", i18n_text(I18N_COINS),
             (unsigned long)report->coins);
    display_text(18, 67, line, DISPLAY_ORANGE, 1);

    snprintf(line, sizeof(line), "%s %s%u %s%u",
             i18n_text(I18N_PHOTO),
             i18n_text(I18N_TRAVEL_REPORT_NEW), report->new_photos,
             i18n_text(I18N_TRAVEL_REPORT_REPEAT),
             report->duplicate_photos);
    display_text(18, 89, line, DISPLAY_PURPLE, 1);

    snprintf(line, sizeof(line), "%s %s%u %s%u",
             i18n_text(I18N_SOUVENIR),
             i18n_text(I18N_TRAVEL_REPORT_NEW), report->new_souvenirs,
             i18n_text(I18N_TRAVEL_REPORT_REPEAT),
             report->duplicate_souvenirs);
    display_text(18, 111, line, DISPLAY_DARK_GREEN, 1);

    snprintf(line, sizeof(line), "%s %u  %s %u",
             i18n_text(I18N_STAMP_CURRENCY), report->stamps,
             i18n_text(I18N_BADGE_CURRENCY), report->badges);
    display_text_center(120, 151, line, DISPLAY_NAVY, 1);
}

static void draw_destination_page(const travel_report_state_t *report,
                                  uint8_t page)
{
    display_text_center(120, 34,
                        i18n_text(I18N_TRAVEL_REPORT_DESTINATIONS),
                        DISPLAY_NAVY, 1);
    uint8_t first = (uint8_t)((page - 1u) * REPORT_ROWS_PER_PAGE);
    for (uint8_t row = 0; row < REPORT_ROWS_PER_PAGE; ++row) {
        uint8_t destination = (uint8_t)(first + row);
        int y = 51 + row * 19;
        display_round_rect(10, y, 220, 17, 4,
                           row % 2u == 0 ? DISPLAY_WHITE
                                         : DISPLAY_RGB565(235, 247, 255));
        display_text(18, y + 1, ui_travel_region_name(destination),
                     DISPLAY_NAVY, 1);
        char count[12];
        snprintf(count, sizeof(count), "x%u",
                 report->destination_trips[destination]);
        display_text_right(221, y + 1, count,
                           report->destination_trips[destination] > 0
                               ? DISPLAY_CORAL : DISPLAY_GRAY,
                           1);
    }
}

void ui_draw_travel_reports(const ui_view_t *view)
{
    if (view == NULL || view->travel_report == NULL) {
        return;
    }
    const travel_report_state_t *report = view->travel_report;
    uint8_t page = view->travel_report_page < REPORT_PAGE_COUNT
                       ? view->travel_report_page : 0;
    display_clear(DISPLAY_RGB565(217, 244, 255));
    draw_report_header(page);

    if (!travel_report_has_unread(report)) {
        char hint[32];
        display_round_rect(20, 76, 200, 72, 8, DISPLAY_WHITE);
        display_text_center(120, 96,
                            i18n_text(I18N_TRAVEL_REPORT_EMPTY),
                            DISPLAY_NAVY, 1);
        snprintf(hint, sizeof(hint), APP_COMPACT_INPUT
                                         ? "%s"
                                         : "B %s",
                 i18n_text(APP_COMPACT_INPUT
                               ? I18N_TRAVEL_BACK_HINT_COMPACT
                               : I18N_BACK));
        display_text_center(120, 215, hint, DISPLAY_NAVY, 1);
        return;
    }

    if (page == 0) {
        draw_report_summary(report);
    } else {
        draw_destination_page(report, page);
    }

    display_fill_rect(0, 205, DISPLAY_WIDTH, 35, DISPLAY_NAVY);
    display_text_center(120, 209,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_TRAVEL_REPORT_HINT_COMPACT
                                      : I18N_TRAVEL_REPORT_HINT),
                        DISPLAY_WHITE, 1);
}
