#include "divination_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "draw_signs.h"
#include "i18n.h"
#include "najia.h"

#define DIVINATION_HEADER_HEIGHT 28

static const uint16_t s_gold = DISPLAY_RGB565(255, 205, 80);
static const uint16_t s_deep = DISPLAY_RGB565(34, 35, 78);
static const uint16_t s_paper = DISPLAY_RGB565(255, 241, 201);
static const uint16_t s_panel = DISPLAY_RGB565(21, 24, 57);
static const uint16_t s_panel_edge = DISPLAY_RGB565(255, 221, 119);
static const uint16_t s_panel_border = DISPLAY_RGB565(91, 105, 166);
static const uint16_t s_muted = DISPLAY_RGB565(139, 153, 190);

/* Draw a dark information surface so result copy never sits on pale art. */
static void draw_panel(int x, int y, int width, int height)
{
    display_round_rect(x, y, width, height, 7, s_panel_edge);
    display_round_rect(x + 1, y + 1, width - 2, height - 2, 6, s_panel);
}

static void draw_header(const char *title)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, DIVINATION_HEADER_HEIGHT,
                      s_deep);
    display_text(8, 6, title, s_gold, 1);
    // 右上角是馆名；标题本身就是馆名时不再重复一遍（主菜单页两者相同）
    if (strcmp(title, i18n_text(I18N_DIVINATION)) != 0) {
        display_text_right(232, 6, i18n_text(I18N_DIVINATION),
                           DISPLAY_WHITE, 1);
    }
}

static uint8_t draw_wrapped_slice(int center_x, int y, const char *text,
                                  uint16_t color, int max_width,
                                  int line_height, uint8_t start_line,
                                  uint8_t max_lines)
{
    if (text == NULL) {
        return 0;
    }
    char line[96];
    size_t line_length = 0;
    uint8_t line_index = 0;
    uint8_t drawn_lines = 0;
    const char *cursor = text;
    while (*cursor != '\0') {
        const unsigned char *bytes = (const unsigned char *)cursor;
        size_t char_length =
            bytes[0] < 0x80u ? 1u :
            (bytes[0] & 0xE0u) == 0xC0u ? 2u :
            (bytes[0] & 0xF0u) == 0xE0u ? 3u : 4u;
        if (line_length + char_length + 1u >= sizeof(line)) {
            break;
        }
        memcpy(&line[line_length], cursor, char_length);
        line[line_length + char_length] = '\0';
        if (display_text_width(line, 1) > max_width && line_length > 0) {
            line[line_length] = '\0';
            if (line_index >= start_line && drawn_lines < max_lines) {
                display_text_center(
                    center_x, y + drawn_lines * line_height, line, color, 1);
                ++drawn_lines;
            }
            ++line_index;
            line_length = 0;
            line[0] = '\0';
            continue;
        }
        line_length += char_length;
        cursor += char_length;
    }
    if (line_length > 0) {
        if (line_index >= start_line && drawn_lines < max_lines) {
            display_text_center(center_x, y + drawn_lines * line_height,
                                line, color, 1);
        }
        ++line_index;
    }
    return line_index;
}

static void draw_wrapped_center(int center_x, int y, const char *text,
                                uint16_t color, int max_width,
                                int line_height, int max_lines)
{
    draw_wrapped_slice(center_x, y, text, color, max_width, line_height, 0,
                       max_lines > UINT8_MAX ? UINT8_MAX
                                             : (uint8_t)max_lines);
}

uint8_t divination_ui_wrapped_line_count(const char *text, int max_width)
{
    return draw_wrapped_slice(0, 0, text, 0, max_width, 0, 0, 0);
}

static void draw_control_button(int x, int y, int width, int height,
                                const char *text, bool primary)
{
    draw_panel(x, y, width, height);
    if (primary) {
        display_round_rect(x + 3, y + 3, width - 6, height - 6, 4, s_gold);
    }
    display_text_center(x + width / 2, y + 5, text,
                        primary ? s_panel : DISPLAY_WHITE, 1);
}

static void draw_dice_result(uint8_t sum)
{
    char total[24];
    snprintf(total, sizeof(total), "%s %u",
             i18n_text(I18N_DIVINATION_DICE_TOTAL), sum);
    divination_dice_outcome_t outcome = divination_dice_outcome(sum);
    const char *size =
        outcome == DIVINATION_DICE_OUTCOME_BIG
            ? i18n_text(I18N_DIVINATION_DICE_BIG) :
        outcome == DIVINATION_DICE_OUTCOME_SMALL
            ? i18n_text(I18N_DIVINATION_DICE_SMALL) :
              i18n_text(I18N_DIVINATION_DICE_REROLL);
    uint16_t size_color =
        outcome == DIVINATION_DICE_OUTCOME_BIG ? DISPLAY_CORAL :
        outcome == DIVINATION_DICE_OUTCOME_SMALL ? DISPLAY_MINT :
                                                   DISPLAY_YELLOW;
    uint8_t size_scale = i18n_language() == APP_LANGUAGE_ZH ? 2 : 1;
    int gap = 12;
    int total_width = display_text_width(total, 2);
    int size_width = display_text_width(size, size_scale);
    int x = 120 - (total_width + gap + size_width) / 2;
    display_text(x, 113, total, s_gold, 2);
    display_text(x + total_width + gap,
                 113 + (size_scale == 1 ? 8 : 0), size,
                 size_color,
                 size_scale);
}

