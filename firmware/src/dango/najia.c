#include "najia.h"

#include <stddef.h>
#include <string.h>

#include "i18n.h"

typedef enum {
    NAJIA_TRIGRAM_QIAN = 0,
    NAJIA_TRIGRAM_DUI,
    NAJIA_TRIGRAM_LI,
    NAJIA_TRIGRAM_ZHEN,
    NAJIA_TRIGRAM_XUN,
    NAJIA_TRIGRAM_KAN,
    NAJIA_TRIGRAM_GEN,
    NAJIA_TRIGRAM_KUN,
} najia_trigram_t;

static const uint8_t s_palace_hexagrams[8][8] = {
    {1, 44, 33, 12, 20, 23, 35, 14},
    {29, 60, 3, 63, 49, 55, 36, 7},
    {52, 22, 26, 41, 38, 10, 61, 53},
    {51, 16, 40, 32, 46, 48, 28, 17},
    {57, 9, 37, 42, 25, 21, 27, 18},
    {30, 56, 50, 64, 4, 59, 6, 13},
    {2, 24, 19, 11, 34, 43, 5, 8},
    {58, 47, 45, 31, 39, 15, 62, 54},
};

static const uint8_t s_world_positions[8] = {6, 1, 2, 3, 4, 5, 4, 3};
static const uint8_t s_palace_elements[8] = {
    NAJIA_ELEMENT_METAL,
    NAJIA_ELEMENT_METAL,
    NAJIA_ELEMENT_FIRE,
    NAJIA_ELEMENT_WOOD,
    NAJIA_ELEMENT_WOOD,
    NAJIA_ELEMENT_WATER,
    NAJIA_ELEMENT_EARTH,
    NAJIA_ELEMENT_EARTH,
};

static const uint8_t s_trigram_branches[8][6] = {
    {0, 2, 4, 6, 8, 10},
    {5, 3, 1, 11, 9, 7},
    {3, 1, 11, 9, 7, 5},
    {0, 2, 4, 6, 8, 10},
    {1, 11, 9, 7, 5, 3},
    {2, 4, 6, 8, 10, 0},
    {4, 6, 8, 10, 0, 2},
    {7, 5, 3, 1, 11, 9},
};

static const int s_solar_term_minutes[24] = {
    0, 21208, 42467, 63836, 85337, 107014,
    128867, 150921, 173149, 195551, 218072, 240693,
    263343, 285989, 308563, 331033, 353350, 375494,
    397447, 419210, 440795, 462224, 483532, 504758,
};

static const uint8_t s_spirit_start_for_stem[10] = {
    0, 0, 1, 1, 2, 3, 4, 4, 5, 5,
};

