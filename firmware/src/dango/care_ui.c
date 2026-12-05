#include "ui.h"

#include <stdio.h>

#include "display.h"
#include "food.h"
#include "i18n.h"

#define CARE_HEADER_HEIGHT 28

static void draw_food_icon(pet_food_t food, int x, int y)
{
    switch (food) {
    case PET_FOOD_RICE_BALL:
        display_fill_circle(x, y + 2, 9, DISPLAY_WHITE);
        display_fill_rect(x - 7, y + 4, 14, 6, DISPLAY_WHITE);
        display_fill_rect(x - 5, y + 4, 10, 4, DISPLAY_DARK_GREEN);
        break;
    case PET_FOOD_BERRY_TART:
        display_fill_rect(x - 8, y + 3, 16, 4, DISPLAY_BROWN);
        display_fill_circle(x - 5, y, 4, DISPLAY_CORAL);
        display_fill_circle(x + 3, y - 1, 4, DISPLAY_PINK);
        display_fill_circle(x + 1, y + 3, 3, DISPLAY_CORAL);
        break;
    case PET_FOOD_FISH_BUN:
        display_fill_circle(x - 2, y, 8, DISPLAY_CREAM);
        display_fill_circle(x + 7, y, 5, DISPLAY_CREAM);
        display_fill_rect(x - 1, y - 1, 6, 2, DISPLAY_NAVY);
        display_fill_circle(x - 5, y - 1, 1, DISPLAY_NAVY);
        break;
    case PET_FOOD_PUMPKIN_SOUP:
        display_fill_circle(x, y + 1, 9, DISPLAY_ORANGE);
        display_fill_rect(x - 10, y + 1, 20, 7, DISPLAY_ORANGE);
        display_fill_rect(x - 8, y + 8, 16, 3, DISPLAY_WHITE);
        display_fill_rect(x - 3, y - 7, 2, 2, DISPLAY_WHITE);
        display_fill_rect(x + 3, y - 9, 2, 2, DISPLAY_WHITE);
        break;
    case PET_FOOD_HONEY_MILK:
        display_round_rect(x - 6, y - 8, 12, 17, 2, DISPLAY_WHITE);
        display_fill_rect(x - 4, y - 3, 8, 9, DISPLAY_YELLOW);
        display_fill_circle(x + 9, y - 7, 3, DISPLAY_YELLOW);
        break;
    case PET_FOOD_ENERGY_JELLY:
        display_round_rect(x - 7, y - 6, 14, 16, 4, DISPLAY_MINT);
        display_fill_rect(x - 5, y - 9, 10, 3, DISPLAY_WHITE);
        display_line(x + 1, y - 4, x - 3, y + 2, DISPLAY_YELLOW);
        display_line(x - 3, y + 2, x + 2, y + 2, DISPLAY_YELLOW);
        display_line(x + 2, y + 2, x - 1, y + 7, DISPLAY_YELLOW);
        break;
    case PET_FOOD_HEARTY_BENTO:
        display_round_rect(x - 10, y - 7, 20, 16, 3, DISPLAY_CORAL);
        display_fill_rect(x - 8, y - 5, 16, 3, DISPLAY_WHITE);
        display_fill_circle(x - 5, y + 2, 3, DISPLAY_GREEN);
        display_fill_circle(x + 4, y + 2, 3, DISPLAY_YELLOW);
        break;
    case PET_FOOD_STAR_FRUIT:
        display_line(x, y - 10, x + 3, y - 2, DISPLAY_YELLOW);
        display_line(x + 3, y - 2, x + 10, y, DISPLAY_YELLOW);
        display_line(x + 10, y, x + 4, y + 4, DISPLAY_YELLOW);
        display_line(x + 4, y + 4, x + 6, y + 11, DISPLAY_YELLOW);
        display_line(x + 6, y + 11, x, y + 6, DISPLAY_YELLOW);
        display_line(x, y + 6, x - 6, y + 11, DISPLAY_YELLOW);
        display_line(x - 6, y + 11, x - 4, y + 4, DISPLAY_YELLOW);
        display_line(x - 4, y + 4, x - 10, y, DISPLAY_YELLOW);
        display_line(x - 10, y, x - 3, y - 2, DISPLAY_YELLOW);
        display_line(x - 3, y - 2, x, y - 10, DISPLAY_YELLOW);
        break;
    default:
        break;
    }
}