static void draw_menu_card(int index, int y, bool selected, bool complete,
                           const char *value, uint32_t now_ms)
{
    static const char *const icons[] = {"签", "爻", "骰"};
    if (selected) {
        int pulse = (int)((now_ms / 180u) & 1u);
        display_round_rect(10 - pulse, y - 2 - pulse, 220 + pulse * 2,
                           49 + pulse * 2, 8, s_gold);
    }
    display_round_rect(14, y, 212, 45, 6,
                       selected ? s_deep : DISPLAY_WHITE);
    if (selected) {
        display_rect(17, y + 3, 206, 39, s_panel_edge);
        display_fill_rect(17, y + 8, 4, 29, s_gold);
    } else {
        display_rect(16, y + 2, 208, 41, s_panel_border);
    }
    display_fill_rect(20, y + 5, 35, 35,
                      index == 0 ? DISPLAY_CORAL :
                      index == 1 ? DISPLAY_BLUE : DISPLAY_PURPLE);
    display_text_center(37, y + 13, icons[index], DISPLAY_WHITE, 1);
    const char *name =
        index == 0 ? i18n_text(I18N_DIVINATION_DRAW) :
        index == 1 ? i18n_text(I18N_DIVINATION_HEXAGRAM) :
                     i18n_text(I18N_DIVINATION_DICE);
    display_text(65, y + 8, name, selected ? s_gold : s_deep, 1);
    display_text(65, y + 26, value,
                 selected ? DISPLAY_CREAM :
                 complete ? DISPLAY_DARK_GREEN : DISPLAY_NAVY, 1);
}

static void draw_menu(const divination_state_t *state,
                      const divination_session_t *session, uint32_t epoch,
                      uint32_t day_key, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(70, 77, 151));
    for (int i = 0; i < 28; ++i) {
        int x = (i * 37 + (int)(now_ms / 120u)) % 240;
        int y = 32 + (i * 29) % 178;
        display_fill_rect(x, y, 2, 2,
                          (i & 1) ? DISPLAY_SKY : s_gold);
    }
    draw_header(i18n_text(I18N_DIVINATION));

    bool draw_ready = divination_draw_available(state, epoch, day_key);
    bool hex_ready = divination_hex_available(state, epoch, day_key);
    bool free_reroll =
        divination_dice_reroll_pending(state, day_key);
    uint8_t free_left =
        divination_dice_free_remaining(state, epoch, day_key);
    char dice_status[40];
    if (free_reroll) {
        snprintf(dice_status, sizeof(dice_status), "%s",
                 i18n_text(I18N_DIVINATION_DICE_FREE_REROLL));
    } else if (free_left > 0) {
        snprintf(dice_status, sizeof(dice_status), "%s %u",
                 i18n_text(I18N_DIVINATION_FREE), free_left);
    } else {
        snprintf(dice_status, sizeof(dice_status), "%s %u %s",
                 i18n_text(I18N_DIVINATION_NEXT_PAID),
                 DIVINATION_DICE_PAID_COST,
                 i18n_text(I18N_COINS));
    }
    draw_menu_card(0, 37, session->menu_index == 0, !draw_ready,
                   draw_ready ? i18n_text(I18N_DIVINATION_AVAILABLE)
                              : i18n_text(I18N_DIVINATION_TODAY_DONE),
                   now_ms);
    draw_menu_card(1, 89, session->menu_index == 1, !hex_ready,
                   hex_ready ? i18n_text(I18N_DIVINATION_AVAILABLE)
                             : i18n_text(I18N_DIVINATION_TODAY_DONE),
                   now_ms);
    draw_menu_card(2, 141, session->menu_index == 2, false,
                   dice_status, now_ms);

    display_round_rect(24, 194, 192, 21, 5, s_deep);
    display_text_center(120, 199,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_DIVINATION_MENU_HINT_COMPACT
                                      : I18N_DIVINATION_MENU_HINT),
                        DISPLAY_WHITE, 1);
    display_text_center(120, 226, i18n_text(I18N_DIVINATION_PLAYER_ONLY),
                        DISPLAY_CREAM, 1);
}

static void draw_draw_tube(int x, int y, int shake)
{
    display_fill_rect(x + 4 + shake, y + 8, 32, 92, DISPLAY_BROWN);
    display_round_rect(x + shake, y, 40, 18, 6, DISPLAY_ORANGE);
    display_fill_rect(x + 9 + shake, y + 14, 22, 7, DISPLAY_CORAL);
    for (int i = 0; i < 6; ++i) {
        int stick_x = x + 12 + shake + (i * 7) % 17;
        int stick_y = y + 22 + i * 11;
        display_fill_rect(stick_x, stick_y, 4, 56, DISPLAY_CREAM);
    }
}

static void draw_draw_tabs(uint8_t page)
{
    static const i18n_key_t labels[DIVINATION_DRAW_PAGE_COUNT] = {
        I18N_DIVINATION_DRAW_SIGN_PAGE,
        I18N_DIVINATION_DRAW_READING_PAGE,
    };
    for (uint8_t i = 0; i < DIVINATION_DRAW_PAGE_COUNT; ++i) {
        int x = 34 + i * 90;
        if (i == page) {
            display_round_rect(x, 218, 82, 20, 5, s_gold);
        } else {
            draw_panel(x, 218, 82, 20);
        }
        display_text_center(x + 41, 220, i18n_text(labels[i]),
                            i == page ? s_panel : DISPLAY_WHITE, 1);
    }
}

static void format_draw_sign_title(char *text, size_t capacity,
                                   uint8_t sign_number)
{
    const draw_sign_t *sign = draw_sign_get(sign_number);
    snprintf(text, capacity,
             i18n_language() == APP_LANGUAGE_ZH ? "第%u签 %s" : "SIGN %u %s",
             sign_number + 1u, sign->name);
}

static void draw_draw_sign_sheet(uint8_t fortune, uint8_t focus,
                                 uint8_t lucky, uint8_t sign_number)
{
    char text[48];
    format_draw_sign_title(text, sizeof(text), sign_number);
    display_round_rect(8, 34, 224, 178, 8, DISPLAY_WHITE);
    display_round_rect(13, 39, 214, 168, 6, s_paper);
    display_text(20, 43, text, s_deep, 1);
    display_text_right(
        220, 43, i18n_text(I18N_DIVINATION_DRAW_SIGN_PAGE),
        DISPLAY_DARK_GREEN, 1);
    display_text_center(120, 61, divination_fortune_name(fortune),
                        DISPLAY_CORAL, 1);
    const draw_sign_t *sign = draw_sign_get(sign_number);
    for (uint8_t i = 0; i < DIVINATION_SIGN_LINES; ++i) {
        display_text_center(120, 82 + i * 20, sign->lines[i],
                            s_deep, 1);
    }
    display_text_center(120, 168, divination_focus_name(focus),
                        DISPLAY_PURPLE, 1);
    snprintf(text, sizeof(text), "%s %u",
             i18n_text(I18N_DIVINATION_LUCKY), lucky);
    display_text_center(120, 186, text, s_deep, 1);
}

