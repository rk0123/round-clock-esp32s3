#include "farm_ui.h"

#include <stdio.h>
#include <string.h>

#include "display.h"
#include "farm_kitchen.h"
#include "i18n.h"
#include "ui.h"

#define FARM_HEADER_HEIGHT 24
#define FARM_PLOT_WIDTH 108
#define FARM_PLOT_HEIGHT 34
#define FARM_TEXT_SCALE 1

static size_t utf8_character_size(uint8_t first)
{
    if ((first & 0x80u) == 0) {
        return 1;
    }
    if ((first & 0xE0u) == 0xC0u) {
        return 2;
    }
    if ((first & 0xF0u) == 0xE0u) {
        return 3;
    }
    return 4;
}

static void draw_text_limited(int x, int y, const char *text,
                              uint16_t color, int max_width)
{
    if (text == NULL || max_width <= 0) {
        return;
    }
    if (display_text_width(text, FARM_TEXT_SCALE) <= max_width) {
        display_text(x, y, text, color, FARM_TEXT_SCALE);
        return;
    }
    char limited[64];
    size_t used = 0;
    size_t cursor = 0;
    const int ellipsis_width = display_text_width("...", FARM_TEXT_SCALE);
    while (text[cursor] != '\0' && used + 5 < sizeof(limited)) {
        size_t bytes = utf8_character_size((uint8_t)text[cursor]);
        if (bytes == 0 || cursor + bytes >= sizeof(limited)) {
            break;
        }
        memcpy(&limited[used], &text[cursor], bytes);
        limited[used + bytes] = '\0';
        if (display_text_width(limited, FARM_TEXT_SCALE) + ellipsis_width >
            max_width) {
            limited[used] = '\0';
            break;
        }
        used += bytes;
        cursor += bytes;
    }
    snprintf(&limited[used], sizeof(limited) - used, "...");
    display_text(x, y, limited, color, FARM_TEXT_SCALE);
}

static uint16_t crop_color(farm_crop_t crop)
{
    static const uint16_t colors[] = {
        DISPLAY_GREEN,
        DISPLAY_SKY,
        DISPLAY_CORAL,
        DISPLAY_YELLOW,
        DISPLAY_ORANGE,
        DISPLAY_PURPLE,
        DISPLAY_PINK,
        DISPLAY_MINT,
    };
    return crop > FARM_CROP_NONE && crop < FARM_CROP_COUNT
               ? colors[(crop - 1u) % (sizeof(colors) / sizeof(colors[0]))]
               : DISPLAY_GRAY;
}

const char *farm_ui_crop_name(farm_crop_t crop)
{
    static const i18n_key_t keys[FARM_CROP_COUNT] = {
        I18N_FARM_EMPTY,
        I18N_FARM_CROP_CLOVER,
        I18N_FARM_CROP_BERRY,
        I18N_FARM_CROP_TOMATO,
        I18N_FARM_CROP_CORN,
        I18N_FARM_CROP_PUMPKIN,
        I18N_FARM_CROP_MOON_DEW,
        I18N_FARM_CROP_POM_CARROT,
        I18N_FARM_CROP_MINT_LEAF,
        I18N_FARM_CROP_PADDY_RICE,
        I18N_FARM_CROP_BUTTON_MUSHROOM,
        I18N_FARM_CROP_HONEY_PEA,
        I18N_FARM_CROP_COCOA_BEAN,
        I18N_FARM_CROP_RAINBOW_CHARD,
        I18N_FARM_CROP_BUBBLE_LETTUCE,
        I18N_FARM_CROP_PEACH_CORN,
        I18N_FARM_CROP_BERRY_COTTON,
        I18N_FARM_CROP_TINY_EGGPLANT,
        I18N_FARM_CROP_LEMON_SPROUT,
        I18N_FARM_CROP_MOON_RADISH,
        I18N_FARM_CROP_COMET_WHEAT,
        I18N_FARM_CROP_GALAXY_GRAPE,
        I18N_FARM_CROP_NEBULA_CHILI,
        I18N_FARM_CROP_AURORA_CABBAGE,
        I18N_FARM_CROP_METEOR_POTATO,
        I18N_FARM_CROP_CRYSTAL_CUCUMBER,
        I18N_FARM_CROP_SUNSET_MELON,
        I18N_FARM_CROP_CLOUD_BEAN,
        I18N_FARM_CROP_STARLIGHT_ONION,
        I18N_FARM_CROP_DRAGON_GRASS,
        I18N_FARM_CROP_STARRY_LOTUS,
        I18N_FARM_CROP_GOLDEN_RICE,
        I18N_FARM_CROP_NIGHT_JASMINE,
        I18N_FARM_CROP_AMBER_PEAR,
        I18N_FARM_CROP_AURORA_ROSE,
        I18N_FARM_CROP_DREAM_MELON,
        I18N_FARM_CROP_SKY_GOURD,
    };
    return crop < FARM_CROP_COUNT ? i18n_text(keys[crop]) : "";
}

