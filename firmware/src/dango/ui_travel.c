#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "sprites.h"
#include "travel_shop.h"

static const char *const s_travel_regions_en[TRAVEL_DESTINATION_COUNT] = {
    "WHISPERING WOODS",
    "MOONLIT LAKE",
    "ANCIENT RUINS",
    "CLOUD HIGHLANDS",
    "EMBER CANYON",
    "CRYSTAL CAVERN",
    "SUNNY MEADOW",
    "MISTY MARSH",
    "STARFALL COAST",
    "DREAM GARDEN",
    "FROSTPEAK",
    "RED PLATEAU",
    "GOLDEN DESERT",
    "BAMBOO GROVE",
    "SAKURA SPRING",
    "RAINBOW FALLS",
};

static const char *const s_travel_regions_zh[TRAVEL_DESTINATION_COUNT] = {
    "低语森林",
    "月光湖",
    "远古遗迹",
    "云上高地",
    "余烬峡谷",
    "水晶洞窟",
    "晴空草原",
    "迷雾湿地",
    "流星海岸",
    "梦境花园",
    "霜雪之巅",
    "赤岩高原",
    "金色沙漠",
    "翠竹林",
    "樱花温泉",
    "彩虹瀑布",
};

const char *ui_travel_region_name(uint8_t destination)
{
    if (destination >= TRAVEL_DESTINATION_COUNT) {
        return i18n_text(I18N_UNKNOWN);
    }
    return i18n_language() == APP_LANGUAGE_ZH
               ? s_travel_regions_zh[destination]
               : s_travel_regions_en[destination];
}

static const char *travel_souvenir_name(uint8_t destination)
{
    static const char *const zh[TRAVEL_DESTINATION_COUNT] = {
        "低语叶签", "月光贝壳", "古迹纹章", "云羽挂饰",
        "余烬琥珀", "水晶棱晶", "晴空花", "迷雾芦苇",
        "星落海星", "梦境星尘", "霜雪冰晶", "赤岩雕片",
        "金沙圣甲虫", "青竹风铃", "樱花书签", "彩虹棱镜",
    };
    static const char *const en[TRAVEL_DESTINATION_COUNT] = {
        "WHISPER LEAF", "MOON SHELL", "RUNE CREST", "CLOUD FEATHER",
        "EMBER AMBER", "CRYSTAL PRISM", "SUNPETAL", "MIST REED",
        "STAR CONCH", "DREAM DUST", "FROST CRYSTAL", "RED RELIC",
        "GOLD SCARAB", "BAMBOO CHIME", "SAKURA MARK", "RAINBOW PRISM",
    };
    uint8_t index = destination < TRAVEL_DESTINATION_COUNT ? destination : 0;
    return i18n_language() == APP_LANGUAGE_ZH ? zh[index] : en[index];
}

static const char *travel_souvenir_variant_suffix(uint8_t variant)
{
    static const char *const en[TRAVEL_VARIANT_COUNT] = {
        "CLASSIC", "GILDED", "LUMINOUS", "MYTHIC",
    };
    static const char *const zh[TRAVEL_VARIANT_COUNT] = {
        "经典", "鎏金", "流光", "秘境",
    };
    uint8_t index = variant < TRAVEL_VARIANT_COUNT ? variant : 0;
    return i18n_language() == APP_LANGUAGE_ZH ? zh[index] : en[index];
}