static void draw_draw_reading_page(const divination_state_t *state)
{
    uint8_t sign_number =
        draw_sign_pick(state->draw_fortune, state->draw_focus,
                       state->draw_lucky_number);
    const draw_sign_t *sign = draw_sign_get(sign_number);
    draw_panel(8, 34, 224, 178);
    char text[48];
    snprintf(text, sizeof(text), "%s %s",
             sign->name, divination_fortune_name(state->draw_fortune));
    display_text_center(120, 40, text, DISPLAY_YELLOW, 1);
    draw_wrapped_center(
        120, 63, divination_fortune_guidance(state->draw_fortune),
        DISPLAY_CREAM, 214, 17, 2);
    draw_wrapped_center(
        120, 103, divination_life_advice(state->draw_focus),
        DISPLAY_WHITE, 214, 17, 2);
    draw_wrapped_center(
        120, 145, divination_pet_message(state->draw_focus),
        DISPLAY_MINT, 214, 17, 2);
}

static void draw_draw_selection_page(const divination_session_t *session)
{
    draw_draw_tube(20, 52, 0);
    draw_panel(72, 34, 160, 178);
    display_text_center(152, 42,
                        i18n_text(I18N_DIVINATION_DRAW_QUESTION),
                        DISPLAY_YELLOW, 1);
    draw_wrapped_center(152, 66,
                        divination_focus_name(session->draw_selected_focus),
                        DISPLAY_WHITE, 144, 18, 2);
    display_text_center(152, 112,
                        i18n_text(I18N_DIVINATION_DRAW_MEDITATE),
                        DISPLAY_CREAM, 1);
    display_text(79, 166, "<", DISPLAY_YELLOW, 1);
    display_text_right(225, 166, ">", DISPLAY_YELLOW, 1);
    draw_control_button(
        94, 176, 116, 26,
        i18n_text(APP_COMPACT_INPUT
                      ? I18N_DIVINATION_A_DRAW_COMPACT
                      : I18N_DIVINATION_A_DRAW),
        true);
}

static void draw_draw_page(const divination_state_t *state,
                           const divination_session_t *session,
                           uint32_t epoch, uint32_t day_key,
                           uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(250, 218, 151));
    draw_header(i18n_text(I18N_DIVINATION_DRAW));
    uint32_t elapsed = now_ms - session->animation_started_ms;
    bool animating =
        session->animation_kind == DIVINATION_ANIM_DRAW &&
        elapsed < 760u;
    int shake =
        session->animation_kind == DIVINATION_ANIM_DRAW && elapsed < 850u
            ? (int)((elapsed / 45u) & 1u) * 6 - 3
            : 0;
    bool has_result =
        session->draw_result_visible &&
        state->draw_day == day_key;
    if (animating) {
        draw_draw_tube(20, 52, shake);
        draw_panel(72, 72, 160, 54);
        display_text_center(152, 91,
                            i18n_text(I18N_DIVINATION_SHAKING),
                            DISPLAY_CREAM, 1);
    } else if (has_result) {
        uint8_t sign_number =
            draw_sign_pick(state->draw_fortune, state->draw_focus,
                           state->draw_lucky_number);
        if (session->draw_result_page ==
            DIVINATION_DRAW_PAGE_READING) {
            draw_draw_reading_page(state);
        } else {
            draw_draw_sign_sheet(
                state->draw_fortune, state->draw_focus,
                state->draw_lucky_number, sign_number);
        }
        draw_draw_tabs(session->draw_result_page);
    } else if (divination_draw_available(state, epoch, day_key)) {
        draw_draw_selection_page(session);
    } else {
        draw_panel(32, 80, 176, 48);
        display_text_center(120, 96,
                            i18n_text(I18N_DIVINATION_TODAY_DONE),
                            DISPLAY_CREAM, 1);
    }
}

static void draw_hexagram_lines(const uint8_t values[DIVINATION_HEX_LINES],
                                uint8_t count, int x, int y,
                                uint16_t color)
{
    static const char *const zh_labels[DIVINATION_HEX_LINES] = {
        "初", "二", "三", "四", "五", "上",
    };
    static const char *const en_labels[DIVINATION_HEX_LINES] = {
        "1", "2", "3", "4", "5", "6",
    };
    const char *const *labels =
        i18n_language() == APP_LANGUAGE_ZH ? zh_labels : en_labels;
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        bool yang = values[i] == 7u || values[i] == 9u;
        int line_y = y + (DIVINATION_HEX_LINES - 1u - i) * 18;
        display_text_center(9, line_y - 5, labels[i],
                            i < count ? DISPLAY_CREAM : s_muted, 1);
        if (i >= count) {
            continue;
        }
        if (yang) {
            display_fill_rect(x - 34, line_y, 68, 6, color);
        } else {
            display_fill_rect(x - 34, line_y, 27, 6, color);
            display_fill_rect(x + 7, line_y, 27, 6, color);
        }
        if (values[i] == 6u || values[i] == 9u) {
            display_fill_circle(x + 43, line_y + 3, 3, DISPLAY_CORAL);
        }
        const char *line_name = divination_hexagram_line_name(values[i]);
        if (i18n_language() == APP_LANGUAGE_EN) {
            /* Yin/yang is already visible in the line; keep English compact. */
            line_name = values[i] == 6u || values[i] == 9u ? "OLD" : "YNG";
        }
        display_text_center(
            124, line_y - 5, line_name,
            values[i] == 6u || values[i] == 9u ? DISPLAY_CORAL
                                               : DISPLAY_CREAM,
            1);
    }
}

static const char *hexagram_line_short_name(uint8_t value)
{
    if (i18n_language() == APP_LANGUAGE_ZH) {
        return divination_hexagram_line_name(value);
    }
    return value == 6u || value == 9u ? "OLD" : "YNG";
}