const char *farm_ui_fertilizer_name(farm_fertilizer_t type)
{
    static const i18n_key_t keys[FARM_FERTILIZER_COUNT] = {
        I18N_FARM_FERTILIZER_SPROUT,
        I18N_FARM_FERTILIZER_BLOOM,
        I18N_FARM_FERTILIZER_STARLIGHT,
    };
    return type < FARM_FERTILIZER_COUNT ? i18n_text(keys[type]) : "";
}

static void format_time(uint32_t seconds, char *text, size_t size)
{
    if (seconds >= 3600u) {
        uint32_t hours = seconds / 3600u;
        uint32_t minutes = (seconds % 3600u + 59u) / 60u;
        if (minutes == 60u) {
            ++hours;
            minutes = 0;
        }
        if (minutes == 0u) {
            snprintf(text, size, "%lu%s", (unsigned long)hours,
                     i18n_text(I18N_HOUR_SHORT));
        } else {
            snprintf(text, size, "%lu%s%lu%s", (unsigned long)hours,
                     i18n_text(I18N_HOUR_SHORT), (unsigned long)minutes,
                     i18n_text(I18N_MINUTE_SHORT));
        }
    } else {
        snprintf(text, size, "%u%s", (unsigned)((seconds + 59u) / 60u),
                 i18n_text(I18N_MINUTE_SHORT));
    }
}

static void draw_browser_chrome(void)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, FARM_HEADER_HEIGHT,
                      DISPLAY_LIGHT_GRAY);
    display_fill_rect(4, 6, 7, 7, DISPLAY_CORAL);
    display_fill_rect(15, 6, 7, 7, DISPLAY_YELLOW);
    display_fill_rect(26, 6, 7, 7, DISPLAY_GREEN);
    display_round_rect(38, 2, 198, 14, 3, DISPLAY_WHITE);
    display_text(43, 2, "dango://garden", DISPLAY_NAVY, 1);
    display_fill_rect(0, 20, DISPLAY_WIDTH, 4, DISPLAY_NAVY);
    display_fill_rect(5, 21, 52, 2, DISPLAY_YELLOW);
}

static void draw_plant_icon(int x, int y, farm_crop_t crop, uint8_t progress)
{
    display_fill_rect(x - 8, y + 6, 17, 4, DISPLAY_BROWN);
    if (crop == FARM_CROP_NONE) {
        return;
    }
    int height = 2 + progress * 8u / 100u;
    display_line(x, y + 6, x, y + 6 - height, DISPLAY_DARK_GREEN);
    display_fill_circle(x - 4, y + 3 - height / 2, 2, crop_color(crop));
    if (progress >= 45) {
        display_fill_circle(x + 4, y + 2 - height / 2, 2, crop_color(crop));
    }
    if (progress >= 90) {
        display_fill_circle(x, y - height, 3, crop_color(crop));
    }
}