void ui_draw_food_icon(pet_food_t food, int x, int y)
{
    const pet_food_info_t *info = pet_food_info(food);
    pet_food_t shape =
        info != NULL ? (pet_food_t)(info->icon_family % 8) : food;
    draw_food_icon(shape, x, y);
    if (info != NULL) {
        static const uint16_t palette[8] = {
            DISPLAY_CORAL, DISPLAY_BLUE, DISPLAY_GREEN, DISPLAY_PINK,
            DISPLAY_YELLOW, DISPLAY_PURPLE, DISPLAY_MINT, DISPLAY_BROWN,
        };
        display_fill_circle(x + 8, y - 8, 2,
                            palette[info->icon_palette % 8]);
    }
}

const char *ui_food_name(pet_food_t food)
{
    static const char *const names_en[] = {
        "RICE BALL", "BERRY TART", "FISH BUN", "PUMPKIN SOUP",
        "HONEY MILK", "ENERGY JELLY", "HEARTY BENTO", "STAR FRUIT",
        "CHICKEN RICE", "BEEF RICE", "EGG RICE", "SALMON RICE",
        "SHRIMP RICE", "VEGGIE RICE", "CURRY RICE", "OMELET RICE",
        "FRIED RICE", "DUMPLING PLATE", "MEAT BUN", "CHEESE PASTA",
        "TOMATO PASTA", "MUSHROOM PASTA", "POTATO STEW", "GARDEN SALAD",
        "ADVENTURE BENTO", "ROYAL BENTO", "MOUNTAIN BENTO",
        "SEAFOOD BENTO", "RICE GRATIN", "STRAWBERRY CAKE",
        "HONEY TOAST", "APPLE PIE", "CREAM PUFF", "COCOA COOKIE",
        "MOCHI", "PUDDING", "CARAMEL FLAN", "FRUIT JELLY",
        "MELON BREAD", "CROISSANT", "DONUT", "MACARON",
        "COTTON CANDY", "ICE CREAM", "CHEESECAKE", "MOON COOKIE",
        "CORN SOUP", "TOMATO SOUP", "MUSHROOM TEA", "BERRY JUICE",
        "APPLE JUICE", "ORANGE JUICE", "GRAPE SODA", "CREAM SODA",
        "LEMON TEA", "MILK TEA", "COCOA", "CAFE LATTE",
        "YOGURT DRINK", "COCONUT WATER", "PEACH NECTAR",
        "MELON SODA", "RAINBOW FLOAT", "MOONLIGHT TEA",
    };
    static const char *const names_zh[] = {
        "饭团", "莓果挞", "鱼肉包", "南瓜浓汤",
        "蜂蜜牛奶", "能量果冻", "元气便当", "星星果",
        "鸡肉盖饭", "牛肉盖饭", "鸡蛋盖饭", "鲑鱼盖饭",
        "虾仁盖饭", "蔬菜盖饭", "咖喱饭", "蛋包饭",
        "炒饭", "饺子拼盘", "肉包", "奶酪意面",
        "番茄意面", "蘑菇意面", "土豆炖菜", "田园沙拉",
        "冒险便当", "皇家便当", "山岳便当", "海鲜便当",
        "米饭焗烤", "草莓蛋糕", "蜂蜜吐司", "苹果派",
        "奶油泡芙", "巧克力曲奇", "麻薯", "布丁",
        "焦糖布丁", "水果果冻", "蜜瓜面包", "牛角包",
        "甜甜圈", "马卡龙", "棉花糖", "冰淇淋",
        "芝士蛋糕", "月亮饼干", "玉米浓汤", "番茄汤",
        "蘑菇茶", "莓果果汁", "苹果汁", "橙汁",
        "葡萄汽水", "奶油苏打", "柠檬茶", "奶茶",
        "热可可", "拿铁咖啡", "酸奶饮品", "椰子水",
        "蜜桃果汁", "蜜瓜苏打", "彩虹浮冰", "月光茶",
    };
    if (food >= PET_FOOD_COUNT) {
        return "";
    }
    _Static_assert(sizeof(names_en) / sizeof(names_en[0]) == PET_FOOD_COUNT,
                   "English food catalog size mismatch");
    _Static_assert(sizeof(names_zh) / sizeof(names_zh[0]) == PET_FOOD_COUNT,
                   "Chinese food catalog size mismatch");
    return i18n_language() == APP_LANGUAGE_ZH ? names_zh[food]
                                               : names_en[food];
}

void ui_format_food_effects(pet_food_t food, char *text, size_t size)
{
    const pet_food_info_t *info = pet_food_info(food);
    if (text == NULL || size == 0) {
        return;
    }
    if (info == NULL) {
        text[0] = '\0';
        return;
    }
    snprintf(text, size, "H+%u M+%u E+%u",
             info->hunger, info->happiness, info->energy);
}