static void draw_hexagram_header(const char *title, const char *hint)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, DIVINATION_HEADER_HEIGHT,
                      s_deep);
    display_text(8, 6, title, s_gold, 1);
    display_text_right(232, 6, hint, DISPLAY_CREAM, 1);
}

static void draw_hexagram_tabs(uint8_t page)
{
    static const i18n_key_t labels[DIVINATION_HEX_PAGE_COUNT] = {
        I18N_DIVINATION_HEX_PAGE_CHART,
        I18N_DIVINATION_HEX_PAGE_LINES,
        I18N_DIVINATION_HEX_PAGE_READING,
        I18N_DIVINATION_HEX_PAGE_NAJIA,
    };
    for (uint8_t i = 0; i < DIVINATION_HEX_PAGE_COUNT; ++i) {
        int x = 6 + i * 58;
        if (i == page) {
            display_round_rect(x, 218, 54, 20, 5, s_gold);
        } else {
            draw_panel(x, 218, 54, 20);
        }
        display_text_center(x + 27, 220, i18n_text(labels[i]),
                            i == page ? s_panel : DISPLAY_WHITE, 1);
    }
}

static void draw_hexagram_glyph(int x, int y, int width, bool yang,
                                uint16_t color)
{
    if (yang) {
        display_fill_rect(x, y, width, 5, color);
        return;
    }
    int segment = (width - 8) / 2;
    display_fill_rect(x, y, segment, 5, color);
    display_fill_rect(x + width - segment, y, segment, 5, color);
}

static void format_hexagram_title(char *text, size_t capacity,
                                  uint8_t number)
{
    snprintf(text, capacity,
             i18n_language() == APP_LANGUAGE_ZH ? "第%u卦 %s" : "%u %s",
             number, divination_hexagram_name(number));
}

static void draw_hexagram_chart_page(const divination_state_t *state,
                                     const divination_session_t *session,
                                     const char *header_title)
{
    uint8_t changed_number =
        divination_hexagram_changed_number(state->hex_values);
    draw_hexagram_header(header_title, "<>");
    char text[48];
    snprintf(text, sizeof(text), "%s %s",
             i18n_text(I18N_DIVINATION_HEX_PRIMARY),
             divination_hexagram_name(state->hex_number));
    display_text_center(120, 31, text, DISPLAY_CREAM, 1);
    snprintf(text, sizeof(text), "%s %s",
             i18n_text(I18N_DIVINATION_HEX_CHANGED),
             changed_number == state->hex_number
                 ? i18n_text(I18N_DIVINATION_HEX_NO_CHANGE)
                 : divination_hexagram_name(changed_number));
    display_text_center(120, 49, text, DISPLAY_MINT, 1);

    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        uint8_t value = state->hex_values[i];
        uint8_t changed =
            value == 6u ? 7u : value == 9u ? 8u : value;
        bool moving = value == 6u || value == 9u;
        int line_y = 71 + (DIVINATION_HEX_LINES - 1u - i) * 18;
        snprintf(text, sizeof(text), "%s %s%s",
                 divination_hexagram_line_title(i, value),
                 hexagram_line_short_name(value), moving ? " *" : "");
        display_text(4, line_y - 5, text,
                     moving ? DISPLAY_CORAL : DISPLAY_CREAM, 1);
        draw_hexagram_glyph(100, line_y, 44,
                            value == 7u || value == 9u, s_gold);
        if (moving) {
            display_text(151, line_y - 5, ">", DISPLAY_CORAL, 1);
        }
        draw_hexagram_glyph(166, line_y, 62,
                            changed == 7u || changed == 9u,
                            moving ? DISPLAY_MINT : s_muted);
    }

    uint8_t changing =
        divination_changing_line_count(state->hex_values);
    draw_panel(8, 174, 224, 39);
    snprintf(text, sizeof(text), "%s %u",
             i18n_text(I18N_DIVINATION_CHANGING), changing);
    display_text_center(120, 177, text, DISPLAY_CORAL, 1);
    display_text_center(120, 194,
                        divination_focus_name(state->hex_focus),
                        DISPLAY_YELLOW, 1);
    draw_hexagram_tabs(session->hex_result_page);
}

static void draw_hexagram_line_page(const divination_state_t *state,
                                    const divination_session_t *session,
                                    const char *header_title)
{
    uint8_t index =
        session->hex_selected_line < DIVINATION_HEX_LINES
            ? session->hex_selected_line : 0;
    uint8_t value = state->hex_values[index];
    uint8_t changed =
        value == 6u ? 7u : value == 9u ? 8u : value;
    bool moving = value == 6u || value == 9u;
    draw_hexagram_header(header_title,
                         APP_COMPACT_INPUT ? "<> 确定" : "L/R A");

    char text[64];
    if (moving) {
        snprintf(text, sizeof(text), "%s %s > %s",
                 divination_hexagram_line_title(index, value),
                 hexagram_line_short_name(value),
                 hexagram_line_short_name(changed));
    } else {
        snprintf(text, sizeof(text), "%s %s",
                 divination_hexagram_line_title(index, value),
                 hexagram_line_short_name(value));
    }
    display_text_center(120, 31, text,
                        moving ? DISPLAY_CORAL : DISPLAY_CREAM, 1);

    draw_panel(8, 68, 224, 144);
    if (session->hex_line_show_translation) {
        const char *translation =
            divination_hexagram_line_translation(state->hex_number, index);
        uint8_t total_lines =
            divination_ui_wrapped_line_count(translation, 214);
        uint8_t page_count =
            total_lines == 0 ? 1 : (uint8_t)((total_lines + 7u) / 8u);
        uint8_t page = session->hex_line_scroll / 8u + 1u;
        snprintf(text, sizeof(text), "%s %u/%u",
                 i18n_text(I18N_DIVINATION_HEX_TRANSLATION), page, page_count);
        display_text_center(120, 49, text, DISPLAY_MINT, 1);
        draw_wrapped_slice(120, 73, translation, DISPLAY_WHITE, 214, 17,
                           session->hex_line_scroll, 8);
    } else {
        snprintf(text, sizeof(text), "%s %s",
                 i18n_text(I18N_DIVINATION_FOCUS),
                 divination_focus_name(state->hex_focus));
        display_text_center(120, 49, text, DISPLAY_YELLOW, 1);
        draw_wrapped_center(
            120, 73, divination_hexagram_line_text(state->hex_number, index),
            DISPLAY_WHITE, 214, 17, 4);
        const char *line_note =
            moving ? divination_changing_line_advice(
                         divination_changing_line_count(state->hex_values))
                   : i18n_text(I18N_DIVINATION_HEX_STATIC_LINE);
        draw_wrapped_center(120, 141, line_note, DISPLAY_MINT, 214, 17, 2);
        draw_wrapped_center(
            120, 175, divination_pet_message(state->hex_focus),
            DISPLAY_CREAM, 214, 17, 2);
    }
    draw_hexagram_tabs(session->hex_result_page);
}