static void draw_plot_card(const farm_ui_view_t *view, uint8_t index,
                           int x, int y)
{
    const farm_plot_t *plot = &view->farm->plots[index];
    uint8_t limit = farm_plot_limit(view->stage);
    bool locked = index >= limit && plot->crop == FARM_CROP_NONE;
    bool selected = index == view->selected_plot;
    uint16_t border = selected ? DISPLAY_YELLOW :
                      locked ? DISPLAY_GRAY : DISPLAY_NAVY;
    display_round_rect(x, y, FARM_PLOT_WIDTH, FARM_PLOT_HEIGHT, 5,
                       locked ? DISPLAY_LIGHT_GRAY : DISPLAY_WHITE);
    display_rect(x, y, FARM_PLOT_WIDTH, FARM_PLOT_HEIGHT, border);
    if (selected && view->now_ms % 700u < 400u) {
        display_rect(x - 2, y - 2, FARM_PLOT_WIDTH + 4,
                     FARM_PLOT_HEIGHT + 4, DISPLAY_ORANGE);
        display_rect(x - 3, y - 3, FARM_PLOT_WIDTH + 6,
                     FARM_PLOT_HEIGHT + 6, DISPLAY_ORANGE);
    }

    char label[8];
    snprintf(label, sizeof(label), "#%u", index + 1u);
    display_text(x + 4, y + 3, label, locked ? DISPLAY_GRAY : DISPLAY_NAVY, 1);
    draw_plant_icon(x + 12, y + 20, (farm_crop_t)plot->crop,
                    farm_plot_progress(plot));

    if (locked) {
        display_text(x + 23, y + 10, i18n_text(I18N_LOCKED), DISPLAY_GRAY, 1);
        return;
    }
    if (plot->crop == FARM_CROP_NONE) {
        display_text(x + 23, y + 10, i18n_text(I18N_FARM_EMPTY),
                     DISPLAY_GRAY, 1);
        return;
    }
    draw_text_limited(x + 23, y + 1,
                      farm_ui_crop_name((farm_crop_t)plot->crop),
                      crop_color((farm_crop_t)plot->crop), 82);
    uint8_t progress = farm_plot_progress(plot);
    uint8_t harvest_percent = farm_plot_harvest_percent(plot);
    uint16_t progress_color =
        plot->flags & FARM_PLOT_FLAG_WEEDS
            ? DISPLAY_CORAL
            : plot->flags & FARM_PLOT_FLAG_PESTS
                  ? DISPLAY_PURPLE
                  : farm_plot_ready(plot)
                        ? harvest_percent >= 75u ? DISPLAY_GREEN
                        : harvest_percent >= 50u ? DISPLAY_YELLOW
                                                 : DISPLAY_CORAL
                        : DISPLAY_SKY;
    display_fill_rect(x + 23, y + 20, 78, 5, DISPLAY_LIGHT_GRAY);
    display_fill_rect(x + 23, y + 20, progress * 78u / 100u, 5,
                      progress_color);
    if (plot->flags & FARM_PLOT_FLAG_WATERED) {
        display_fill_circle(x + 99, y + 8, 3, DISPLAY_SKY);
    }
    if (plot->flags & FARM_PLOT_FLAG_FERTILIZED) {
        display_fill_circle(x + 91, y + 8, 2, DISPLAY_YELLOW);
    }
    if (plot->flags & FARM_PLOT_FLAG_WEEDS) {
        display_fill_circle(x + 98, y + 27, 3, DISPLAY_CORAL);
    } else if (plot->flags & FARM_PLOT_FLAG_PESTS) {
        display_fill_circle(x + 98, y + 27, 3, DISPLAY_PURPLE);
    }
}

static void draw_loading(const farm_ui_view_t *view)
{
    display_clear(DISPLAY_WHITE);
    draw_browser_chrome();
    display_fill_rect(12, 35, 216, 174, DISPLAY_CREAM);
    display_rect(12, 35, 216, 174, DISPLAY_NAVY);
    display_fill_circle(120, 68, 19, DISPLAY_GREEN);
    display_fill_circle(105, 57, 9, DISPLAY_MINT);
    display_fill_circle(135, 55, 10, DISPLAY_MINT);
    display_text_center(120, 95, i18n_text(I18N_FARM_WEB),
                        DISPLAY_DARK_GREEN, 1);
    display_text_center(120, 112, "DANGO NET 1.0", DISPLAY_PURPLE, 1);

    uint8_t progress = view->loading_duration_ms == 0
                           ? 100
                           : (uint8_t)(view->loading_elapsed_ms * 100u /
                                       view->loading_duration_ms);
    if (progress > 100) {
        progress = 100;
    }
    const char *status = progress < 32
                             ? i18n_text(I18N_FARM_CONNECTING)
                             : progress < 92
                                   ? i18n_text(I18N_FARM_LOADING)
                                   : i18n_text(I18N_FARM_READY);
    display_text_center(120, 136, status, DISPLAY_NAVY, 1);
    display_round_rect(32, 154, 176, 12, 4, DISPLAY_LIGHT_GRAY);
    display_fill_rect(35, 157, 170u * progress / 100u, 6, DISPLAY_BLUE);
    char percent[12];
    snprintf(percent, sizeof(percent), "%u%%", progress);
    display_text_center(120, 174, percent, DISPLAY_NAVY, 1);
    if (progress < 100 && view->now_ms % 600u < 350u) {
        display_text_center(120, 192, "_", DISPLAY_NAVY, 1);
    }
}