static void draw_travel_photo_variant(const sprite_image_t *sprite,
                                      int x, int y, int width, int height,
                                      uint8_t variant)
{
    if (sprite == NULL || sprite->pixels == NULL || sprite->width == 0 ||
        sprite->height == 0 || width <= 0 || height <= 0) {
        return;
    }
    variant %= TRAVEL_VARIANT_COUNT;
    int inset_x = variant == 1 ? sprite->width / 8 :
                  variant == 2 ? sprite->width / 6 :
                  variant == 3 ? sprite->width / 10 : 0;
    int inset_y = variant == 1 ? sprite->height / 9 :
                  variant == 2 ? sprite->height / 7 :
                  variant == 3 ? sprite->height / 12 : 0;
    int shift_x = variant == 2 ? -sprite->width / 12 :
                  variant == 3 ? sprite->width / 10 : 0;
    int source_width = sprite->width - inset_x * 2;
    int source_height = sprite->height - inset_y * 2;
    if (source_width < 1 || source_height < 1) {
        return;
    }
    int source_left = inset_x + shift_x;
    if (source_left < 0) {
        source_left = 0;
    } else if (source_left + source_width > sprite->width) {
        source_left = sprite->width - source_width;
    }
    uint16_t tint = variant == 1 ? DISPLAY_YELLOW :
                    variant == 2 ? DISPLAY_SKY :
                    variant == 3 ? DISPLAY_CORAL : 0;
    uint8_t alpha = variant == 1 ? 28 :
                    variant == 2 ? 34 :
                    variant == 3 ? 42 : 0;
    for (int row = 0; row < height; ++row) {
        int source_y = inset_y + row * source_height / height;
        for (int col = 0; col < width; ++col) {
            int source_x = source_left + col * source_width / width;
            uint16_t color =
                sprite->pixels[source_y * sprite->width + source_x];
            if (color == 0xF81F) {
                continue;
            }
            if (alpha != 0) {
                color = display_blend(color, tint, alpha);
            }
            display_pixel(x + col, y + row, color);
        }
    }
}

static void draw_souvenir_emblem(uint8_t destination, uint8_t variant,
                                 int x, int y, int radius)
{
    static const uint16_t colors[5] = {
        DISPLAY_CORAL, DISPLAY_PURPLE, DISPLAY_ORANGE,
        DISPLAY_SKY, DISPLAY_GREEN,
    };
    static const uint16_t accents[TRAVEL_VARIANT_COUNT] = {
        DISPLAY_YELLOW, DISPLAY_SKY, DISPLAY_CORAL, DISPLAY_MINT,
    };
    variant %= TRAVEL_VARIANT_COUNT;
    uint16_t color = colors[destination % 5u];
    uint16_t accent = accents[variant];
    if (variant == 0) {
        display_fill_circle(x, y, radius, color);
    } else if (variant == 1) {
        display_fill_circle(x, y, radius * 4 / 5, color);
        display_fill_circle(x - radius * 2 / 3, y, radius / 3, color);
        display_fill_circle(x + radius * 2 / 3, y, radius / 3, color);
        display_fill_circle(x, y - radius * 2 / 3, radius / 3, color);
        display_fill_circle(x, y + radius * 2 / 3, radius / 3, color);
    } else if (variant == 2) {
        for (int i = 0; i < 8; ++i) {
            float angle = i * 0.785398f;
            display_line(x, y, x + (int)(cosf(angle) * radius),
                         y + (int)(sinf(angle) * radius), accent);
        }
        display_fill_circle(x, y, radius * 4 / 5, color);
    } else {
        display_fill_circle(x, y - radius / 6, radius * 4 / 5, color);
        display_fill_circle(x, y + radius / 2, radius * 3 / 4, color);
        display_fill_rect(x - radius * 3 / 4, y, radius * 3 / 2,
                          radius / 2, color);
    }
    display_fill_circle(x, y, radius * 3 / 4, DISPLAY_CREAM);
    uint8_t emblem = destination % 8u;
    if (emblem == 0 || emblem == 6) {
        for (int i = 0; i < 5; ++i) {
            float angle = i * 1.256637f;
            display_fill_circle(x + (int)(cosf(angle) * radius * 0.42f),
                                y + (int)(sinf(angle) * radius * 0.42f),
                                radius / 7 + 1, color);
        }
    } else if (emblem == 1 || emblem == 3) {
        display_line(x - radius / 2, y + radius / 3,
                     x + radius / 2, y - radius / 3, color);
        display_line(x - radius / 3, y + radius / 2,
                     x + radius / 2, y - radius / 2, color);
    } else if (emblem == 2 || emblem == 5) {
        display_line(x, y - radius / 2, x + radius / 2, y, color);
        display_line(x + radius / 2, y, x, y + radius / 2, color);
        display_line(x, y + radius / 2, x - radius / 2, y, color);
        display_line(x - radius / 2, y, x, y - radius / 2, color);
    } else if (emblem == 4) {
        display_line(x, y - radius / 2, x + radius / 3, y, DISPLAY_CORAL);
        display_line(x + radius / 3, y, x, y + radius / 2, DISPLAY_ORANGE);
        display_line(x, y + radius / 2, x - radius / 3, y, DISPLAY_CORAL);
        display_line(x - radius / 3, y, x, y - radius / 2, DISPLAY_ORANGE);
    } else {
        for (int i = 0; i < 4; ++i) {
            float angle = i * 1.570796f + destination * 0.2f;
            display_line(x, y, x + (int)(cosf(angle) * radius * 0.55f),
                         y + (int)(sinf(angle) * radius * 0.55f), color);
        }
    }
    if (variant == 0) {
        display_fill_circle(x, y, radius / 5, accent);
    } else if (variant == 1) {
        display_fill_circle(x - radius / 3, y, radius / 7, accent);
        display_fill_circle(x + radius / 3, y, radius / 7, accent);
    } else if (variant == 2) {
        display_fill_circle(x, y, radius / 4, accent);
        display_fill_circle(x, y, radius / 8, DISPLAY_WHITE);
    } else {
        display_line(x - radius / 3, y + radius / 3,
                     x, y - radius / 5, accent);
        display_line(x, y - radius / 5, x + radius / 3,
                     y + radius / 3, accent);
    }
    display_line(x - radius / 2, y + radius,
                 x, y + radius + radius / 2, color);
    display_line(x + radius / 2, y + radius,
                 x, y + radius + radius / 2, color);
}