#if APP_COMPACT_INPUT
static void draw_hexagram_reading_page(const divination_state_t *state,
                                       const divination_session_t *session)
{
    uint8_t changed_number =
        divination_hexagram_changed_number(state->hex_values);
    bool show_changed = session->hex_reading_show_changed != 0;
    uint8_t side_number = show_changed ? changed_number : state->hex_number;
    divination_reading_plan_t plan;
    divination_reading_plan(state->hex_values, &plan);
    uint8_t side_reference_count =
        divination_reading_side_reference_count(&plan, show_changed);
    uint8_t reference_count =
        side_reference_count == 0 ? 1 : side_reference_count;
    uint8_t reference_index =
        session->hex_reading_index % reference_count;
    const divination_reference_t *reference =
        side_reference_count == 0
            ? NULL
            : divination_reading_side_reference(
                  &plan, show_changed, reference_index);
    char selected_title[48];
    format_hexagram_title(selected_title, sizeof(selected_title), side_number);
    draw_hexagram_header(selected_title,
                         APP_COMPACT_INPUT ? "<> 确定" : "L/R A");
    draw_control_button(
        8, 31, 108, 19, i18n_text(I18N_DIVINATION_HEX_PRIMARY),
        !show_changed);
    draw_control_button(
        124, 31, 108, 19, i18n_text(I18N_DIVINATION_HEX_CHANGED),
        show_changed);

    char text[64];
    const char *original = "";
    const char *translation = "";
    char reference_title[64];
    if (reference == NULL) {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 show_changed
                     ? i18n_text(I18N_DIVINATION_HEX_CHANGED)
                     : i18n_text(I18N_DIVINATION_HEX_PRIMARY),
                 i18n_text(I18N_DIVINATION_HEX_JUDGMENT));
        original = divination_hexagram_text(side_number);
        translation = divination_hexagram_translation(side_number);
    } else if (reference->kind == DIVINATION_REFERENCE_PRIMARY_JUDGMENT) {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_PRIMARY),
                 i18n_text(I18N_DIVINATION_HEX_JUDGMENT));
        original = divination_hexagram_text(side_number);
        translation =
            divination_hexagram_translation(side_number);
    } else if (reference->kind == DIVINATION_REFERENCE_CHANGED_JUDGMENT) {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_CHANGED),
                 i18n_text(I18N_DIVINATION_HEX_JUDGMENT));
        original = divination_hexagram_text(side_number);
        translation =
            divination_hexagram_translation(side_number);
    } else if (reference->kind == DIVINATION_REFERENCE_PRIMARY_LINE) {
        uint8_t line = reference->line_index < DIVINATION_HEX_LINES
                           ? reference->line_index : 0;
        original = divination_hexagram_line_text(side_number, line);
        translation = divination_hexagram_line_translation(
            side_number, line);
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_PRIMARY),
                 divination_hexagram_line_title(
                     line, state->hex_values[line]));
    } else if (reference->kind == DIVINATION_REFERENCE_CHANGED_LINE) {
        uint8_t line = reference->line_index < DIVINATION_HEX_LINES
                           ? reference->line_index : 0;
        uint8_t value = state->hex_values[line];
        uint8_t changed =
            value == 6u ? 7u : value == 9u ? 8u : value;
        original = divination_hexagram_line_text(side_number, line);
        translation =
            divination_hexagram_line_translation(side_number, line);
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_CHANGED),
                 divination_hexagram_line_title(line, changed));
    } else {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 divination_hexagram_name(state->hex_number),
                 i18n_text(I18N_DIVINATION_HEX_USE_LINE));
        original = divination_hexagram_use_text(side_number);
        translation =
            divination_hexagram_use_translation(side_number);
    }

    draw_panel(8, 53, 224, 159);
    display_text(12, 57, reference_title, DISPLAY_YELLOW, 1);
    snprintf(text, sizeof(text), "%u/%u", reference_index + 1u,
             reference_count);
    display_text_right(228, 57, text, DISPLAY_CREAM, 1);
    const char *body =
        session->hex_reading_show_translation ? translation : original;
    draw_wrapped_slice(120, 75, body, DISPLAY_WHITE, 214, 17, 0, 6);
    draw_wrapped_center(
        120, 179, divination_pet_message(state->hex_focus),
        DISPLAY_YELLOW, 214, 17, 2);
    draw_hexagram_tabs(session->hex_result_page);
}
#else
static void draw_hexagram_reading_page(const divination_state_t *state,
                                       const divination_session_t *session,
                                       const char *header_title)
{
    uint8_t changed_number =
        divination_hexagram_changed_number(state->hex_values);
    divination_reading_plan_t plan;
    divination_reading_plan(state->hex_values, &plan);
    uint8_t reference_count =
        plan.reference_count == 0 ? 1 : plan.reference_count;
    uint8_t reference_index =
        session->hex_reading_index % reference_count;
    const divination_reference_t *reference =
        plan.reference_count == 0
            ? &(divination_reference_t){
                  .kind = DIVINATION_REFERENCE_PRIMARY_JUDGMENT,
                  .line_index = 0,
              }
            : &plan.references[reference_index];
    draw_hexagram_header(header_title, "L/R A");
    char text[64];
    snprintf(text, sizeof(text), "%s %s",
             i18n_text(I18N_DIVINATION_HEX_CHANGED),
             changed_number == state->hex_number
                 ? i18n_text(I18N_DIVINATION_HEX_NO_CHANGE)
                 : divination_hexagram_name(changed_number));
    display_text_center(120, 31, text, DISPLAY_MINT, 1);

    const char *original = "";
    const char *translation = "";
    char reference_title[64];
    if (reference->kind == DIVINATION_REFERENCE_PRIMARY_JUDGMENT) {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_PRIMARY),
                 i18n_text(I18N_DIVINATION_HEX_JUDGMENT));
        original = divination_hexagram_text(state->hex_number);
        translation =
            divination_hexagram_translation(state->hex_number);
    } else if (reference->kind == DIVINATION_REFERENCE_CHANGED_JUDGMENT) {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_CHANGED),
                 i18n_text(I18N_DIVINATION_HEX_JUDGMENT));
        original = divination_hexagram_text(changed_number);
        translation =
            divination_hexagram_translation(changed_number);
    } else if (reference->kind == DIVINATION_REFERENCE_PRIMARY_LINE) {
        uint8_t line = reference->line_index < DIVINATION_HEX_LINES
                           ? reference->line_index : 0;
        original = divination_hexagram_line_text(state->hex_number, line);
        translation = divination_hexagram_line_translation(
            state->hex_number, line);
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_PRIMARY),
                 divination_hexagram_line_title(
                     line, state->hex_values[line]));
    } else if (reference->kind == DIVINATION_REFERENCE_CHANGED_LINE) {
        uint8_t line = reference->line_index < DIVINATION_HEX_LINES
                           ? reference->line_index : 0;
        uint8_t value = state->hex_values[line];
        uint8_t changed =
            value == 6u ? 7u : value == 9u ? 8u : value;
        original = divination_hexagram_line_text(changed_number, line);
        translation =
            divination_hexagram_line_translation(changed_number, line);
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 i18n_text(I18N_DIVINATION_HEX_CHANGED),
                 divination_hexagram_line_title(line, changed));
    } else {
        snprintf(reference_title, sizeof(reference_title), "%s %s",
                 divination_hexagram_name(state->hex_number),
                 i18n_text(I18N_DIVINATION_HEX_USE_LINE));
        original = divination_hexagram_use_text(state->hex_number);
        translation =
            divination_hexagram_use_translation(state->hex_number);
    }

    draw_panel(8, 51, 224, 161);
    display_text(12, 55, reference_title, DISPLAY_YELLOW, 1);
    snprintf(text, sizeof(text), "%u/%u", reference_index + 1u,
             reference_count);
    display_text_right(228, 55, text, DISPLAY_CREAM, 1);
    const char *body =
        session->hex_reading_show_translation ? translation : original;
    draw_wrapped_slice(120, 73, body, DISPLAY_WHITE, 214, 17, 0, 6);
    draw_wrapped_center(
        120, 178, divination_pet_message(state->hex_focus),
        DISPLAY_YELLOW, 214, 17, 2);
    draw_hexagram_tabs(session->hex_result_page);
}
#endif

