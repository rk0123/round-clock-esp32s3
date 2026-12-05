#include "ui.h"

#include <stdio.h>

#include "bedding.h"
#include "display.h"
#include "floor_decor.h"
#include "food.h"
#include "i18n.h"
#include "shop_catalog.h"
#include "wall_decor.h"

static const i18n_key_t s_tab_names[SHOP_TAB_COUNT] = {
    I18N_SHOP_TAB_MEAL,
    I18N_SHOP_TAB_SNACK,
    I18N_SHOP_TAB_DRINK,
    I18N_SHOP_TAB_CARE,
    I18N_SHOP_TAB_DECOR,
};

/* Food, bedding and legacy care/accessory items share one read-only shop price API. */
static uint16_t item_price(pet_shop_item_t item)
{
    pet_food_t food;
    if (pet_food_from_shop_item(item, &food)) {
        const pet_food_info_t *info = pet_food_info(food);
        return info != NULL ? info->price : 0;
    }
    pet_bedding_t bedding;
    if (pet_bedding_from_shop_item(item, &bedding)) {
        return pet_bedding_price(bedding);
    }
    pet_floor_decor_t floor_decor;
    if (pet_floor_decor_from_shop_item(item, &floor_decor)) {
        return pet_floor_decor_price(floor_decor);
    }
    pet_wall_decor_t wall_decor;
    if (pet_wall_decor_from_shop_item(item, &wall_decor)) {
        return pet_wall_decor_price(wall_decor);
    }
    return pet_shop_price(item);
}

static void draw_tabs(uint8_t selected, uint32_t now_ms)
{
    for (uint8_t tab = 0; tab < SHOP_TAB_COUNT; ++tab) {
        int x = 2 + tab * 47;
        bool active = tab == selected;
        uint16_t color = active ? DISPLAY_YELLOW : DISPLAY_RGB565(255, 246, 214);
        if (active) {
            display_rect(x, 30, 45, 21, DISPLAY_WHITE);
        }
        display_round_rect(x, 30, 45, 21, 4, color);
        display_text_center(x + 22, 35, i18n_text(s_tab_names[tab]),
                            DISPLAY_NAVY, 1);
        if (active) {
            display_fill_rect(x + 7 + (int)((now_ms / 160u) % 4u),
                              48, 31, 2, DISPLAY_ORANGE);
        }
    }
}