static travel_shop_item_t owned_travel_frame(const travel_state_t *travel)
{
    return travel_shop_selected_frame(travel);
}

static void draw_sakura_mark(int x, int y, uint16_t petal_color)
{
    display_fill_circle(x, y - 3, 2, petal_color);
    display_fill_circle(x + 3, y - 1, 2, petal_color);
    display_fill_circle(x + 2, y + 3, 2, petal_color);
    display_fill_circle(x - 2, y + 3, 2, petal_color);
    display_fill_circle(x - 3, y - 1, 2, petal_color);
    display_fill_circle(x, y, 1, DISPLAY_YELLOW);
}

static void draw_travel_photo_frame(const travel_state_t *travel,
                                    int x, int y, int width, int height)
{
    travel_shop_item_t frame = owned_travel_frame(travel);
    if (frame == TRAVEL_SHOP_ITEM_COUNT) {
        display_rect(x, y, width, height, DISPLAY_NAVY);
        return;
    }

    int thickness = width >= 200 ? 9 : 6;
    uint16_t outer = frame == TRAVEL_SHOP_SAKURA_FRAME ? DISPLAY_PINK :
                     frame == TRAVEL_SHOP_CLOUD_FRAME ? DISPLAY_SKY :
                                                        DISPLAY_BROWN;
    uint16_t inner = frame == TRAVEL_SHOP_SAKURA_FRAME ? DISPLAY_WHITE :
                     frame == TRAVEL_SHOP_CLOUD_FRAME ? DISPLAY_MINT :
                                                        DISPLAY_ORANGE;
    display_fill_rect(x, y, width, thickness, outer);
    display_fill_rect(x, y + height - thickness, width, thickness, outer);
    display_fill_rect(x, y + thickness, thickness,
                      height - thickness * 2, outer);
    display_fill_rect(x + width - thickness, y + thickness, thickness,
                      height - thickness * 2, outer);
    display_rect(x, y, width, height, DISPLAY_NAVY);
    display_rect(x + thickness, y + thickness,
                 width - thickness * 2, height - thickness * 2, inner);

    if (frame == TRAVEL_SHOP_WOOD_FRAME) {
        int grain = thickness / 2;
        for (int i = 1; i <= 3; ++i) {
            int gx = x + width * i / 4;
            display_fill_rect(gx, y + grain, width / 8, 1, DISPLAY_CREAM);
            display_fill_rect(width >= 200 ? gx + 8 : gx,
                              y + height - grain - 1,
                              width / 10, 1, DISPLAY_CREAM);
        }
        display_fill_circle(x + thickness - 1, y + thickness - 1,
                            2, DISPLAY_YELLOW);
        display_fill_circle(x + width - thickness + 1,
                            y + thickness - 1, 2, DISPLAY_YELLOW);
        display_fill_circle(x + thickness - 1,
                            y + height - thickness + 1, 2, DISPLAY_YELLOW);
        display_fill_circle(x + width - thickness + 1,
                            y + height - thickness + 1,
                            2, DISPLAY_YELLOW);
    } else if (frame == TRAVEL_SHOP_CLOUD_FRAME) {
        int puff = thickness >= 8 ? 4 : 2;
        for (int i = 0; i < 4; ++i) {
            int cx = i & 1 ? x + width - thickness : x + thickness;
            int cy = i & 2 ? y + height - thickness : y + thickness;
            display_fill_circle(cx - puff, cy, puff, DISPLAY_WHITE);
            display_fill_circle(cx + puff, cy, puff, DISPLAY_WHITE);
            display_fill_circle(cx, cy - puff / 2, puff + 1,
                                DISPLAY_WHITE);
            display_fill_circle(cx, cy, puff, DISPLAY_SKY);
        }
        for (int i = 1; i < 4; ++i) {
            int cx = x + width * i / 4;
            display_fill_circle(cx, y + thickness / 2, puff,
                                DISPLAY_WHITE);
        }
    } else {
        draw_sakura_mark(x + thickness, y + thickness, DISPLAY_WHITE);
        draw_sakura_mark(x + width - thickness, y + thickness,
                         DISPLAY_WHITE);
        draw_sakura_mark(x + thickness, y + height - thickness,
                         DISPLAY_WHITE);
        draw_sakura_mark(x + width - thickness,
                         y + height - thickness, DISPLAY_WHITE);
        for (int i = 1; i < 4; ++i) {
            int cx = x + width * i / 4;
            display_fill_circle(cx, y + thickness / 2, 1, DISPLAY_CREAM);
            display_fill_circle(cx, y + height - thickness / 2,
                                1, DISPLAY_CREAM);
        }
    }
}

