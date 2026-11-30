#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "divination.h"

typedef enum {
    NAJIA_ELEMENT_WOOD = 0,
    NAJIA_ELEMENT_FIRE,
    NAJIA_ELEMENT_EARTH,
    NAJIA_ELEMENT_METAL,
    NAJIA_ELEMENT_WATER,
} najia_element_t;

typedef enum {
    NAJIA_RELATIVE_PARENT = 0,
    NAJIA_RELATIVE_BROTHER,
    NAJIA_RELATIVE_CHILD,
    NAJIA_RELATIVE_WEALTH,
    NAJIA_RELATIVE_OFFICER,
} najia_relative_t;

typedef enum {
    NAJIA_SPIRIT_AZURE_DRAGON = 0,
    NAJIA_SPIRIT_VERMILION_BIRD,
    NAJIA_SPIRIT_HOOKED_CHEN,
    NAJIA_SPIRIT_TENG_SNAKE,
    NAJIA_SPIRIT_WHITE_TIGER,
    NAJIA_SPIRIT_BLACK_TORTOISE,
} najia_spirit_t;

typedef enum {
    NAJIA_VITALITY_PROSPEROUS = 0,
    NAJIA_VITALITY_SUPPORTED,
    NAJIA_VITALITY_RESTING,
    NAJIA_VITALITY_TRAPPED,
    NAJIA_VITALITY_DEAD,
} najia_vitality_t;

typedef struct {
    uint8_t branch;
    uint8_t element;
    uint8_t relative;
    uint8_t spirit;
    uint8_t vitality;
    uint8_t changed_branch;
    uint8_t changed_element;
    uint8_t changed_relative;
    bool moving;
    bool world;
    bool response;
} najia_line_t;

typedef struct {
    uint8_t palace;
    uint8_t palace_element;
    uint8_t world_line;
    uint8_t response_line;
    uint8_t month_branch;
    uint8_t day_stem;
    uint8_t day_branch;
    uint8_t xun_empty_first;
    uint8_t xun_empty_second;
    najia_line_t lines[DIVINATION_HEX_LINES];
} najia_chart_t;

void najia_build(najia_chart_t *chart,
                 const uint8_t values[DIVINATION_HEX_LINES],
                 const struct tm *local_time);
uint8_t najia_hexagram_palace(uint8_t hexagram_number);
const char *najia_stem_name(uint8_t stem);
const char *najia_branch_name(uint8_t branch);
const char *najia_element_name(uint8_t element);
const char *najia_relative_name(uint8_t relative);
const char *najia_spirit_name(uint8_t spirit);
const char *najia_vitality_name(uint8_t vitality);
const char *najia_palace_name(uint8_t palace);
const char *najia_focus_use_god_name(uint8_t focus);