// v3.9：五项效果在一行里放不下 —— 中文字库里 ASCII 也是 8px 宽 + 1px 间距，
// "H+470 M+125 E+280 HP+120 S+28" 要 270px，卡片内宽只有 208px，右半边会被裁掉。
// 拆成两行：主三项一行、HP/S 一行。
void ui_format_food_effects_extra(pet_food_t food, char *text, size_t size)
{
    const pet_food_info_t *info = pet_food_info(food);
    if (text == NULL || size == 0) {
        return;
    }
    if (info == NULL) {
        text[0] = '\0';
        return;
    }
    snprintf(text, size, "HP+%u S+%u", info->health, info->strength);
}

static void draw_heart(int x, int y, uint16_t color)
{
    display_fill_circle(x - 3, y, 3, color);
    display_fill_circle(x + 3, y, 3, color);
    display_line(x - 6, y + 1, x, y + 7, color);
    display_line(x + 6, y + 1, x, y + 7, color);
}

static void draw_care_header(i18n_key_t title)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, CARE_HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(title), DISPLAY_YELLOW, 1);
}

static void draw_feed_animation(const ui_view_t *view)
{
    uint32_t start = view->care_anim_until > 2200u
                         ? view->care_anim_until - 2200u : view->now_ms;
    uint32_t elapsed = view->now_ms - start;
    uint8_t progress = elapsed >= 2200u
                           ? 100 : (uint8_t)(elapsed * 100u / 2200u);
    int bob = (int)((view->now_ms / 120u) % 4u);
    ui_draw_pet_preview(view, 120, 139 - bob);

    display_round_rect(75, 146, 90, 24, 8, DISPLAY_BLUE);
    display_fill_rect(82, 151, 76, 8, DISPLAY_CREAM);
    draw_food_icon((pet_food_t)view->food_index, 113, 149);
    for (int i = 0; i < 8; ++i) {
        int x = 85 + (int)((view->now_ms / 90u + i * 19u) % 70u);
        int y = 116 - (int)((view->now_ms / 75u + i * 13u) % 38u);
        display_fill_circle(x, y, i % 2 ? 2 : 1,
                            i % 2 ? DISPLAY_YELLOW : DISPLAY_CORAL);
    }
    if (view->food_last_preferred) {
        draw_heart(151, 83, DISPLAY_CORAL);
        draw_heart(72, 72, DISPLAY_PINK);
    }
    display_text_center(120, 174, i18n_text(I18N_EATING),
                        DISPLAY_NAVY, 1);
    display_round_rect(34, 192, 172, 11, 5, DISPLAY_LIGHT_GRAY);
    display_fill_rect(37, 195, 166 * progress / 100, 5,
                      view->food_last_preferred ? DISPLAY_CORAL
                                                : DISPLAY_GREEN);
}