void ui_draw_travel_collection(const ui_view_t *view)
{
    if (view == NULL || view->travel == NULL) {
        return;
    }
    const travel_state_t *travel = view->travel;
    uint8_t index = view->travel_collection_index < TRAVEL_DESTINATION_COUNT
                        ? view->travel_collection_index : 0;
    uint8_t variant = view->travel_collection_variant < TRAVEL_VARIANT_COUNT
                          ? view->travel_collection_variant : 0;
    uint8_t tab = view->travel_collection_tab;
    char line[40];
    bool photo_tab = tab == UI_TRAVEL_COLLECTION_PHOTO;
    bool collected = photo_tab
                         ? travel_photo_variant_owned(travel, index, variant)
                         : travel_souvenir_variant_owned(travel, index, variant);

    if (view->travel_collection_detail) {
        if (photo_tab && collected) {
            draw_travel_photo_variant(&g_sprites_travel_card[index],
                                      0, 0, DISPLAY_WIDTH, 178, variant);
            display_overlay_blend(DISPLAY_NAVY, 30);
            display_fill_rect(0, 178, DISPLAY_WIDTH, 62, DISPLAY_NAVY);
        } else if (collected) {
            display_clear(DISPLAY_RGB565(42, 52, 77));
            draw_souvenir_emblem(index, variant, 120, 108, 54);
        } else {
            display_clear(DISPLAY_RGB565(42, 52, 77));
            display_text_center(120, 108, i18n_text(I18N_LOCKED),
                                DISPLAY_GRAY, 2);
        }
        display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
        display_text(8, 6, i18n_text(I18N_TRAVEL_COLLECTION),
                     DISPLAY_YELLOW, 1);
        if (photo_tab && collected) {
            draw_travel_photo_frame(view->travel, 3, 31, 234, 144);
            snprintf(line, sizeof(line), "V%u", variant + 1u);
            display_round_rect(199, 32, 27, 16, 4, DISPLAY_YELLOW);
            display_text_center(212, 34, line, DISPLAY_NAVY, 1);
        }
        display_text_center(120, 184, ui_travel_region_name(index),
                            DISPLAY_WHITE, 1);
        if (photo_tab) {
            snprintf(line, sizeof(line), "%s", i18n_text(I18N_PHOTO));
        } else {
            snprintf(line, sizeof(line), "%s %s",
                     travel_souvenir_name(index),
                     travel_souvenir_variant_suffix(variant));
        }
        display_text_center(120, 204, line, DISPLAY_YELLOW, 1);
        snprintf(line, sizeof(line), "%u/%u", variant + 1u,
                 TRAVEL_VARIANT_COUNT);
        display_text_right(231, 204, line, DISPLAY_MINT, 1);
        display_text_center(120, 226, i18n_text(I18N_BACK),
                            DISPLAY_MINT, 1);
        return;
    }

    display_clear(DISPLAY_RGB565(255, 240, 211));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_TRAVEL_COLLECTION),
                 DISPLAY_YELLOW, 1);
    uint8_t count = photo_tab ? travel_photo_variant_count(travel)
                              : travel_souvenir_variant_count(travel);
    snprintf(line, sizeof(line), "%u/%u", count,
             TRAVEL_DESTINATION_COUNT * TRAVEL_VARIANT_COUNT);
    display_text_right(232, 6, line, DISPLAY_WHITE, 1);

    static const i18n_key_t tab_names[2] = {
        I18N_PHOTO, I18N_SOUVENIR,
    };
    for (int i = 0; i < 2; ++i) {
        int x = 18 + i * 106;
        bool selected = (uint8_t)i == tab;
        display_round_rect(x, 33, 98, 22, 5,
                           selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_text_center(x + 49, 37, i18n_text(tab_names[i]),
                            selected ? DISPLAY_NAVY : DISPLAY_PURPLE, 1);
    }

    display_round_rect(54, 60, 132, 91, 6, DISPLAY_NAVY);
    if (photo_tab && collected) {
        draw_travel_photo_variant(&g_sprites_travel_card[index],
                                  57, 63, 126, 85, variant);
        snprintf(line, sizeof(line), "V%u", variant + 1u);
        display_round_rect(161, 66, 20, 15, 4, DISPLAY_YELLOW);
        display_text_center(171, 68, line, DISPLAY_NAVY, 1);
    } else if (!photo_tab && collected) {
        display_fill_rect(57, 63, 126, 85, DISPLAY_RGB565(223, 235, 251));
        draw_souvenir_emblem(index, variant, 120, 105, 31);
    } else {
        display_fill_rect(57, 63, 126, 85, DISPLAY_LIGHT_GRAY);
        display_fill_circle(120, 101, 17, DISPLAY_GRAY);
        display_text_center(120, 93, "?", DISPLAY_WHITE, 2);
    }
    if (photo_tab && collected) {
        draw_travel_photo_frame(view->travel, 54, 60, 132, 91);
    }

    display_text_center(120, 156, ui_travel_region_name(index),
                        DISPLAY_NAVY, 1);
    if (!collected) {
        snprintf(line, sizeof(line), "%s", i18n_text(I18N_LOCKED));
    } else if (photo_tab) {
        snprintf(line, sizeof(line), "%s", i18n_text(I18N_OBTAINED));
    } else {
        snprintf(line, sizeof(line), "%s %s",
                 travel_souvenir_name(index),
                 travel_souvenir_variant_suffix(variant));
    }
    display_text_center(120, 176, line,
                        collected ? DISPLAY_DARK_GREEN : DISPLAY_GRAY, 1);
    snprintf(line, sizeof(line), "%02u-%u  %u/%u", index + 1u,
             variant + 1u, count,
             TRAVEL_DESTINATION_COUNT * TRAVEL_VARIANT_COUNT);
    display_text_center(120, 195, line, DISPLAY_PURPLE, 1);
    display_text_center(120, 217,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_COLLECTION_HINT_COMPACT
                                      : I18N_COLLECTION_HINT),
                        DISPLAY_NAVY, 1);
}