static void draw_item_icon(pet_shop_item_t item, int x, int y,
                           pet_food_t food, pet_bedding_t bedding,
                           pet_floor_decor_t floor_decor,
                           pet_wall_decor_t wall_decor,
                           bool food_item, bool bedding_item,
                           bool floor_item, bool wall_item)
{
    if (food_item) {
        ui_draw_food_icon(food, x, y);
        return;
    }
    if (bedding_item) {
        uint16_t color = DISPLAY_CORAL;
        switch (bedding) {
        case PET_BEDDING_MINT: color = DISPLAY_MINT; break;
        case PET_BEDDING_LAVENDER: color = DISPLAY_PURPLE; break;
        case PET_BEDDING_LEMON: color = DISPLAY_YELLOW; break;
        case PET_BEDDING_SKY: color = DISPLAY_SKY; break;
        case PET_BEDDING_CHERRY: color = DISPLAY_PINK; break;
        case PET_BEDDING_OCEAN: color = DISPLAY_BLUE; break;
        case PET_BEDDING_FOREST: color = DISPLAY_DARK_GREEN; break;
        case PET_BEDDING_GALAXY: color = DISPLAY_NAVY; break;
        case PET_BEDDING_RAINBOW: color = DISPLAY_ORANGE; break;
        default: break;
        }
        display_round_rect(x - 9, y - 7, 18, 15, 4, color);
        display_fill_rect(x - 7, y - 5, 14, 2, DISPLAY_WHITE);
        if (bedding == PET_BEDDING_RAINBOW) {
            display_fill_rect(x - 7, y, 4, 4, DISPLAY_CORAL);
            display_fill_rect(x - 2, y, 4, 4, DISPLAY_YELLOW);
            display_fill_rect(x + 3, y, 4, 4, DISPLAY_MINT);
        }
        return;
    }
    if (floor_item) {
        uint16_t color = DISPLAY_BROWN;
        switch (floor_decor) {
        case PET_FLOOR_DECOR_SAKURA: color = DISPLAY_PINK; break;
        case PET_FLOOR_DECOR_OCEAN_TILE: color = DISPLAY_SKY; break;
        case PET_FLOOR_DECOR_MEADOW_TILE: color = DISPLAY_GREEN; break;
        case PET_FLOOR_DECOR_GALAXY_STONE: color = DISPLAY_NAVY; break;
        case PET_FLOOR_DECOR_CREAM_CHECKER:
            color = DISPLAY_RGB565(247, 188, 164);
            break;
        case PET_FLOOR_DECOR_WARM_BRICK:
            color = DISPLAY_RGB565(211, 119, 88);
            break;
        case PET_FLOOR_DECOR_MOON_MARBLE:
            color = DISPLAY_LIGHT_GRAY;
            break;
        default: break;
        }
        display_round_rect(x - 10, y - 7, 20, 14, 3, color);
        display_fill_rect(x - 10, y - 7, 20, 2, DISPLAY_WHITE);
        display_line(x - 9, y, x + 9, y, DISPLAY_CREAM);
        if (floor_decor == PET_FLOOR_DECOR_OCEAN_TILE ||
            floor_decor == PET_FLOOR_DECOR_MEADOW_TILE) {
            display_line(x - 3, y - 5, x - 3, y + 6, DISPLAY_WHITE);
            display_line(x + 4, y - 5, x + 4, y + 6, DISPLAY_WHITE);
        } else if (floor_decor == PET_FLOOR_DECOR_GALAXY_STONE) {
            display_fill_circle(x - 4, y + 3, 1, DISPLAY_YELLOW);
            display_fill_circle(x + 5, y - 3, 1, DISPLAY_YELLOW);
        } else if (floor_decor == PET_FLOOR_DECOR_CREAM_CHECKER) {
            display_fill_rect(x - 9, y - 3, 6, 5, DISPLAY_CREAM);
            display_fill_rect(x + 3, y + 2, 6, 5, DISPLAY_CREAM);
        } else if (floor_decor == PET_FLOOR_DECOR_WARM_BRICK) {
            display_line(x - 8, y + 3, x + 8, y + 3, DISPLAY_CREAM);
            display_line(x - 1, y - 5, x - 1, y + 6, DISPLAY_CREAM);
        } else if (floor_decor == PET_FLOOR_DECOR_MOON_MARBLE) {
            display_line(x - 7, y - 4, x + 5, y + 5, DISPLAY_GRAY);
            display_line(x + 1, y - 5, x + 8, y, DISPLAY_WHITE);
        }
        return;
    }
    if (wall_item) {
        uint16_t color = DISPLAY_MINT;
        switch (wall_decor) {
        case PET_WALL_DECOR_SAKURA: color = DISPLAY_PINK; break;
        case PET_WALL_DECOR_OCEAN: color = DISPLAY_SKY; break;
        case PET_WALL_DECOR_FOREST: color = DISPLAY_GREEN; break;
        case PET_WALL_DECOR_GALAXY: color = DISPLAY_NAVY; break;
        case PET_WALL_DECOR_CLOUD:
            color = DISPLAY_RGB565(185, 230, 248);
            break;
        case PET_WALL_DECOR_PEACH_STRIPE:
            color = DISPLAY_RGB565(250, 196, 174);
            break;
        case PET_WALL_DECOR_LATTE_BRICK:
            color = DISPLAY_RGB565(239, 214, 187);
            break;
        default: break;
        }
        display_round_rect(x - 10, y - 8, 20, 16, 3, color);
        display_rect(x - 6, y - 5, 6, 6, DISPLAY_WHITE);
        display_fill_rect(x - 10, y + 5, 20, 2, DISPLAY_BROWN);
        if (wall_decor == PET_WALL_DECOR_GALAXY) {
            display_fill_circle(x + 4, y - 3, 1, DISPLAY_YELLOW);
        } else if (wall_decor == PET_WALL_DECOR_CLOUD) {
            display_fill_circle(x + 3, y - 2, 3, DISPLAY_WHITE);
            display_fill_circle(x + 7, y - 1, 2, DISPLAY_WHITE);
        } else if (wall_decor == PET_WALL_DECOR_PEACH_STRIPE) {
            display_fill_rect(x + 1, y - 5, 2, 11, DISPLAY_CREAM);
            display_fill_rect(x + 6, y - 5, 2, 11, DISPLAY_CORAL);
        } else if (wall_decor == PET_WALL_DECOR_LATTE_BRICK) {
            display_line(x - 6, y - 1, x + 8, y - 1,
                         DISPLAY_RGB565(176, 125, 104));
            display_line(x, y - 5, x, y - 1,
                         DISPLAY_RGB565(176, 125, 104));
        }
        return;
    }
    if (item == PET_SHOP_PROTEIN) {
        display_fill_rect(x - 7, y - 2, 14, 6, DISPLAY_ORANGE);
        display_fill_rect(x - 1, y - 9, 3, 18, DISPLAY_NAVY);
    } else if (item == PET_SHOP_SOAP) {
        display_fill_circle(x, y, 8, DISPLAY_SKY);
        display_fill_circle(x - 4, y - 3, 3, DISPLAY_WHITE);
    } else if (item == PET_SHOP_RIBBON) {
        display_fill_circle(x - 5, y, 5, DISPLAY_CORAL);
        display_fill_circle(x + 5, y, 5, DISPLAY_CORAL);
        display_fill_rect(x - 2, y, 5, 4, DISPLAY_ORANGE);
    } else {
        display_line(x - 8, y + 7, x - 3, y - 7, DISPLAY_YELLOW);
        display_line(x - 3, y - 7, x + 2, y + 5, DISPLAY_YELLOW);
        display_line(x + 2, y + 5, x + 7, y - 7, DISPLAY_YELLOW);
        display_line(x + 7, y - 7, x + 10, y + 7, DISPLAY_YELLOW);
    }
}