static int64_t days_from_civil(int year, int month, int day)
{
    year -= month <= 2;
    int era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = (unsigned)(year - era * 400);
    unsigned doy = (153u * (unsigned)(month + (month > 2 ? -3 : 9)) + 2u) /
                       5u +
                   day - 1u;
    unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

static uint8_t solar_term_day(int year, uint8_t term_index)
{
    if (term_index >= 24u) {
        return 0;
    }
    int64_t base_seconds =
        days_from_civil(1900, 1, 6) * 86400 + 2 * 3600 + 5 * 60;
    int64_t milliseconds =
        (int64_t)(31556925974.7 * (double)(year - 1900)) +
        (int64_t)s_solar_term_minutes[term_index] * 60000 +
        base_seconds * 1000;
    int64_t z = milliseconds / 1000 / 86400 + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe =
        (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    unsigned mp = (5u * doy + 2u) / 153u;
    return (uint8_t)(doy - (153u * mp + 2u) / 5u + 1u);
}

static uint8_t element_for_branch(uint8_t branch)
{
    static const uint8_t elements[12] = {
        NAJIA_ELEMENT_WATER, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_WOOD,
        NAJIA_ELEMENT_WOOD, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_FIRE,
        NAJIA_ELEMENT_FIRE, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_METAL,
        NAJIA_ELEMENT_METAL, NAJIA_ELEMENT_EARTH, NAJIA_ELEMENT_WATER,
    };
    return elements[branch % 12u];
}

static bool element_generates(uint8_t source, uint8_t target)
{
    return (source == NAJIA_ELEMENT_WOOD &&
            target == NAJIA_ELEMENT_FIRE) ||
           (source == NAJIA_ELEMENT_FIRE &&
            target == NAJIA_ELEMENT_EARTH) ||
           (source == NAJIA_ELEMENT_EARTH &&
            target == NAJIA_ELEMENT_METAL) ||
           (source == NAJIA_ELEMENT_METAL &&
            target == NAJIA_ELEMENT_WATER) ||
           (source == NAJIA_ELEMENT_WATER &&
            target == NAJIA_ELEMENT_WOOD);
}

static bool element_controls(uint8_t source, uint8_t target)
{
    return (source == NAJIA_ELEMENT_WOOD &&
            target == NAJIA_ELEMENT_EARTH) ||
           (source == NAJIA_ELEMENT_EARTH &&
            target == NAJIA_ELEMENT_WATER) ||
           (source == NAJIA_ELEMENT_WATER &&
            target == NAJIA_ELEMENT_FIRE) ||
           (source == NAJIA_ELEMENT_FIRE &&
            target == NAJIA_ELEMENT_METAL) ||
           (source == NAJIA_ELEMENT_METAL &&
            target == NAJIA_ELEMENT_WOOD);
}

static uint8_t relative_for_elements(uint8_t palace, uint8_t line)
{
    if (line == palace) {
        return NAJIA_RELATIVE_BROTHER;
    }
    if (element_generates(line, palace)) {
        return NAJIA_RELATIVE_PARENT;
    }
    if (element_generates(palace, line)) {
        return NAJIA_RELATIVE_CHILD;
    }
    if (element_controls(line, palace)) {
        return NAJIA_RELATIVE_OFFICER;
    }
    return NAJIA_RELATIVE_WEALTH;
}

static uint8_t vitality_for_month(uint8_t month, uint8_t line)
{
    if (month == line) {
        return NAJIA_VITALITY_PROSPEROUS;
    }
    if (element_generates(month, line)) {
        return NAJIA_VITALITY_SUPPORTED;
    }
    if (element_generates(line, month)) {
        return NAJIA_VITALITY_RESTING;
    }
    if (element_controls(line, month)) {
        return NAJIA_VITALITY_TRAPPED;
    }
    return NAJIA_VITALITY_DEAD;
}

static uint8_t trigram_from_lines(
    const uint8_t values[DIVINATION_HEX_LINES], uint8_t first)
{
    uint8_t bits = 0;
    for (uint8_t i = 0; i < 3; ++i) {
        uint8_t value = values[first + i];
        if (value == 7u || value == 9u) {
            bits |= (uint8_t)(1u << i);
        }
    }
    static const uint8_t trigram_for_bits[8] = {
        NAJIA_TRIGRAM_KUN, NAJIA_TRIGRAM_ZHEN, NAJIA_TRIGRAM_KAN,
        NAJIA_TRIGRAM_DUI, NAJIA_TRIGRAM_GEN, NAJIA_TRIGRAM_LI,
        NAJIA_TRIGRAM_XUN, NAJIA_TRIGRAM_QIAN,
    };
    return trigram_for_bits[bits & 7u];
}

uint8_t najia_hexagram_palace(uint8_t hexagram_number)
{
    for (uint8_t palace = 0; palace < 8; ++palace) {
        for (uint8_t i = 0; i < 8; ++i) {
            if (s_palace_hexagrams[palace][i] == hexagram_number) {
                return palace;
            }
        }
    }
    return 0;
}

void najia_build(najia_chart_t *chart,
                 const uint8_t values[DIVINATION_HEX_LINES],
                 const struct tm *local_time)
{
    if (chart == NULL || values == NULL || local_time == NULL) {
        return;
    }
    memset(chart, 0, sizeof(*chart));

    uint8_t primary_bits = 0;
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        if (values[i] == 7u || values[i] == 9u) {
            primary_bits |= (uint8_t)(1u << i);
        }
    }
    static const uint8_t king_wen[8][8] = {
        {1, 10, 13, 25, 44, 6, 33, 12},
        {43, 58, 49, 17, 28, 47, 31, 45},
        {14, 38, 30, 21, 50, 64, 56, 35},
        {34, 54, 55, 51, 32, 40, 62, 16},
        {9, 61, 37, 42, 57, 59, 53, 20},
        {5, 60, 63, 3, 48, 29, 39, 8},
        {26, 41, 22, 27, 18, 4, 52, 23},
        {11, 19, 36, 24, 46, 7, 15, 2},
    };
    uint8_t lower = trigram_from_lines(values, 0);
    uint8_t upper = trigram_from_lines(values, 3);
    uint8_t hexagram_number_value = king_wen[upper & 7u][lower & 7u];
    uint8_t palace = najia_hexagram_palace(hexagram_number_value);
    chart->palace = palace;
    chart->palace_element = s_palace_elements[palace];
    uint8_t palace_position = 0;
    for (uint8_t i = 0; i < 8; ++i) {
        if (s_palace_hexagrams[palace][i] == hexagram_number_value) {
            palace_position = i;
            break;
        }
    }
    chart->world_line = (uint8_t)(s_world_positions[palace_position] - 1u);
    chart->response_line =
        chart->world_line >= 3u ? (uint8_t)(chart->world_line - 3u)
                                : (uint8_t)(chart->world_line + 3u);

    int year = local_time->tm_year + 1900;
    int month = local_time->tm_mon + 1;
    int day = local_time->tm_mday;
    int64_t julian_day = days_from_civil(year, month, day) + 2440588;
    int64_t day_cycle = (julian_day - 11) % 60;
    if (day_cycle < 0) {
        day_cycle += 60;
    }
    chart->day_stem = (uint8_t)(day_cycle % 10);
    chart->day_branch = (uint8_t)(day_cycle % 12);
    uint8_t xun_group = (uint8_t)(day_cycle / 10);
    chart->xun_empty_first = (uint8_t)((10u + 12u - xun_group * 2u) % 12u);
    chart->xun_empty_second =
        (uint8_t)((chart->xun_empty_first + 1u) % 12u);

    uint8_t term_index = (uint8_t)((month - 1u) * 2u);
    uint8_t term_day = solar_term_day(year, term_index);
    uint8_t month_branch = (uint8_t)(month % 12);
    if (day < term_day) {
        month_branch = (uint8_t)((month_branch + 11u) % 12u);
    }
    chart->month_branch = month_branch;
    uint8_t month_element = element_for_branch(month_branch);
    uint8_t spirit_start = s_spirit_start_for_stem[chart->day_stem];

    uint8_t changed_values[DIVINATION_HEX_LINES];
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        changed_values[i] =
            values[i] == 6u ? 7u : values[i] == 9u ? 8u : values[i];
    }
    uint8_t changed_lower = trigram_from_lines(changed_values, 0);
    uint8_t changed_upper = trigram_from_lines(changed_values, 3);

    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        uint8_t trigram = i < 3u ? lower : upper;
        uint8_t changed_trigram = i < 3u ? changed_lower : changed_upper;
        najia_line_t *line = &chart->lines[i];
        line->branch = s_trigram_branches[trigram][i];
        line->element = element_for_branch(line->branch);
        line->relative =
            relative_for_elements(chart->palace_element, line->element);
        line->spirit = (uint8_t)((spirit_start + i) % 6u);
        line->vitality = vitality_for_month(month_element, line->element);
        line->changed_branch =
            s_trigram_branches[changed_trigram][i];
        line->changed_element = element_for_branch(line->changed_branch);
        line->changed_relative = relative_for_elements(
            chart->palace_element, line->changed_element);
        line->moving = values[i] == 6u || values[i] == 9u;
        line->world = i == chart->world_line;
        line->response = i == chart->response_line;
    }
}