void ui_draw_travel(const ui_view_t *view)
{
    if (view == NULL || view->travel == NULL || view->pet == NULL) {
        return;
    }
    const travel_state_t *travel = view->travel;
    uint8_t destination = travel->active || travel->report_ready
                              ? travel->destination : 0;
    char line[64];
    char timer[12];
    display_sprite(&g_sprites_travel_card[destination], 0, 0, 1);
    display_overlay_blend(DISPLAY_NAVY, 58);
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_TRAVEL), DISPLAY_YELLOW, 1);
#if APP_COMPACT_INPUT
    line[0] = '\0';        // v3.9：黑框里已经有一条"长按确定菜单"，头部不再重复
#else
    snprintf(line, sizeof(line), "SEL %s",
             i18n_text(I18N_TRAVEL_COLLECTION));
#endif
    display_text_right(231, 6, line, DISPLAY_MINT, 1);
    if (travel->active) {
        ui_format_clock(travel->remaining_seconds, timer, sizeof(timer));
        display_text_center(120, 55, i18n_text(I18N_TRAVELING),
                            DISPLAY_YELLOW, 2);
        display_text_center(120, 96, ui_travel_region_name(destination),
                            DISPLAY_WHITE, 1);
        snprintf(line, sizeof(line), "%s %s", i18n_text(I18N_REMAINING), timer);
        display_text_center(120, 119, line, DISPLAY_MINT, 1);
#if TRAVEL_MANUAL_END_BUTTON_ENABLED
#if APP_COMPACT_INPUT
        snprintf(line, sizeof(line), "%s",
                 i18n_text(I18N_TRAVEL_BACK_HINT_COMPACT));
#else
        snprintf(line, sizeof(line), "START %s",
                 i18n_text(I18N_END_TRAVEL));
#endif
        display_text_center(120, 143, line, DISPLAY_CORAL, 1);
        snprintf(line, sizeof(line), "%s",
                 i18n_text(APP_COMPACT_INPUT
                               ? I18N_TRAVEL_BACK_HINT_COMPACT
                               : I18N_BACK));
        display_text_center(120, 161, line, DISPLAY_WHITE, 1);
#else
        snprintf(line, sizeof(line), APP_COMPACT_INPUT ? "%s" : "B %s",
                 i18n_text(APP_COMPACT_INPUT
                               ? I18N_TRAVEL_BACK_HINT_COMPACT
                               : I18N_BACK));
        display_text_center(120, 143, line, DISPLAY_WHITE, 1);
#endif
        if (view->travel_report != NULL &&
            travel_report_has_unread(view->travel_report)) {
            snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                             ? "OK %s x%u"
                                             : "A %s x%u",
                     i18n_text(I18N_TRAVEL_REPORT_STATS),
                     view->travel_report->trips);
            display_text_center(120, 164, line, DISPLAY_YELLOW, 1);
        }
        return;
    }

    if (travel->report_ready) {
        display_round_rect(12, 35, 216, 184, 8, DISPLAY_WHITE);
        display_text_center(120, 44, i18n_text(I18N_TRAVEL_RETURNED),
                            DISPLAY_CORAL, 1);
        display_text_center(120, 62, ui_travel_region_name(destination),
                            DISPLAY_NAVY, 1);
        const char *photo_state =
            travel->new_photo ? "*" : i18n_text(I18N_STAMP_CURRENCY);
        snprintf(line, sizeof(line), "%s #%u-%u %s%s",
                 i18n_text(I18N_PHOTO), travel->report_photo + 1u,
                 travel->report_photo_variant + 1u, photo_state,
                 travel->new_photo ? "" : "+1");
        display_text_center(120, 80, line, DISPLAY_PURPLE, 1);
        const char *souvenir_state =
            travel->new_souvenir ? "*" : i18n_text(I18N_BADGE_CURRENCY);
        snprintf(line, sizeof(line), "%s #%u-%u %s%s",
                 i18n_text(I18N_SOUVENIR), travel->report_souvenir + 1u,
                 travel->report_souvenir_variant + 1u,
                 souvenir_state, travel->new_souvenir ? "" : "+1");
        display_text_center(120, 98, line, DISPLAY_DARK_GREEN, 1);
        snprintf(line, sizeof(line), "%s %u", i18n_text(I18N_TRIPS),
                 travel->trips);
        display_text_center(120, 116, line, DISPLAY_NAVY, 1);
        snprintf(line, sizeof(line), "%s +%u", i18n_text(I18N_COINS),
                 travel_reward_coins(travel));
        display_text_center(120, 134, line, DISPLAY_ORANGE, 1);
        if (view->travel_report != NULL &&
            travel_report_has_unread(view->travel_report)) {
            uint32_t elapsed = view->travel_report->visible_seconds;
            uint32_t remaining =
                elapsed >= TRAVEL_REPORT_TIMEOUT_SECONDS
                    ? 0 : TRAVEL_REPORT_TIMEOUT_SECONDS - elapsed;
            snprintf(line, sizeof(line), "%s x%u",
                     i18n_text(I18N_TRAVEL_REPORT_UNREAD),
                     view->travel_report->trips);
            display_text_center(120, 152, line, DISPLAY_PURPLE, 1);
            snprintf(line, sizeof(line), "%lu%s",
                     (unsigned long)remaining,
                     i18n_text(I18N_TRAVEL_REPORT_AUTO_CLOSE));
            display_text_center(120, 170, line, DISPLAY_NAVY, 1);
        }
        display_text_center(120, 188, i18n_text(I18N_TRAVEL_AUTO_REWARD),
                            DISPLAY_DARK_GREEN, 1);
        snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                         ? "OK %s"
                                         : "A/B %s",
                 i18n_text(I18N_BACK));
        display_text_center(120, 202, line,
                            DISPLAY_NAVY, 1);
        return;
    }

    display_text_center(120, 48,
                        i18n_text(view->pet->stage < PET_STAGE_CHILD
                                      ? I18N_TRAVEL_GROW
                                      : I18N_TRAVEL_WAITING),
                        DISPLAY_YELLOW, 1);
    if (view->travel_daily != NULL && view->travel_daily->target > 0) {
        snprintf(line, sizeof(line), "%s %u/%u", i18n_text(I18N_TRAVEL),
                 view->travel_daily->trips_started,
                 view->travel_daily->target);
        display_text_center(
            120, 82, line,
            view->travel_daily->trips_started >= view->travel_daily->target
                ? DISPLAY_CORAL : DISPLAY_WHITE,
            1);
    } else {
        display_text_center(120, 82, i18n_text(I18N_TRAVEL_AUTO_INFO),
                            DISPLAY_WHITE, 1);
    }
    snprintf(line, sizeof(line), "%s %u/%u", i18n_text(I18N_PHOTO),
             travel_photo_variant_count(travel),
             TRAVEL_DESTINATION_COUNT * TRAVEL_VARIANT_COUNT);
    display_text_center(120, 108, line, DISPLAY_WHITE, 1);
    snprintf(line, sizeof(line), "%s %u/%u", i18n_text(I18N_SOUVENIR),
             travel_souvenir_variant_count(travel),
             TRAVEL_DESTINATION_COUNT * TRAVEL_VARIANT_COUNT);
    display_text_center(120, 128, line, DISPLAY_WHITE, 1);

    display_round_rect(8, 151, 224, 82, 7, DISPLAY_NAVY);
    if (view->travel_report != NULL &&
        travel_report_has_unread(view->travel_report)) {
        snprintf(line, sizeof(line), "%s x%u",
                 i18n_text(I18N_TRAVEL_REPORT_UNREAD),
                 view->travel_report->trips);
        display_text_center(120, 160, line, DISPLAY_YELLOW, 1);
        snprintf(line, sizeof(line), APP_COMPACT_INPUT
                                         ? "确定 %s"
                                         : "A %s",
                 i18n_text(I18N_TRAVEL_REPORT_STATS));
        display_text_center(120, 181, line, DISPLAY_WHITE, 1);
    } else {
        display_text_center(120, 160,
                            i18n_text(I18N_TRAVEL_AUTO_INFO),
                            DISPLAY_WHITE, 1);
        display_text_center(120, 181,
                            i18n_text(I18N_TRAVEL_AUTO_DETAIL),
                            DISPLAY_YELLOW, 1);
    }
    snprintf(line, sizeof(line), APP_COMPACT_INPUT ? "%s" : "B %s",
             i18n_text(APP_COMPACT_INPUT
                           ? I18N_TRAVEL_BACK_HINT_COMPACT
                           : I18N_BACK));
    display_text_center(120, 214, line, DISPLAY_MINT, 1);
}