static void draw_crop_select(const farm_ui_view_t *view)
{
    enum { VISIBLE_CROPS = 4, ROW_HEIGHT = 34 };
    uint8_t crop_count = 0;
    const farm_crop_t *order = farm_crop_order(&crop_count);
    display_clear(DISPLAY_CREAM);
    draw_browser_chrome();
    char line[64];
    uint8_t selected_pos =
        farm_crop_position((farm_crop_t)view->selected_crop);
    int first = selected_pos < VISIBLE_CROPS / 2
                    ? 0 : selected_pos - VISIBLE_CROPS / 2;
    int max_first = (int)crop_count - VISIBLE_CROPS;
    if (first > max_first) {
        first = max_first;
    }
    snprintf(line, sizeof(line), "%s %u/%u  %s:%lu",
             i18n_text(I18N_FARM_SELECT_CROP), selected_pos + 1u,
             crop_count,
             i18n_text(I18N_COINS), (unsigned long)view->coins);
    draw_text_limited(8, 27, line, DISPLAY_NAVY, 224);
    for (int row = 0; row < VISIBLE_CROPS; ++row) {
        int pos = first + row;
        farm_crop_t crop = order[pos];
        int y = 44 + row * ROW_HEIGHT;
        bool selected = crop == view->selected_crop;
        bool unlocked = farm_crop_unlocked(crop, view->stage);
        const farm_crop_info_t *info = farm_crop_get(crop);
        display_round_rect(8, y, 224, 32, 4,
                           selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_rect(8, y, 224, 32,
                     selected ? DISPLAY_YELLOW : DISPLAY_LIGHT_GRAY);
        display_fill_circle(23, y + 16, 8, crop_color(crop));
        draw_text_limited(38, y + 1, farm_ui_crop_name(crop),
                          selected ? DISPLAY_YELLOW :
                          unlocked ? DISPLAY_NAVY : DISPLAY_GRAY, 158);
        if (crop == (farm_crop_t)view->recommended_crop && unlocked) {
            display_round_rect(199, y + 2, 27, 11, 3, DISPLAY_GREEN);
            display_text_center(212, y + 3, "AI", DISPLAY_WHITE, 1);
        }
        char time_text[12];
        format_time(info->grow_seconds, time_text, sizeof(time_text));
        if (unlocked) {
            snprintf(line, sizeof(line), "%s %u   %s %s",
                     i18n_text(I18N_FARM_PRICE), info->seed_cost,
                     i18n_text(I18N_FARM_GROW_TIME), time_text);
        } else {
            snprintf(line, sizeof(line), "%s  %s %u",
                     i18n_text(I18N_FARM_LOCKED),
                     i18n_text(I18N_FARM_PRICE), info->seed_cost);
        }
        draw_text_limited(38, y + 16, line,
                          selected ? DISPLAY_WHITE :
                          unlocked ? DISPLAY_DARK_GREEN : DISPLAY_GRAY, 180);
    }
    farm_crop_t selected_crop = (farm_crop_t)view->selected_crop;
    display_round_rect(6, 184, 228, 18, 4, DISPLAY_NAVY);
    draw_text_limited(12, 185, farm_ui_crop_name(selected_crop),
                      DISPLAY_YELLOW, 216);
    char cycle_text[12];
    format_time((uint32_t)view->ai_target_minutes * 60u,
                cycle_text, sizeof(cycle_text));
    snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                     ? "%s %s   OK %s   %s"
                                     : "%s %s   %s   B %s",
             i18n_text(I18N_FARM_AI_CYCLE), cycle_text,
             i18n_text(I18N_FARM_PLANT),
             i18n_text(I18N_BACK));
    draw_text_limited(12, 211, line, DISPLAY_DARK_GREEN, 216);
}