void ui_draw_feed(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL || view->food == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(255, 239, 194));
    for (int x = 0; x < DISPLAY_WIDTH; x += 24) {
        display_fill_rect(x, 29, 1, 210, DISPLAY_RGB565(238, 216, 164));
    }
    draw_care_header(I18N_FEED);

    bool animating =
        (int32_t)(view->care_anim_until - view->now_ms) > 0;
    if (animating) {
        draw_feed_animation(view);
        return;
    }

    pet_food_t wanted = pet_food_desired(view->pet);
    char line[64];
    display_round_rect(8, 33, 224, 25, 7, DISPLAY_WHITE);
    snprintf(line, sizeof(line), "%s: %s",
             i18n_text(I18N_FEED_WANTS), ui_food_name(wanted));
    display_text_center(120, 39, line, DISPLAY_CORAL, 1);

    static const i18n_key_t category_names[PET_FOOD_CATEGORY_COUNT] = {
        I18N_SHOP_TAB_MEAL, I18N_SHOP_TAB_SNACK, I18N_SHOP_TAB_DRINK,
    };
    pet_food_category_t category =
        view->feed_category < PET_FOOD_CATEGORY_COUNT
            ? (pet_food_category_t)view->feed_category
            : PET_FOOD_CATEGORY_MEAL;
    for (uint8_t tab = 0; tab < PET_FOOD_CATEGORY_COUNT; ++tab) {
        int x = 22 + tab * 67;
        uint16_t color = tab == category ? DISPLAY_YELLOW : DISPLAY_WHITE;
        if (APP_COMPACT_INPUT && tab == category &&
            !view->feed_focus_items) {
            display_rect(x - 1, 61, 66, 19, DISPLAY_NAVY);
        }
        display_round_rect(x, 62, 64, 17, 4, color);
        display_text_center(x + 32, 65, i18n_text(category_names[tab]),
                            DISPLAY_NAVY, 1);
    }

    pet_food_t selected_food =
        view->food_index < PET_FOOD_COUNT
            ? (pet_food_t)view->food_index : PET_FOOD_RICE_BALL;
    uint8_t count = pet_food_category_count(category);
    uint8_t selected = 0;
    pet_food_t preferred = pet_food_desired(view->pet);
    for (uint8_t i = 0; i < count; ++i) {
        if (pet_food_category_item_sorted(view->food, category, i,
                                          preferred) == selected_food) {
            selected = i;
            break;
        }
    }
    int first = selected < 2 ? 0 : selected - 1;
    if (first > (int)count - 3) {
        first = count > 3 ? count - 3 : 0;
    }
    for (int row = 0; row < 3 && first + row < count; ++row) {
        uint8_t index = (uint8_t)(first + row);
        pet_food_t food = pet_food_category_item_sorted(
            view->food, category, index, preferred);
        int y = 84 + row * 24;
        bool active =
            index == selected &&
            (!APP_COMPACT_INPUT || view->feed_focus_items);
        if (active) {
            display_round_rect(8, y - 2, 126, 23, 5, DISPLAY_YELLOW);
        }
        display_round_rect(11, y, 120, 19, 4,
                           active ? DISPLAY_NAVY : DISPLAY_WHITE);
        ui_draw_food_icon(food, 24, y + 9);
        display_text(38, y + 5, ui_food_name(food),
                     active ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
        uint8_t stock = pet_food_stock(view->food, food);
        snprintf(line, sizeof(line), "x%u", stock);
        display_text_right(126, y + 5, line,
                           stock > 0
                               ? (active ? DISPLAY_MINT :
                                          DISPLAY_DARK_GREEN)
                               : DISPLAY_CORAL,
                           1);
    }

    ui_draw_pet_preview(view, 184, 142);
    ui_draw_food_icon(selected_food, 184, 154);

    const pet_food_info_t *info =
        pet_food_info(selected_food);
    // v3.9：卡片从 48 高加到 57 —— 16px 中文字模三行装不进 48，
    // 原来"金币"那一行有 3px 掉在卡片外面，看着就是"文字出框、背景对不上"。
    // 三行按 16px 行距排在 162 / 178 / 194，卡片 157..213，上下各留 5px。
    display_round_rect(8, 157, 224, 57, 6, DISPLAY_WHITE);
    snprintf(line, sizeof(line), "%s  %s x%u",
             ui_food_name(selected_food),
             i18n_text(I18N_FOOD_STOCK),
             pet_food_stock(view->food, selected_food));
    display_text(16, 162, line, DISPLAY_NAVY, 1);
    if (info != NULL) {
        ui_format_food_effects(selected_food, line, sizeof(line));
        display_text(16, 178, line, DISPLAY_DARK_GREEN, 1);
        ui_format_food_effects_extra(selected_food, line, sizeof(line));
        display_text(16, 194, line, DISPLAY_DARK_GREEN, 1);
        snprintf(line, sizeof(line), "%s %u",
                 i18n_text(I18N_COINS), info->price);
        display_text_right(228, 194, line, DISPLAY_ORANGE, 1);
    }
    display_text_center(120, 222,
                        i18n_text(APP_COMPACT_INPUT
                                      ? (view->feed_focus_items
                                             ? I18N_FEED_ITEM_HINT_COMPACT
                                             : I18N_FEED_CATEGORY_HINT_COMPACT)
                                      : I18N_FEED_HINT),
                        DISPLAY_NAVY, 1);
}

static void draw_bubble_effect(uint32_t now_ms)
{
    for (int i = 0; i < 18; ++i) {
        int x = (i * 47 + (int)(now_ms / 55u)) % DISPLAY_WIDTH;
        int y = 38 + (i * 31 + (int)(now_ms / 80u)) % 150;
        int radius = 2 + i % 4;
        display_circle(x, y, radius, DISPLAY_WHITE);
        if (i % 3 == 0) {
            display_fill_circle(x - radius / 2, y - radius / 2,
                                1, DISPLAY_SKY);
        }
    }
}

static void draw_poop_piece(int x, int y, uint16_t color)
{
    display_fill_circle(x - 4, y + 2, 4, color);
    display_fill_circle(x + 3, y + 3, 4, color);
    display_fill_circle(x, y - 3, 4, color);
    display_fill_rect(x - 5, y + 5, 11, 3, color);
}

