#include "ui.h"

#include "display.h"

void ui_draw_compact_menu(const ui_view_t *view)
{
    if (view == NULL) {
        return;
    }
    ui_compact_menu_context_t context =
        (ui_compact_menu_context_t)view->compact_menu_context;
    uint8_t count = ui_compact_menu_option_count(context);
    int panel_height = count == 3u ? 158 : 126;
    int panel_y = (DISPLAY_HEIGHT - panel_height) / 2;
    display_overlay_blend(DISPLAY_NAVY, 170);
    display_round_rect(24, panel_y, 192, panel_height, 8, DISPLAY_WHITE);
    display_text_center(120, panel_y + 12,
                        ui_compact_menu_title(context),
                        DISPLAY_NAVY, 2);

    for (uint8_t i = 0; i < count; ++i) {
        bool selected = view->compact_menu_index == i;
        int y = panel_y + 45 + i * 29;
        if (selected) {
            display_round_rect(42, y - 3, 156, 25, 5, DISPLAY_YELLOW);
        }
        display_round_rect(46, y, 148, 19, 4,
                           selected ? DISPLAY_NAVY : DISPLAY_LIGHT_GRAY);
        display_text_center(120, y + 3,
                            ui_compact_menu_option(context, i),
                            selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
    }
    display_text_center(120, panel_y + panel_height - 18,
                        i18n_text(I18N_COMPACT_MENU_HINT),
                        DISPLAY_NAVY, 1);
}