static void draw_kitchen(const farm_ui_view_t *view)
{
    enum { VISIBLE_RECIPES = 4, ROW_HEIGHT = 36 };
    uint8_t selected = view->selected_recipe < FARM_RECIPE_COUNT
                           ? view->selected_recipe : 0;
    int first = selected < VISIBLE_RECIPES / 2
                    ? 0 : selected - VISIBLE_RECIPES / 2;
    if (first > FARM_RECIPE_COUNT - VISIBLE_RECIPES) {
        first = FARM_RECIPE_COUNT - VISIBLE_RECIPES;
    }
    display_clear(DISPLAY_CREAM);
    draw_browser_chrome();
    char line[64];
    snprintf(line, sizeof(line), "%s %u/%u",
             i18n_text(I18N_FARM_KITCHEN), selected + 1u,
             (unsigned)FARM_RECIPE_COUNT);
    draw_text_limited(8, 27, line, DISPLAY_NAVY, 224);

    for (int row = 0; row < VISIBLE_RECIPES; ++row) {
        uint8_t index = (uint8_t)(first + row);
        const farm_recipe_t *recipe = farm_recipe_get(index);
        bool is_selected = index == selected;
        uint8_t maximum =
            farm_recipe_max_crafts(view->farm, view->food, index);
        bool available = maximum > 0;
        int y = 44 + row * ROW_HEIGHT;
        display_round_rect(8, y, 224, 32, 4,
                           is_selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_rect(8, y, 224, 32,
                     is_selected ? DISPLAY_YELLOW : DISPLAY_LIGHT_GRAY);
        draw_text_limited(15, y + 1, ui_food_name(recipe->food),
                          is_selected ? DISPLAY_YELLOW :
                          available ? DISPLAY_NAVY : DISPLAY_GRAY, 170);
        snprintf(line, sizeof(line), "%sx%u  %sx%u",
                 farm_ui_crop_name(recipe->crop_a), recipe->amount_a,
                 farm_ui_crop_name(recipe->crop_b), recipe->amount_b);
        draw_text_limited(15, y + 16, line,
                          is_selected ? DISPLAY_WHITE :
                          available ? DISPLAY_DARK_GREEN : DISPLAY_GRAY,
                          135);
        snprintf(line, sizeof(line), "%s x%u",
                 i18n_text(I18N_FARM_CAN_MAKE), maximum);
        display_text_right(225, y + 16, line,
                           is_selected ? DISPLAY_MINT :
                           available ? DISPLAY_DARK_GREEN : DISPLAY_CORAL,
                           1);
        snprintf(line, sizeof(line), "x%u",
                 pet_food_stock(view->food, recipe->food));
        display_text_right(225, y + 3, line,
                           is_selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
    }
    const farm_recipe_t *selected_recipe =
        farm_recipe_get(selected);
    uint8_t maximum =
        farm_recipe_max_crafts(view->farm, view->food, selected);
    display_round_rect(6, 185, 228, 38, 4, DISPLAY_NAVY);
    if (selected_recipe != NULL) {
        snprintf(line, sizeof(line), "%s x%u",
                 farm_ui_crop_name(selected_recipe->crop_a),
                 selected_recipe->amount_a);
        draw_text_limited(12, 187, line, DISPLAY_YELLOW, 216);
        snprintf(line, sizeof(line), "%s x%u",
                 farm_ui_crop_name(selected_recipe->crop_b),
                 selected_recipe->amount_b);
        draw_text_limited(12, 203, line, DISPLAY_YELLOW, 216);
    }
    snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                     ? "OK %s x%u   %s"
                                     : "%s x%u   B %s",
             i18n_text(I18N_FARM_COOK), maximum,
             i18n_text(APP_COMPACT_INPUT
                           ? I18N_FARM_BACK_HINT_COMPACT
                           : I18N_BACK));
    draw_text_limited(12, 224, line, DISPLAY_DARK_GREEN, 216);
}

static void draw_fertilizer(const farm_ui_view_t *view)
{
    uint8_t selected =
        view->selected_fertilizer < FARM_FERTILIZER_COUNT
            ? view->selected_fertilizer : 0;
    display_clear(DISPLAY_CREAM);
    draw_browser_chrome();

    char line[64];
    snprintf(line, sizeof(line), "%s %u/%u  %s:%lu",
             i18n_text(I18N_FARM_FERTILIZER),
             selected + 1u,
             (unsigned)FARM_FERTILIZER_COUNT,
             i18n_text(I18N_COINS), (unsigned long)view->coins);
    draw_text_limited(8, 27, line, DISPLAY_NAVY, 224);

    for (uint8_t type = 0; type < FARM_FERTILIZER_COUNT; ++type) {
        const farm_fertilizer_info_t *info =
            farm_fertilizer_get((farm_fertilizer_t)type);
        bool is_selected = type == selected;
        int y = 44 + type * 38;
        display_round_rect(8, y, 224, 32, 4,
                           is_selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_rect(8, y, 224, 32,
                     is_selected ? DISPLAY_YELLOW : DISPLAY_LIGHT_GRAY);
        draw_text_limited(15, y + 1,
                          farm_ui_fertilizer_name((farm_fertilizer_t)type),
                          is_selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 204);
        snprintf(line, sizeof(line), "%s +%u%%  %s:%u  %s:%u",
                 i18n_text(I18N_FARM_FERTILIZER_BOOST),
                 info != NULL ? info->speed_percent : 0,
                 i18n_text(I18N_FARM_PRICE), info != NULL ? info->price : 0,
                 i18n_text(I18N_FOOD_STOCK),
                 view->farm->fertilizer_stock[type]);
        draw_text_limited(15, y + 16, line,
                          is_selected ? DISPLAY_WHITE : DISPLAY_DARK_GREEN,
                          205);
    }

    display_round_rect(6, 158, 228, 20, 4, DISPLAY_NAVY);
    draw_text_limited(12, 160,
                      farm_ui_fertilizer_name((farm_fertilizer_t)selected),
                      DISPLAY_YELLOW, 216);
    if (APP_COMPACT_INPUT) {
        snprintf(line, sizeof(line), "OK %s",
                 i18n_text(view->farm->fertilizer_stock[selected] == 0
                               ? I18N_FARM_BUY_AND_USE
                               : I18N_USE));
    } else {
        snprintf(line, sizeof(line), "A %s",
                 i18n_text(view->farm->fertilizer_stock[selected] == 0
                               ? I18N_FARM_BUY_AND_USE
                               : I18N_USE));
    }
    draw_text_limited(12, 181, line, DISPLAY_DARK_GREEN, 216);
    snprintf(line, sizeof(line), "%s %s",
             APP_COMPACT_INPUT ? "HOLD OK" : "B",
             i18n_text(I18N_BACK));
    draw_text_limited(12, 203, line, DISPLAY_NAVY, 216);
}

static void draw_action_menu(const farm_ui_view_t *view)
{
    static const i18n_key_t labels[4] = {
        I18N_FARM_FERTILIZER,
        I18N_FARM_REMOVE,
        I18N_FARM_KITCHEN,
        I18N_EXIT_FARM,
    };
    display_clear(DISPLAY_RGB565(215, 239, 205));
    draw_browser_chrome();
    char line[48];
    snprintf(line, sizeof(line), "%s %u", i18n_text(I18N_FARM),
             view->selected_plot + 1u);
    draw_text_limited(8, 27, line, DISPLAY_NAVY, 224);
    for (uint8_t i = 0; i < 4; ++i) {
        bool selected = i == view->selected_action;
        int y = 48 + i * 27;
        display_round_rect(24, y, 192, 23, 4,
                           selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_rect(24, y, 192, 23,
                     selected ? DISPLAY_NAVY : DISPLAY_LIGHT_GRAY);
        display_text_center(120, y + 5, i18n_text(labels[i]),
                            DISPLAY_NAVY, 1);
    }
    display_text_center(120, 219,
                        i18n_text(I18N_COMPACT_MENU_HINT),
                        DISPLAY_NAVY, 1);
}

static void draw_cook_quantity(const farm_ui_view_t *view)
{
    uint8_t selected = view->selected_recipe < FARM_RECIPE_COUNT
                           ? view->selected_recipe : 0;
    const farm_recipe_t *recipe = farm_recipe_get(selected);
    if (recipe == NULL) {
        return;
    }
    uint8_t maximum =
        farm_recipe_max_crafts(view->farm, view->food, selected);
    uint8_t quantity = view->cook_quantity;
    if (quantity == 0 || quantity > maximum) {
        quantity = maximum;
    }

    display_clear(DISPLAY_CREAM);
    draw_browser_chrome();
    char line[64];
    display_text_center(120, 27, i18n_text(I18N_FARM_COOK_QUANTITY),
                        DISPLAY_NAVY, 1);
    draw_text_limited(12, 47, ui_food_name(recipe->food),
                      DISPLAY_NAVY, 216);
    display_round_rect(48, 68, 144, 55, 8, DISPLAY_NAVY);
    snprintf(line, sizeof(line), "%u", quantity);
    display_text_center(120, 79, line, DISPLAY_YELLOW, 2);

    snprintf(line, sizeof(line), "%s x%u",
             i18n_text(I18N_FARM_CAN_MAKE), maximum);
    display_text_center(120, 127, line, DISPLAY_DARK_GREEN, 1);
    uint16_t need_a =
        (uint16_t)(recipe->amount_a * quantity);
    uint16_t need_b =
        (uint16_t)(recipe->amount_b * quantity);
    snprintf(line, sizeof(line), "%s: %s x%u  %s x%u",
             i18n_text(I18N_FARM_INGREDIENTS),
             farm_ui_crop_name(recipe->crop_a), need_a,
             farm_ui_crop_name(recipe->crop_b), need_b);
    draw_text_limited(10, 146, line, DISPLAY_NAVY, 220);
    snprintf(line, sizeof(line), "%s: %u/%u",
             i18n_text(I18N_FOOD_STOCK),
             pet_food_stock(view->food, recipe->food),
             PET_FOOD_STOCK_MAX);
    display_text_center(120, 165, line, DISPLAY_ORANGE, 1);
    display_text_center(120, 185,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_FARM_QUANTITY_HINT_COMPACT
                                      : I18N_FARM_QUANTITY_HINT),
                        DISPLAY_BLUE, 1);
    snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                     ? "OK %s   %s"
                                     : "%s   B %s",
             i18n_text(I18N_FARM_COOK),
             i18n_text(APP_COMPACT_INPUT
                           ? I18N_FARM_BACK_HINT_COMPACT
                           : I18N_BACK));
    draw_text_limited(12, 211, line, DISPLAY_DARK_GREEN, 216);
}

static void draw_remove_confirm(const farm_ui_view_t *view)
{
    const farm_plot_t *plot = &view->farm->plots[view->selected_plot];
    display_clear(DISPLAY_CREAM);
    draw_browser_chrome();
    display_text_center(120, 35, i18n_text(I18N_FARM_REMOVE_CONFIRM),
                        DISPLAY_CORAL, 1);
    display_round_rect(20, 56, 200, 82, 7, DISPLAY_WHITE);
    display_rect(22, 58, 196, 78, DISPLAY_CORAL);
    display_text_center(120, 70, farm_ui_crop_name((farm_crop_t)plot->crop),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 92,
                        i18n_text(I18N_FARM_REMOVE_WARNING),
                        DISPLAY_PURPLE, 1);
    char progress[24];
    snprintf(progress, sizeof(progress), "%u%%", farm_plot_progress(plot));
    display_text_center(120, 112, progress, DISPLAY_DARK_GREEN, 1);

    for (uint8_t i = 0; i < 2; ++i) {
        int x = i == 0 ? 35 : 135;
        bool selected = i == view->remove_choice;
        if (selected) {
            display_rect(x - 3, 150, 77, 31, DISPLAY_YELLOW);
        }
        display_round_rect(x, 152, 71, 27, 6,
                           selected ? DISPLAY_CORAL : DISPLAY_WHITE);
        display_text_center(x + 35, 158,
                            i18n_text(i == 0 ? I18N_YES : I18N_NO),
                            selected ? DISPLAY_WHITE : DISPLAY_NAVY, 1);
    }
    display_text_center(
        120, 197,
        i18n_text(APP_COMPACT_INPUT ? I18N_FARM_CONFIRM_HINT_COMPACT
                                    : I18N_CONFIRM_HINT),
        DISPLAY_NAVY, 1);
}

void farm_ui_draw(const farm_ui_view_t *view)
{
    if (view == NULL || view->farm == NULL) {
        return;
    }
    if (view->loading_elapsed_ms < view->loading_duration_ms) {
        draw_loading(view);
        return;
    }
    if (view->mode == FARM_UI_CROP_SELECT) {
        draw_crop_select(view);
        return;
    }
    if (view->mode == FARM_UI_ACTION_MENU) {
        draw_action_menu(view);
        return;
    }
    if (view->mode == FARM_UI_FERTILIZER) {
        draw_fertilizer(view);
        return;
    }
    if (view->mode == FARM_UI_KITCHEN) {
        draw_kitchen(view);
        return;
    }
    if (view->mode == FARM_UI_COOK_QUANTITY) {
        draw_cook_quantity(view);
        return;
    }
    if (view->mode == FARM_UI_REMOVE_CONFIRM) {
        draw_remove_confirm(view);
        return;
    }

    display_clear(DISPLAY_RGB565(215, 239, 205));
    draw_browser_chrome();
    char line[48];
    snprintf(line, sizeof(line), "%s:%lu  XP:%lu",
             i18n_text(I18N_COINS), (unsigned long)view->coins,
             (unsigned long)view->farm->experience);
    draw_text_limited(8, 27, line, DISPLAY_NAVY, 224);
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        int x = i % 2 == 0 ? 8 : 124;
        int y = 45 + (i / 2) * 36;
        draw_plot_card(view, i, x, y);
    }
    const farm_plot_t *plot = &view->farm->plots[view->selected_plot];
    const char *action = i18n_text(I18N_FARM_HINT);
    if (view->selected_plot >= farm_plot_limit(view->stage) &&
        plot->crop == FARM_CROP_NONE) {
        action = i18n_text(I18N_FARM_LOCKED);
    } else if (plot->flags & FARM_PLOT_FLAG_WEEDS) {
        action = i18n_text(I18N_FARM_CLEAR_WEEDS);
    } else if (plot->flags & FARM_PLOT_FLAG_PESTS) {
        action = i18n_text(I18N_FARM_CLEAR_PESTS);
    } else if (plot->crop == FARM_CROP_NONE) {
        action = i18n_text(I18N_FARM_PLANT);
    } else if (farm_plot_ready(plot)) {
        action = i18n_text(I18N_FARM_HARVEST);
    } else if ((plot->flags & FARM_PLOT_FLAG_WATERED) == 0) {
        action = i18n_text(I18N_FARM_WATER);
    } else if ((plot->flags & FARM_PLOT_FLAG_FERTILIZED) == 0) {
        action = i18n_text(I18N_FARM_FERTILIZE);
    } else {
        action = i18n_text(I18N_FARM_GROWING);
    }
    display_round_rect(4, 192, 232, 20, 4, DISPLAY_NAVY);
    if (plot->crop == FARM_CROP_NONE) {
        display_text_center(120, 194, i18n_text(I18N_FARM_EMPTY),
                            DISPLAY_YELLOW, 1);
    } else {
        const char *full_name =
            farm_ui_crop_name((farm_crop_t)plot->crop);
        if (plot->flags & FARM_PLOT_FLAG_WEEDS) {
            snprintf(line, sizeof(line), "%s  %s",
                     i18n_text(I18N_FARM_CLEAR_WEEDS), full_name);
        } else if (plot->flags & FARM_PLOT_FLAG_PESTS) {
            snprintf(line, sizeof(line), "%s  %s",
                     i18n_text(I18N_FARM_CLEAR_PESTS), full_name);
        } else if (farm_plot_ready(plot)) {
            snprintf(line, sizeof(line), "%s %u%%  %s",
                     i18n_text(I18N_FARM_REWARD),
                     farm_plot_harvest_percent(plot), full_name);
        } else {
            char remaining[16];
            format_time(plot->remaining_seconds, remaining,
                        sizeof(remaining));
            snprintf(line, sizeof(line), "%s %s  %s",
                     i18n_text(I18N_REMAINING), remaining, full_name);
        }
        draw_text_limited(12, 194, line, DISPLAY_YELLOW, 216);
    }
#if APP_COMPACT_INPUT
    display_text_center(120, 216, action,
                        DISPLAY_DARK_GREEN,
                        1);
#else
    if (plot->crop != FARM_CROP_NONE) {
        snprintf(line, sizeof(line), "%s  START %s", action,
                 i18n_text(I18N_FARM_REMOVE));
        draw_text_limited(8, 216, line, DISPLAY_DARK_GREEN, 224);
    } else {
        display_text_center(120, 216, action, DISPLAY_DARK_GREEN, 1);
    }
#endif
}