static const char *najia_compact_spirit(uint8_t spirit)
{
    if (i18n_language() == APP_LANGUAGE_ZH) {
        return najia_spirit_name(spirit);
    }
    static const char *const names[6] = {
        "AZ", "BR", "CH", "SN", "TG", "TT",
    };
    return names[spirit % 6u];
}

static const char *najia_compact_relative(uint8_t relative)
{
    if (i18n_language() == APP_LANGUAGE_ZH) {
        return najia_relative_name(relative);
    }
    static const char *const names[5] = {
        "PAR", "SIB", "SON", "WEA", "OFF",
    };
    return names[relative % 5u];
}

static const char *najia_compact_element(uint8_t element)
{
    if (i18n_language() == APP_LANGUAGE_ZH) {
        return najia_element_name(element);
    }
    static const char *const names[5] = {
        "WD", "FR", "ER", "MT", "WT",
    };
    return names[element % 5u];
}

static const char *najia_compact_vitality(uint8_t vitality)
{
    if (i18n_language() == APP_LANGUAGE_ZH) {
        return najia_vitality_name(vitality);
    }
    static const char *const names[5] = {
        "G", "A", "R", "T", "D",
    };
    return names[vitality % 5u];
}

static void draw_hexagram_najia_page(const divination_state_t *state,
                                     const divination_session_t *session,
                                     const char *header_title,
                                     uint32_t epoch)
{
    najia_chart_t chart;
    struct tm local_time;
    time_t timestamp = (time_t)epoch;
    localtime_r(&timestamp, &local_time);
    najia_build(&chart, state->hex_values, &local_time);
    draw_hexagram_header(header_title, "<>");

    static const uint8_t branch_elements[12] = {
        NAJIA_ELEMENT_WATER, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_WOOD,
        NAJIA_ELEMENT_WOOD, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_FIRE,
        NAJIA_ELEMENT_FIRE, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_METAL,
        NAJIA_ELEMENT_METAL, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_WATER,
    };
    uint8_t month_element =
        branch_elements[chart.month_branch % 12u];
    char text[80];
    const char *month_label =
        i18n_language() == APP_LANGUAGE_ZH ? "月建" : "MON";
    const char *day_label =
        i18n_language() == APP_LANGUAGE_ZH ? "日辰" : "DAY";
    snprintf(text, sizeof(text), "%s %s%s  %s %s%s",
             month_label,
             najia_branch_name(chart.month_branch),
             najia_compact_element(month_element),
             day_label,
             najia_stem_name(chart.day_stem),
             najia_branch_name(chart.day_branch));
    display_text_center(120, 31, text, DISPLAY_CREAM, 1);

    const char *palace_label =
        i18n_language() == APP_LANGUAGE_ZH ? "宫位" : "PAL";
    const char *void_label =
        i18n_language() == APP_LANGUAGE_ZH ? "旬空" : "VOID";
    snprintf(text, sizeof(text), "%s %s%s  %s %s%s",
             palace_label,
             najia_palace_name(chart.palace),
             najia_compact_element(chart.palace_element),
             void_label,
             najia_branch_name(chart.xun_empty_first),
             najia_branch_name(chart.xun_empty_second));
    display_text_center(120, 49, text, DISPLAY_MINT, 1);

    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        uint8_t index = (uint8_t)(DIVINATION_HEX_LINES - 1u - i);
        const najia_line_t *line = &chart.lines[index];
        int y = 70 + i * 18;
        display_text_center(18, y - 5, najia_compact_spirit(line->spirit),
                            line->moving ? DISPLAY_CORAL : DISPLAY_CREAM, 1);
        display_text_center(55, y - 5,
                            najia_compact_relative(line->relative),
                            DISPLAY_WHITE, 1);
        snprintf(text, sizeof(text), "%s%s",
                 najia_branch_name(line->branch),
                 najia_compact_element(line->element));
        display_text_center(96, y - 5, text, DISPLAY_CREAM, 1);
        const char *role =
            line->world ? i18n_text(I18N_DIVINATION_HEX_WORLD) :
            line->response ? i18n_text(I18N_DIVINATION_HEX_RESPONSE) : "";
        display_text_center(126, y - 5, role, DISPLAY_YELLOW, 1);
        display_text_center(146, y - 5,
                            najia_compact_vitality(line->vitality),
                            DISPLAY_MINT, 1);
        bool primary_yang =
            state->hex_values[index] == 7u ||
            state->hex_values[index] == 9u;
        bool changed_yang =
            state->hex_values[index] == 6u ? true :
            state->hex_values[index] == 9u ? false : primary_yang;
        draw_hexagram_glyph(
            163, y, 22, primary_yang, s_gold);
        if (line->moving) {
            display_text(189, y - 5, ">", DISPLAY_CORAL, 1);
        }
        draw_hexagram_glyph(
            202, y, 28, changed_yang,
            line->moving ? DISPLAY_MINT : s_muted);
    }

    draw_panel(8, 178, 224, 36);
    snprintf(text, sizeof(text), "%s %s",
             i18n_text(I18N_DIVINATION_HEX_USE_GOD),
             najia_focus_use_god_name(state->hex_focus));
    display_text_center(120, 181, text, DISPLAY_YELLOW, 1);
    display_text_center(120, 198, divination_focus_name(state->hex_focus),
                        DISPLAY_CREAM, 1);
    draw_hexagram_tabs(session->hex_result_page);
}