const char *najia_stem_name(uint8_t stem)
{
    static const char *const zh[10] = {
        "甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸",
    };
    static const char *const en[10] = {
        "JIA", "YI", "BING", "DING", "WU", "JI", "GENG", "XIN",
        "REN", "GUI",
    };
    return i18n_language() == APP_LANGUAGE_ZH ? zh[stem % 10u]
                                              : en[stem % 10u];
}

const char *najia_branch_name(uint8_t branch)
{
    static const char *const zh[12] = {
        "子", "丑", "寅", "卯", "辰", "巳",
        "午", "未", "申", "酉", "戌", "亥",
    };
    static const char *const en[12] = {
        "ZI", "CH", "YI", "MA", "CE", "SI",
        "WU", "WE", "SH", "YO", "XU", "HA",
    };
    return i18n_language() == APP_LANGUAGE_ZH ? zh[branch % 12u]
                                              : en[branch % 12u];
}

const char *najia_element_name(uint8_t element)
{
    static const char *const zh[5] = {"木", "火", "土", "金", "水"};
    static const char *const en[5] = {
        "WOOD", "FIRE", "EARTH", "METAL", "WATER",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[element % 5u] : en[element % 5u];
}

const char *najia_relative_name(uint8_t relative)
{
    static const char *const zh[5] = {
        "父母", "兄弟", "子孙", "妻财", "官鬼",
    };
    static const char *const en[5] = {
        "PARENT", "SIBLING", "CHILD", "WEALTH", "OFFICER",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[relative % 5u] : en[relative % 5u];
}

const char *najia_spirit_name(uint8_t spirit)
{
    static const char *const zh[6] = {
        "青龙", "朱雀", "勾陈", "腾蛇", "白虎", "玄武",
    };
    static const char *const en[6] = {
        "AZURE", "BIRD", "CHEN", "SNAKE", "TIGER", "TURTLE",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[spirit % 6u] : en[spirit % 6u];
}

const char *najia_vitality_name(uint8_t vitality)
{
    static const char *const zh[5] = {"旺", "相", "休", "囚", "死"};
    static const char *const en[5] = {
        "STRONG", "SUPPORT", "REST", "TRAPPED", "WEAK",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[vitality % 5u] : en[vitality % 5u];
}

const char *najia_palace_name(uint8_t palace)
{
    static const char *const zh[8] = {
        "乾宫", "兑宫", "离宫", "震宫", "巽宫", "坎宫", "艮宫", "坤宫",
    };
    static const char *const en[8] = {
        "QIAN", "DUI", "LI", "ZHEN", "XUN", "KAN", "GEN", "KUN",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[palace % 8u] : en[palace % 8u];
}

const char *najia_focus_use_god_name(uint8_t focus)
{
    static const char *const zh[DIVINATION_FOCUS_COUNT] = {
        "世应", "官鬼", "世爻", "兄弟", "妻财", "父母", "父母",
        "父母", "子孙", "子孙", "父母", "子孙", "官鬼或妻财",
    };
    static const char *const en[DIVINATION_FOCUS_COUNT] = {
        "WORLD/RESPONSE", "OFFICER", "WORLD LINE", "SIBLING", "WEALTH",
        "PARENT", "PARENT", "PARENT", "CHILD", "CHILD", "PARENT",
        "CHILD", "OFFICER OR WEALTH",
    };
    if (focus >= DIVINATION_FOCUS_COUNT) {
        focus = 0;
    }
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[focus] : en[focus];
}
