#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#define DIVINATION_FORTUNE_COUNT 7
#define DIVINATION_FOCUS_COUNT 13
#define DIVINATION_HEX_LINES 6
#define DIVINATION_DICE_COUNT 3
#define DIVINATION_DICE_FREE_ROLLS 3
#define DIVINATION_DICE_PAID_COST 15
/* 三骰合计 4 至 10 为小，11 至 17 为大，3 和 18 为免费重掷。 */
#define DIVINATION_DICE_SMALL_MIN 4
#define DIVINATION_DICE_BIG_MIN 11
#define DIVINATION_DICE_BIG_MAX 17

typedef enum {
    DIVINATION_DICE_OUTCOME_REROLL = 0,
    DIVINATION_DICE_OUTCOME_SMALL,
    DIVINATION_DICE_OUTCOME_BIG,
} divination_dice_outcome_t;

typedef enum {
    DIVINATION_PAGE_MENU = 0,
    DIVINATION_PAGE_DRAW,
    DIVINATION_PAGE_HEXAGRAM,
    DIVINATION_PAGE_DICE,
} divination_page_t;

typedef enum {
    DIVINATION_ANIM_NONE = 0,
    DIVINATION_ANIM_DRAW,
    DIVINATION_ANIM_HEX_LINE,
    DIVINATION_ANIM_DICE,
} divination_animation_t;

typedef enum {
    DIVINATION_HEX_PAGE_CHART = 0,
    DIVINATION_HEX_PAGE_LINES,
    DIVINATION_HEX_PAGE_READING,
    DIVINATION_HEX_PAGE_NAJIA,
    DIVINATION_HEX_PAGE_COUNT,
} divination_hex_page_t;

typedef enum {
    DIVINATION_DRAW_PAGE_SIGN = 0,
    DIVINATION_DRAW_PAGE_READING,
    DIVINATION_DRAW_PAGE_COUNT,
} divination_draw_page_t;

typedef enum {
    DIVINATION_REFERENCE_PRIMARY_JUDGMENT = 0,
    DIVINATION_REFERENCE_CHANGED_JUDGMENT,
    DIVINATION_REFERENCE_PRIMARY_LINE,
    DIVINATION_REFERENCE_CHANGED_LINE,
    DIVINATION_REFERENCE_SPECIAL_USE,
} divination_reference_kind_t;

typedef struct {
    uint8_t kind;
    uint8_t line_index;
} divination_reference_t;

typedef struct {
    uint8_t moving_count;
    uint8_t reference_count;
    divination_reference_t references[2];
} divination_reading_plan_t;

typedef struct {
    uint32_t draw_day;
    uint32_t draw_epoch;
    uint32_t hex_day;
    uint32_t hex_epoch;
    uint32_t dice_day;
    uint32_t dice_epoch;
    uint32_t clock_high_water;
    uint16_t draw_count;
    uint16_t hex_count;
    uint16_t dice_count;
    uint8_t draw_fortune;
    uint8_t draw_focus;
    uint8_t draw_lucky_number;
    uint8_t hex_number;
    uint8_t hex_focus;
    uint8_t hex_values[DIVINATION_HEX_LINES];
    uint8_t dice_values[DIVINATION_DICE_COUNT];
    uint8_t dice_free_used;
} divination_state_t;

typedef struct {
    uint8_t page;
    uint8_t menu_index;
    uint8_t animation_kind;
    uint8_t animation_reveal_played;
    uint8_t hex_toss_count;
    uint8_t hex_focus;
    uint8_t draw_result_visible;
    uint8_t draw_selected_focus;
    uint8_t draw_result_page;
    uint8_t dice_result_visible;
    uint8_t hex_result_visible;
    uint8_t hex_result_page;
    uint8_t hex_selected_line;
    uint8_t hex_line_show_translation;
    uint8_t hex_line_scroll;
    uint8_t hex_reading_index;
    uint8_t hex_reading_show_changed;
    uint8_t hex_reading_show_translation;
    uint8_t hex_values[DIVINATION_HEX_LINES];
    uint32_t animation_started_ms;
} divination_session_t;

void divination_state_default(divination_state_t *state);
bool divination_state_valid(const divination_state_t *state);
uint32_t divination_day_key_from_tm(const struct tm *local_time);
void divination_session_reset(divination_session_t *session);

bool divination_draw_available(const divination_state_t *state,
                               uint32_t epoch, uint32_t day_key);
bool divination_hex_available(const divination_state_t *state,
                              uint32_t epoch, uint32_t day_key);
uint8_t divination_dice_free_remaining(const divination_state_t *state,
                                       uint32_t epoch, uint32_t day_key);
bool divination_dice_can_roll(const divination_state_t *state,
                              uint32_t epoch, uint32_t day_key);
bool divination_dice_reroll_pending(const divination_state_t *state,
                                    uint32_t day_key);
divination_dice_outcome_t divination_dice_outcome(uint8_t sum);
bool divination_sync_day(divination_state_t *state, uint32_t epoch,
                         uint32_t day_key);

bool divination_perform_draw(divination_state_t *state, uint32_t seed,
                             uint32_t epoch, uint32_t day_key);
bool divination_perform_draw_focused(divination_state_t *state, uint32_t seed,
                                     uint8_t focus, uint32_t epoch,
                                     uint32_t day_key);
bool divination_commit_hexagram(divination_state_t *state,
                                const uint8_t values[DIVINATION_HEX_LINES],
                                uint8_t focus, uint32_t epoch,
                                uint32_t day_key);
bool divination_roll_dice(divination_state_t *state, uint32_t seed,
                          uint32_t epoch, uint32_t day_key,
                          bool *paid);

uint32_t divination_result_seed(uint32_t pet_seed, uint32_t epoch,
                                uint32_t day_key, uint8_t method);
const char *divination_fortune_name(uint8_t fortune);
const char *divination_focus_name(uint8_t focus);
const char *divination_fortune_guidance(uint8_t fortune);
const char *divination_life_advice(uint8_t focus);
const char *divination_pet_message(uint8_t focus);
const char *divination_hexagram_name(uint8_t number);
const char *divination_hexagram_line_name(uint8_t value);
const char *divination_hexagram_line_title(uint8_t line_index,
                                           uint8_t value);
const char *divination_hexagram_line_text(uint8_t number,
                                          uint8_t line_index);
const char *divination_hexagram_line_translation(uint8_t number,
                                                 uint8_t line_index);
const char *divination_hexagram_advice(uint8_t number);
const char *divination_hexagram_text(uint8_t number);
const char *divination_hexagram_translation(uint8_t number);
uint8_t divination_hexagram_changed_number(
    const uint8_t values[DIVINATION_HEX_LINES]);
uint8_t divination_first_changing_line(
    const uint8_t values[DIVINATION_HEX_LINES]);
void divination_reading_plan(
    const uint8_t values[DIVINATION_HEX_LINES],
    divination_reading_plan_t *plan);
uint8_t divination_reading_side_reference_count(
    const divination_reading_plan_t *plan, bool changed);
const divination_reference_t *divination_reading_side_reference(
    const divination_reading_plan_t *plan, bool changed, uint8_t index);
const char *divination_hexagram_use_text(uint8_t number);
const char *divination_hexagram_use_translation(uint8_t number);
uint8_t divination_changing_line_count(
    const uint8_t values[DIVINATION_HEX_LINES]);
const char *divination_changing_line_advice(uint8_t count);
const char *divination_dice_advice(uint8_t sum);