static void draw_hexagram_page(const divination_state_t *state,
                               const divination_session_t *session,
                               uint32_t epoch, uint32_t day_key,
                               uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(48, 72, 121));
    bool committed = session->hex_result_visible != 0 &&
                     state->hex_day == day_key &&
                     state->hex_number > 0;
    bool complete = committed ||
                    session->hex_toss_count >= DIVINATION_HEX_LINES;
    char header_title[48];
    if (committed) {
        format_hexagram_title(header_title, sizeof(header_title),
                              state->hex_number);
        if (session->hex_result_page == DIVINATION_HEX_PAGE_LINES) {
            draw_hexagram_line_page(state, session, header_title);
        } else if (session->hex_result_page == DIVINATION_HEX_PAGE_READING) {
#if APP_COMPACT_INPUT
            draw_hexagram_reading_page(state, session);
#else
            draw_hexagram_reading_page(state, session, header_title);
#endif
        } else if (session->hex_result_page == DIVINATION_HEX_PAGE_NAJIA) {
            draw_hexagram_najia_page(state, session, header_title, epoch);
        } else {
            draw_hexagram_chart_page(state, session, header_title);
        }
        return;
    } else {
        snprintf(header_title, sizeof(header_title), "%s",
                 i18n_text(I18N_DIVINATION_HEXAGRAM));
    }
    draw_hexagram_header(
        header_title, i18n_text(I18N_DIVINATION_HEX_FOCUS));

    const uint8_t *values = committed ? state->hex_values
                                      : session->hex_values;
    uint8_t count = committed ? DIVINATION_HEX_LINES
                              : session->hex_toss_count;
    draw_hexagram_lines(values, count, 56, 35, s_gold);
    if (!complete && session->hex_toss_count < DIVINATION_HEX_LINES) {
        uint32_t elapsed = now_ms - session->animation_started_ms;
        int bob = session->animation_kind == DIVINATION_ANIM_HEX_LINE &&
                          elapsed < 360u
                      ? (int)((elapsed / 55u) & 1u) * 5 - 2 : 0;
        draw_panel(145, 31, 87, 105);
        display_text_center(
            188, 35, i18n_text(I18N_DIVINATION_HEX_FOCUS),
            DISPLAY_YELLOW, 1);
        display_fill_circle(160, 65 + bob, 9, s_gold);
        display_fill_circle(188, 73 - bob, 9, s_gold);
        display_fill_circle(216, 65 + bob, 9, s_gold);
        display_text_center(188, 67, APP_COMPACT_INPUT ? "确定" : "A",
                            s_deep, 1);
        char text[40];
        snprintf(text, sizeof(text), "%s %u/%u",
                 i18n_text(I18N_DIVINATION_TOSS),
                 session->hex_toss_count, DIVINATION_HEX_LINES);
        display_text_center(188, 91, text, DISPLAY_WHITE, 1);
        display_text_center(188, 113,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_DIVINATION_A_TOSS_COMPACT
                                          : I18N_DIVINATION_A_TOSS),
                            DISPLAY_YELLOW, 1);
    } else {
        draw_panel(145, 31, 87, 105);
        display_text_center(
            188, 35, i18n_text(I18N_DIVINATION_HEX_FOCUS),
            DISPLAY_YELLOW, 1);
        display_text_center(188, 82,
                            i18n_text(I18N_DIVINATION_HEX_COMPLETE),
                            DISPLAY_WHITE, 1);
    }
    draw_panel(8, 174, 224, 40);
    display_text_center(120, 177, i18n_text(I18N_DIVINATION_FOCUS),
                        DISPLAY_WHITE, 1);
    display_text_center(120, 195,
                        divination_focus_name(session->hex_focus),
                        DISPLAY_YELLOW, 1);
}