void ui_draw_shop(const ui_view_t *view)
{
    enum { VISIBLE_ROWS = 4 };
    if (view == NULL || view->pet == NULL || view->food == NULL ||
        view->bedding == NULL || view->floor_decor == NULL ||
        view->wall_decor == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(255, 225, 153));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_SHOP), DISPLAY_YELLOW, 1);
    char line[64];
    snprintf(line, sizeof(line), "%s %u", i18n_text(I18N_COINS),
             view->pet->coins);
    display_text_right(231, 6, line, DISPLAY_WHITE, 1);

    shop_tab_t tab = view->shop_tab < SHOP_TAB_COUNT
                         ? (shop_tab_t)view->shop_tab : SHOP_TAB_MEAL;
    draw_tabs((uint8_t)tab, view->now_ms);
    uint8_t count = shop_tab_item_count(tab);
    uint8_t selected = count > 0 && view->shop_index < count
                           ? view->shop_index : 0;
    int first = selected < VISIBLE_ROWS
                    ? 0 : selected - VISIBLE_ROWS + 1;
    if (first > (int)count - VISIBLE_ROWS) {
        first = count > VISIBLE_ROWS ? count - VISIBLE_ROWS : 0;
    }

    for (int row = 0; row < VISIBLE_ROWS && first + row < count; ++row) {
        uint8_t index = (uint8_t)(first + row);
        pet_shop_item_t item = shop_tab_item_at(tab, index);
        int y = 54 + row * 27;
        bool is_selected =
            index == selected &&
            (!APP_COMPACT_INPUT || view->shop_focus_items);
        pet_food_t food;
        pet_bedding_t bedding;
        pet_floor_decor_t floor_decor = PET_FLOOR_DECOR_WOOD;
        pet_wall_decor_t wall_decor = PET_WALL_DECOR_MINT;
        bool food_item = pet_food_from_shop_item(item, &food);
        bool bedding_item = pet_bedding_from_shop_item(item, &bedding);
        bool floor_item =
            pet_floor_decor_from_shop_item(item, &floor_decor);
        bool wall_item =
            pet_wall_decor_from_shop_item(item, &wall_decor);
        bool bedding_owned =
            bedding_item && pet_bedding_owned(view->bedding, bedding);
        bool bedding_active =
            bedding_item && view->bedding->active == bedding;
        bool floor_owned =
            floor_item && pet_floor_decor_owned(view->floor_decor,
                                                floor_decor);
        bool floor_active =
            floor_item && view->floor_decor->active == floor_decor;
        bool wall_owned =
            wall_item && pet_wall_decor_owned(view->wall_decor, wall_decor);
        bool wall_active =
            wall_item && view->wall_decor->active == wall_decor;
        bool accessory_owned =
            (item == PET_SHOP_RIBBON &&
             (view->pet->accessories & PET_ACCESSORY_RIBBON)) ||
            (item == PET_SHOP_CROWN &&
             (view->pet->accessories & PET_ACCESSORY_CROWN));
        bool decor_owned =
            bedding_owned || floor_owned || wall_owned || accessory_owned;

        if (is_selected) {
            display_round_rect(8, y - 2, 224, 24, 5, DISPLAY_YELLOW);
        }
        display_round_rect(11, y, 218, 20, 4,
                           is_selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_round_rect(14, y + 2, 37, 16, 4,
                           is_selected ? DISPLAY_YELLOW : DISPLAY_PINK);
        draw_item_icon(item, 32, y + 10, food, bedding, floor_decor,
                       wall_decor, food_item, bedding_item, floor_item,
                       wall_item);
        display_text(56, y + 5, ui_shop_item_name(item),
                     is_selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);

        if (food_item) {
            snprintf(line, sizeof(line), "%u x%u", item_price(item),
                     pet_food_stock(view->food, food));
        } else if (bedding_active || floor_active || wall_active) {
            snprintf(line, sizeof(line), "%s", i18n_text(I18N_IN_USE));
        } else if (bedding_owned || floor_owned || wall_owned) {
            snprintf(line, sizeof(line), "%s", i18n_text(I18N_USE));
        } else if (accessory_owned) {
            snprintf(line, sizeof(line), "%s", i18n_text(I18N_OWNED));
        } else {
            snprintf(line, sizeof(line), "%u", item_price(item));
        }
        uint16_t detail_color;
        if (is_selected) {
            detail_color = food_item ? DISPLAY_MINT :
                           decor_owned
                               ? DISPLAY_MINT : DISPLAY_YELLOW;
        } else {
            detail_color = food_item
                               ? (view->pet->coins >= item_price(item)
                                      ? DISPLAY_DARK_GREEN : DISPLAY_CORAL)
                           : decor_owned
                               ? DISPLAY_GREEN : DISPLAY_ORANGE;
        }
        display_text_right(224, y + 3, line, detail_color, 1);
    }

    pet_shop_item_t selected_item =
        shop_tab_item_at(tab, selected);
    pet_food_t selected_food;
    pet_bedding_t selected_bedding;
    pet_floor_decor_t selected_floor_decor = PET_FLOOR_DECOR_WOOD;
    pet_wall_decor_t selected_wall_decor = PET_WALL_DECOR_MINT;
    bool food_item =
        pet_food_from_shop_item(selected_item, &selected_food);
    bool bedding_item =
        pet_bedding_from_shop_item(selected_item, &selected_bedding);
    bool floor_item =
        pet_floor_decor_from_shop_item(selected_item, &selected_floor_decor);
    bool wall_item =
        pet_wall_decor_from_shop_item(selected_item, &selected_wall_decor);
    bool selected_decor_owned =
        (bedding_item &&
         pet_bedding_owned(view->bedding, selected_bedding)) ||
        (floor_item &&
         pet_floor_decor_owned(view->floor_decor, selected_floor_decor)) ||
        (wall_item &&
         pet_wall_decor_owned(view->wall_decor, selected_wall_decor));
    bool selected_decor_active =
        (bedding_item && view->bedding->active == selected_bedding) ||
        (floor_item &&
         view->floor_decor->active == selected_floor_decor) ||
        (wall_item &&
         view->wall_decor->active == selected_wall_decor);
    i18n_key_t selected_decor_state =
        selected_decor_active ? I18N_IN_USE :
        selected_decor_owned ? I18N_USE :
        bedding_item ? I18N_DESC_BLANKET :
        floor_item ? I18N_DESC_FLOOR_DECOR : I18N_DESC_WALL_DECOR;
    // v3.9：卡片加高 46 → 52，效果拆成两行 —— 三行 16px 中文才装得下，
    // 原来第三行压在卡片下边上（中文字模比上游 ASCII 高 4~6px）。
    display_round_rect(10, 164, 220, 54, 6, DISPLAY_CREAM);
    if (food_item) {
        const pet_food_info_t *info = pet_food_info(selected_food);
        ui_format_food_effects(selected_food, line, sizeof(line));
        display_text_center(120, 167, line, DISPLAY_DARK_GREEN, 1);
        ui_format_food_effects_extra(selected_food, line, sizeof(line));
        display_text_center(120, 184, line, DISPLAY_DARK_GREEN, 1);
        snprintf(line, sizeof(line), "%s %u  %s %u",
                 i18n_text(I18N_FOOD_STOCK),
                 pet_food_stock(view->food, selected_food),
                 i18n_text(I18N_COINS),
                 info != NULL ? info->price : 0);
        display_text_center(120, 201, line, DISPLAY_NAVY, 1);
    } else if (bedding_item || floor_item || wall_item) {
        display_text_center(120, 172,
                            ui_shop_item_name(selected_item),
                            DISPLAY_PURPLE, 1);
        display_text_center(120, 190,
                            i18n_text(selected_decor_state),
                            DISPLAY_NAVY, 1);
    } else {
        display_text_center(120, 172,
                            ui_shop_item_description(selected_item),
                            DISPLAY_NAVY, 1);
        display_text_center(120, 190,
                            i18n_text(I18N_BUY), DISPLAY_PURPLE, 1);
    }
    display_text_center(
        120, 221,
        i18n_text(APP_COMPACT_INPUT
                      ? (view->shop_focus_items
                             ? I18N_SHOP_COMPACT_ITEM_HINT
                             : I18N_SHOP_COMPACT_CATEGORY_HINT)
                      : I18N_SHOP_TAB_HINT),
                        DISPLAY_NAVY, 1);
#if !APP_COMPACT_INPUT
    display_text_center(120, 228, i18n_text(I18N_MENU_HINT),
                        DISPLAY_NAVY, 1);
#endif
}
