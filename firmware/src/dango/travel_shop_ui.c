#include "ui.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "travel_shop.h"

void ui_draw_travel_shop(const ui_view_t *view)
{
    if (view == NULL || view->travel == NULL) {
        return;
    }

    enum { HEADER_HEIGHT = 36, VISIBLE_ROWS = 5 };
    static const char *const item_zh[TRAVEL_SHOP_ITEM_COUNT] = {
        "木质相框", "云朵相框", "樱花相框", "旅行镜头",
        "莓果补给", "旅行时钟", "纪念品柜", "月光晶", "日历挂件",
    };
    static const char *const item_en[TRAVEL_SHOP_ITEM_COUNT] = {
        "WOOD FRAME", "CLOUD FRAME", "SAKURA FRAME", "TRAVEL LENS",
        "BERRY SUPPLY", "TRAVEL CLOCK", "CURIO CABINET", "MOON CRYSTAL",
        "TRAVEL CALENDAR",
    };
    static const char *const desc_zh[TRAVEL_SHOP_ITEM_COUNT] = {
        "照片木质边框", "照片云朵边框",
        "照片樱花边框", "提高新照片概率",
        "恢复 120 精力", "主页指针时钟",
        "房间陈列柜", "灵兽志修复材料", "主页真实日期",
    };
    static const char *const desc_en[TRAVEL_SHOP_ITEM_COUNT] = {
        "Wood photo frame", "Cloud photo frame",
        "Sakura photo frame", "Boosts new photo odds",
        "Restore 120 energy", "Analog room clock",
        "Room display cabinet", "Repairs the special weapon",
        "Wall calendar with local date",
    };

    display_clear(DISPLAY_RGB565(255, 239, 211));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 3, i18n_text(I18N_TRAVEL_SHOP),
                 DISPLAY_YELLOW, 1);

    char line[48];
    // v3.9：货币原来单独占一行（y=18，16px 字模压出 28 高的标题栏）。
    // 中文比英文窄不了多少，干脆并到标题行右侧，标题栏里干净、列表也不用让行。
    snprintf(line, sizeof(line), "%s %u %s %u",
             i18n_text(I18N_STAMP_CURRENCY),
             view->travel->memory_stamps,
             i18n_text(I18N_BADGE_CURRENCY),
             view->travel->travel_badges);
    display_text_right(231, 3, line, DISPLAY_MINT, 1);

    uint8_t selected = view->travel_shop_index < TRAVEL_SHOP_ITEM_COUNT
                           ? view->travel_shop_index : 0;
    int first = selected < VISIBLE_ROWS / 2
                    ? 0 : selected - VISIBLE_ROWS / 2;
    if (first > TRAVEL_SHOP_ITEM_COUNT - VISIBLE_ROWS) {
        first = TRAVEL_SHOP_ITEM_COUNT - VISIBLE_ROWS;
    }

    for (int row = 0; row < VISIBLE_ROWS; ++row) {
        uint8_t index = (uint8_t)(first + row);
        int y = 41 + row * 29;
        bool is_selected = index == selected;
        bool owned = travel_shop_owned(
            view->travel, (travel_shop_item_t)index);
        bool frame_item =
            travel_shop_is_frame((travel_shop_item_t)index);
        bool wall_item =
            travel_shop_is_wall_decor((travel_shop_item_t)index);
        bool active_item =
            (frame_item &&
             travel_shop_selected_frame(view->travel) ==
                 (travel_shop_item_t)index) ||
            (wall_item &&
             travel_shop_selected_wall_decor(view->travel) ==
                 (travel_shop_item_t)index);
        bool repeatable = index == TRAVEL_SHOP_BERRY ||
                          index == TRAVEL_SHOP_MOON_CRYSTAL;
        travel_shop_currency_t currency =
            travel_shop_currency((travel_shop_item_t)index);
        uint16_t color = currency == TRAVEL_SHOP_CURRENCY_STAMP
                             ? DISPLAY_BLUE : DISPLAY_CORAL;

        if (is_selected) {
            display_round_rect(12, y - 2, 216, 27, 5, DISPLAY_YELLOW);
        }
        display_round_rect(16, y, 42, 22, 4, color);
        const char *currency_mark =
            currency == TRAVEL_SHOP_CURRENCY_STAMP
                ? (i18n_language() == APP_LANGUAGE_ZH ? "邮" : "S")
                : (i18n_language() == APP_LANGUAGE_ZH ? "徽" : "B");
        display_text_center(37, y + 3, currency_mark,
                            DISPLAY_WHITE, 1);
        display_text(64, y + 3,
                     i18n_language() == APP_LANGUAGE_ZH
                         ? item_zh[index] : item_en[index],
                     DISPLAY_NAVY, 1);
        if (active_item) {
            display_text_right(216, y + 3, i18n_text(I18N_IN_USE),
                               DISPLAY_DARK_GREEN, 1);
        } else if (owned && (frame_item || wall_item)) {
            display_text_right(216, y + 3, i18n_text(I18N_USE),
                               DISPLAY_BLUE, 1);
        } else if (owned && !repeatable) {
            display_text_right(216, y + 3, i18n_text(I18N_OWNED),
                               DISPLAY_DARK_GREEN, 1);
        } else {
            snprintf(line, sizeof(line), "%u",
                     travel_shop_price((travel_shop_item_t)index));
            display_text_right(216, y + 3, line, color, 1);
        }
    }

    display_round_rect(18, 193, 204, 26, 5, DISPLAY_CREAM);
    display_text_center(120, 198,
                        i18n_language() == APP_LANGUAGE_ZH
                            ? desc_zh[selected] : desc_en[selected],
                        DISPLAY_NAVY, 1);
    display_text_center(120, 226,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_TRAVEL_SHOP_HINT_COMPACT
                                      : I18N_MENU_HINT),
                        DISPLAY_NAVY, 1);
}