static void draw_die_face(int x, int y, uint8_t value, bool rolling,
                          uint32_t now_ms)
{
    int bob = rolling ? (int)((now_ms / 70u + (uint32_t)x) % 5u) : 0;
    display_fill_rect(x + 4, y + 35, 28, 5, DISPLAY_BLACK);
    display_round_rect(x, y - bob, 36, 36, 6, DISPLAY_WHITE);
    display_rect(x + 2, y + 2 - bob, 32, 32, DISPLAY_GRAY);
    uint8_t shown = rolling
                        ? (uint8_t)((now_ms / 55u + (uint32_t)x / 5u) % 6u + 1u)
                        : value;
    if (shown == 0u) {
        display_text_center(x + 18, y + 8 - bob, "?", s_deep, 1);
        return;
    }
    static const int8_t pip_offsets[6][12] = {
        {18, 18},
        {9, 9, 27, 27},
        {9, 9, 18, 18, 27, 27},
        {9, 9, 27, 9, 9, 27, 27, 27},
        {9, 9, 27, 9, 18, 18, 9, 27, 27, 27},
        {9, 9, 9, 18, 9, 27, 27, 9, 27, 18, 27, 27},
    };
    for (uint8_t i = 0; i < shown; ++i) {
        display_fill_circle(x + pip_offsets[shown - 1u][i * 2],
                            y + pip_offsets[shown - 1u][i * 2 + 1] - bob,
                            shown == 1u ? 4 : 3, s_deep);
    }
}

static void draw_dice_page(const divination_state_t *state,
                           const divination_session_t *session,
                           uint32_t epoch, uint32_t day_key,
                           uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(65, 50, 108));
    draw_header(i18n_text(I18N_DIVINATION_DICE));
    bool free_reroll =
        divination_dice_reroll_pending(state, day_key);
    uint8_t free_left =
        divination_dice_free_remaining(state, epoch, day_key);
    char status[48];
    if (free_reroll) {
        snprintf(status, sizeof(status), "%s",
                 i18n_text(I18N_DIVINATION_DICE_FREE_REROLL));
    } else if (free_left > 0) {
        snprintf(status, sizeof(status), "%s %u/%u",
                 i18n_text(I18N_DIVINATION_FREE),
                 free_left, DIVINATION_DICE_FREE_ROLLS);
    } else {
        snprintf(status, sizeof(status), "%s %u %s",
                 i18n_text(I18N_DIVINATION_NEXT_PAID),
                 DIVINATION_DICE_PAID_COST,
                 i18n_text(I18N_COINS));
    }
    display_text_center(120, 35, status, DISPLAY_CREAM, 1);
    bool rolling = session->animation_kind == DIVINATION_ANIM_DICE &&
                   now_ms - session->animation_started_ms < 720u;
    bool has_result =
        session->dice_result_visible &&
        state->dice_day == day_key && state->dice_values[0] > 0;
    for (int i = 0; i < DIVINATION_DICE_COUNT; ++i) {
        draw_die_face(45 + i * 56, 61,
                      has_result ? state->dice_values[i] : 0,
                      rolling, now_ms);
    }
    draw_panel(10, 109, 220, 94);
    if (!rolling && has_result) {
        uint8_t sum = (uint8_t)(state->dice_values[0] +
                                state->dice_values[1] +
                                state->dice_values[2]);
        draw_dice_result(sum);
        const char *advice =
            divination_dice_outcome(sum) == DIVINATION_DICE_OUTCOME_REROLL
                ? i18n_text(APP_COMPACT_INPUT
                                ? I18N_DIVINATION_DICE_REROLL_HINT_COMPACT
                                : I18N_DIVINATION_DICE_REROLL_HINT)
                : divination_dice_advice(sum);
        draw_wrapped_center(120, 149, advice,
                            DISPLAY_WHITE, 204, 18, 2);
        display_text_center(120, 185,
                            i18n_text(I18N_DIVINATION_PLAYER_ONLY),
                            DISPLAY_MINT, 1);
    } else if (rolling) {
        display_text_center(120, 142,
                            i18n_text(I18N_DIVINATION_DICE_ROLLING),
                            DISPLAY_WHITE, 1);
        display_text_center(120, 169,
                            i18n_text(I18N_DIVINATION_PLAYER_ONLY),
                            DISPLAY_MINT, 1);
    } else {
        display_text_center(120, 142,
                            i18n_text(I18N_DIVINATION_DICE_READY),
                            DISPLAY_YELLOW, 1);
        display_text_center(120, 169,
                            i18n_text(I18N_DIVINATION_PLAYER_ONLY),
                            DISPLAY_MINT, 1);
    }
    draw_control_button(28, 211, 86, 25,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_DIVINATION_A_ROLL_COMPACT
                                      : I18N_DIVINATION_A_ROLL),
                        true);
    draw_control_button(126, 211, 86, 25,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_DIVINATION_BACK_MENU_COMPACT
                                      : I18N_DIVINATION_BACK_MENU),
                        false);
}

void divination_ui_draw(const divination_state_t *state,
                        const divination_session_t *session,
                        const pet_state_t *pet, uint32_t epoch,
                        uint32_t day_key, uint32_t now_ms)
{
    (void)pet;
    if (state == NULL || session == NULL) {
        return;
    }
    switch ((divination_page_t)session->page) {
    case DIVINATION_PAGE_DRAW:
        draw_draw_page(state, session, epoch, day_key, now_ms);
        break;
    case DIVINATION_PAGE_HEXAGRAM:
        draw_hexagram_page(state, session, epoch, day_key, now_ms);
        break;
    case DIVINATION_PAGE_DICE:
        draw_dice_page(state, session, epoch, day_key, now_ms);
        break;
    default:
        draw_menu(state, session, epoch, day_key, now_ms);
        break;
    }
}