void ui_draw_clean(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(187, 229, 255));
    for (int y = 32; y < 226; y += 24) {
        display_fill_rect(0, y, DISPLAY_WIDTH, 1,
                          DISPLAY_RGB565(151, 211, 238));
    }
    draw_care_header(I18N_CLEAN);
    bool animating =
        (int32_t)(view->care_anim_until - view->now_ms) > 0;
    int shake = animating ? (int)((view->now_ms / 90u) % 3u) - 1 : 0;

    char line[48];
    if (!animating) {
        ui_draw_pet_preview(view, 120, 151);
        int dirt = pet_stat_percent(view->pet->hygiene);
        snprintf(line, sizeof(line), "%s %u%%",
                 i18n_text(I18N_CLEAN), dirt);
        display_round_rect(42, 40, 156, 25, 7, DISPLAY_WHITE);
        display_text_center(120, 46, line, DISPLAY_NAVY, 1);
        uint8_t poop_count =
            view->pet->poops > 3 ? 3 : (uint8_t)view->pet->poops;
        for (uint8_t i = 0; i < poop_count; ++i) {
            draw_poop_piece(80 + i * 40, 151, DISPLAY_BROWN);
        }
        display_round_rect(30, 177, 180, 30, 7, DISPLAY_WHITE);
        display_text_center(120, 184,
                            i18n_text(poop_count > 0
                                          ? (APP_COMPACT_INPUT
                                                 ? I18N_CLEAN_POOP_HINT_COMPACT
                                                 : I18N_CLEAN_POOP_HINT)
                                          : APP_COMPACT_INPUT
                                                ? I18N_CLEAN_PAGE_HINT_COMPACT
                                                : I18N_CLEAN_PAGE_HINT),
                            DISPLAY_NAVY, 1);
    } else {
        uint32_t start = view->care_anim_until > 2400u
                             ? view->care_anim_until - 2400u : view->now_ms;
        uint32_t elapsed = view->now_ms - start;
        uint8_t progress = elapsed >= 2400u
                               ? 100 : (uint8_t)(elapsed * 100u / 2400u);
        bool sweeping = view->clean_poop_count > 0 && progress < 55;
        ui_view_t preview_view = *view;
        preview_view.pet_dirt_override_active = true;
        preview_view.pet_dirt_percent_override =
            (uint8_t)(view->clean_start_dirt_percent * (100u - progress) / 100u);
        /* Bath bubbles stay behind the pet so the dirt fade remains readable. */
        if (!sweeping) {
            draw_bubble_effect(view->now_ms);
            for (int i = 0; i < 7; ++i) {
                int x = 74 + i * 15;
                int y = 126 + (i % 3) * 5;
                display_fill_circle(x, y, 7 + i % 3, DISPLAY_WHITE);
            }
        }
        ui_draw_pet_preview(&preview_view, 120 + shake, 151);
        if (sweeping) {
            uint8_t poop_count = view->clean_poop_count;
            for (uint8_t i = 0; i < poop_count; ++i) {
                uint8_t disappear_at = (uint8_t)(22u + i * 11u);
                if (progress < disappear_at) {
                    draw_poop_piece(76 + i * 42 + progress / 2,
                                    151 - (progress + i * 5u) % 8u,
                                    DISPLAY_BROWN);
                }
            }
            int broom_x = 62 + progress * 2;
            display_line(broom_x, 112, broom_x + 15, 166,
                         DISPLAY_BROWN);
            display_fill_rect(broom_x + 9, 159, 18, 7, DISPLAY_YELLOW);
            for (uint8_t i = 0; i < 6; ++i) {
                int sparkle_x =
                    66 + (progress + i * 23u) % 112u;
                int sparkle_y = 132 + (i * 11u + progress / 3u) % 34u;
                display_fill_circle(sparkle_x, sparkle_y,
                                    i % 2 ? 2 : 1, DISPLAY_MINT);
            }
            display_text_center(120, 168, i18n_text(I18N_CLEANING_POOP),
                                DISPLAY_NAVY, 1);
        } else {
            display_round_rect(62, 168, 116, 27, 8, DISPLAY_WHITE);
            display_fill_rect(73, 176, 94, 5, DISPLAY_SKY);
            display_text_center(120, 164, i18n_text(I18N_BATHING),
                                DISPLAY_NAVY, 1);
        }
        display_round_rect(34, 205, 172, 10, 5, DISPLAY_LIGHT_GRAY);
        display_fill_rect(37, 208, 166 * progress / 100, 4,
                          sweeping ? DISPLAY_GREEN : DISPLAY_SKY);
    }
}
