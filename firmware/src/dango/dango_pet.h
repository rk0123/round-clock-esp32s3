#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "rpg_state.h"
#include "weather.h"

typedef enum {
    PET_STAGE_EGG = 0,
    PET_STAGE_BABY,
    PET_STAGE_CHILD,
    PET_STAGE_TEEN,
    PET_STAGE_ADULT,
} pet_stage_t;

typedef enum {
    PET_PATH_BALANCED = 0,
    PET_PATH_CARING,
    PET_PATH_BATTLE,
} pet_path_t;

/* evolution_flags 位布局：bit0 自动睡眠，bit1-3 住院次数，bit4 夜间作息睡眠。 */
#define PET_STATE_FLAG_AUTO_SLEEP 0x0001u
#define PET_STATE_FLAG_NIGHT_SLEEP 0x0010u
/* 住院次数右移位数。 */
#define PET_STATE_FLAG_HOSPITAL_COUNT_SHIFT 1u
/* 3 位住院计数器掩码，最大保存 7 次。 */
#define PET_STATE_FLAG_HOSPITAL_COUNT_MASK  0x000Eu
/* 当前允许使用的 evolution_flags 位；新增标志必须同步扩展此掩码。 */
#define PET_STATE_FLAG_VALID_MASK           0x001Fu

typedef enum {
    PET_SHOP_RICE_BALL = 0,
    PET_SHOP_BERRY_TART,
    PET_SHOP_FISH_BUN,
    PET_SHOP_PUMPKIN_SOUP,
    PET_SHOP_HONEY_MILK,
    PET_SHOP_ENERGY_JELLY,
    PET_SHOP_HEARTY_BENTO,
    PET_SHOP_STAR_FRUIT,
    /* 0-63 是 64 种食物保留编号，64 之后才是护理与装扮商品。 */
    PET_SHOP_PROTEIN = 64,
    PET_SHOP_SOAP,
    PET_SHOP_RIBBON,
    PET_SHOP_CROWN,
    PET_SHOP_BLANKET_CORAL,
    PET_SHOP_BLANKET_MINT,
    PET_SHOP_BLANKET_LAVENDER,
    PET_SHOP_BLANKET_LEMON,
    PET_SHOP_BLANKET_SKY,
    PET_SHOP_BLANKET_CHERRY,
    PET_SHOP_BLANKET_OCEAN,
    PET_SHOP_BLANKET_FOREST,
    PET_SHOP_BLANKET_GALAXY,
    PET_SHOP_BLANKET_RAINBOW,
    PET_SHOP_FLOOR_WOOD,
    PET_SHOP_FLOOR_SAKURA,
    PET_SHOP_FLOOR_OCEAN_TILE,
    PET_SHOP_FLOOR_MEADOW_TILE,
    PET_SHOP_FLOOR_GALAXY_STONE,
    PET_SHOP_WALL_MINT,
    PET_SHOP_WALL_SAKURA,
    PET_SHOP_WALL_OCEAN,
    PET_SHOP_WALL_FOREST,
    PET_SHOP_WALL_GALAXY,
    /* New decor IDs stay appended so older enum-based data keeps its values. */
    PET_SHOP_FLOOR_CREAM_CHECKER,
    PET_SHOP_FLOOR_WARM_BRICK,
    PET_SHOP_FLOOR_MOON_MARBLE,
    PET_SHOP_WALL_CLOUD,
    PET_SHOP_WALL_PEACH_STRIPE,
    PET_SHOP_WALL_LATTE_BRICK,
    PET_SHOP_ITEM_COUNT,
} pet_shop_item_t;

typedef enum {
    PET_SHOP_OK = 0,
    PET_SHOP_NOT_ENOUGH,
    PET_SHOP_OWNED,
    PET_SHOP_NO_NEED,
} pet_shop_result_t;

typedef enum {
    PET_PROFILE_CARE_MEAL = 0,
    PET_PROFILE_CARE_SNACK,
    PET_PROFILE_CARE_CLEAN,
    PET_PROFILE_CARE_PET,
    PET_PROFILE_CARE_MEDICINE,
    PET_PROFILE_CARE_DISCIPLINE,
} pet_profile_care_t;

typedef enum {
    PET_PERSONALITY_ENERGY = 0,
    PET_PERSONALITY_PERCEPTION,
    PET_PERSONALITY_DECISION,
    PET_PERSONALITY_LIFESTYLE,
    PET_PERSONALITY_AXIS_COUNT,
} pet_personality_axis_t;

typedef struct {
    int16_t energy;
    int16_t perception;
    int16_t decision;
    int16_t lifestyle;
    uint16_t observations;
} pet_personality_t;

typedef struct {
    uint16_t bond;
    uint16_t care_actions;
    uint16_t games_played;
    uint16_t explore_runs;
    uint16_t routine_points;
    uint8_t favorite_food;
    uint8_t favorite_game;
    uint8_t favorite_period;
    pet_personality_t personality;
    uint8_t daily_feed;
    uint8_t daily_clean;
    uint8_t daily_play;
    bool daily_claimed;
    uint8_t streak_days;
    uint32_t day_key;
    uint32_t last_active_day;
    uint32_t seed;
} pet_profile_t;

typedef enum {
    PET_DISEASE_NONE = 0,
    PET_DISEASE_COLD,
    PET_DISEASE_STOMACH,
    PET_DISEASE_FEVER,
} pet_disease_type_t;

typedef enum {
    PET_MEDICINE_NONE = 0,
    PET_MEDICINE_COLD,
    PET_MEDICINE_STOMACH,
    PET_MEDICINE_FEVER,
} pet_medicine_t;

typedef enum {
    PET_DISEASE_PHASE_NONE = 0,
    PET_DISEASE_PHASE_ACTIVE,
    PET_DISEASE_PHASE_TREATING,
    PET_DISEASE_PHASE_REVIEW,
    PET_DISEASE_PHASE_HOSPITAL,
    PET_DISEASE_PHASE_POST_HOSPITAL,
} pet_disease_phase_t;

typedef enum {
    PET_TREATMENT_OK = 0,
    PET_TREATMENT_NOT_SICK,
    PET_TREATMENT_WRONG,
    PET_TREATMENT_WAITING,
    PET_TREATMENT_NOT_READY,
    PET_TREATMENT_CURED,
    PET_TREATMENT_NEEDS_CARE,
    PET_TREATMENT_HOSPITALIZED,
} pet_treatment_result_t;

typedef enum {
    PET_ACTION_OK = 0,
    PET_ACTION_RECOVERING,
    PET_ACTION_FULL,
    PET_ACTION_TOO_TIRED,
    PET_ACTION_NOT_SICK,
    PET_ACTION_ASLEEP,
    PET_ACTION_ALREADY_CLEAN,
    PET_ACTION_HOSPITALIZED,
    PET_ACTION_TOO_HUNGRY,
    PET_ACTION_TOO_DIRTY,
    PET_ACTION_REFUSED,
} pet_action_result_t;

typedef enum {
    PET_BLANKET_CORAL = 0,
    PET_BLANKET_MINT,
    PET_BLANKET_LAVENDER,
    PET_BLANKET_LEMON,
    PET_BLANKET_COLOR_COUNT,
} pet_blanket_color_t;

/* 旧 accessory 位布局；10 色被子已改用独立 bedding 存档。 */
/* 蝴蝶结占用 bit0。 */
#define PET_ACCESSORY_RIBBON       0x0001u
/* 小皇冠占用 bit1。 */
#define PET_ACCESSORY_CROWN        0x0002u
/* 旧版四色被子当前颜色的位移和掩码。 */
#define PET_BLANKET_COLOR_SHIFT    2u
#define PET_BLANKET_COLOR_MASK     0x000Cu
/* 旧版四色被子拥有状态的位移和掩码，仅用于迁移。 */
#define PET_BLANKET_OWNED_SHIFT    4u
#define PET_BLANKET_OWNED_MASK     0x0070u

typedef struct {
    uint8_t stage;
    uint8_t path;
    uint8_t asleep;
    uint8_t sick;

    uint16_t hunger;
    uint16_t happiness;
    uint16_t energy;
    uint16_t hygiene;
    uint16_t health;
    uint16_t discipline;
    uint16_t strength;

    uint32_t age_seconds;
    uint16_t weight;
    uint16_t coins;
    uint16_t care_score;
    uint16_t care_mistakes;
    uint16_t training_count;
    uint16_t battle_wins;
    uint16_t best_dino_score;
    uint16_t best_train_score;
    uint16_t best_battle_score;
    uint16_t best_memory_score;
    uint16_t best_rhythm_score;
    uint16_t best_jump_score;
    uint16_t best_fish_score;
    uint16_t best_dig_score;
    uint16_t best_snack_score;
    uint16_t best_simon_score;
    uint16_t seeds_found;
    uint16_t best_explore_score;
    uint16_t best_boss_score;
    uint16_t accessories;
    uint32_t explore_found_mask[10];

    uint16_t hatch_progress;
    uint16_t poops;
    uint16_t neglect_seconds;
    uint16_t poop_timer_seconds;
    uint16_t evolution_flags;
    pet_profile_t profile;
    uint16_t disease_seconds;
    uint16_t treatment_seconds;
    uint16_t frailty_seconds;
    uint8_t disease_type;
    uint8_t medicine_type;
    uint8_t disease_phase;
    uint8_t failed_treatments;
    pet_rpg_state_t rpg;
} pet_state_t;

typedef struct {
    bool pooped;
    bool became_sick;
    bool recovered;
    bool evolved;
    bool hatched;
    bool hospitalized;
    bool discharged;
    bool disease_review_ready;
    bool evolution_setback;
    bool needs_attention;
    uint32_t elapsed_seconds;
} pet_tick_result_t;

typedef struct {
    int score;
    int coins;
    int happiness;
    int energy;
    int strength;
    int health;
    int seeds;
    uint32_t seed_mask[10];
    bool victory;
    bool count_battle_win;
} pet_game_reward_t;

void pet_state_default(pet_state_t *pet);
void pet_state_new(pet_state_t *pet, pet_path_t path);
bool pet_state_valid(const pet_state_t *pet);
void pet_tick(pet_state_t *pet, uint32_t elapsed_seconds, pet_tick_result_t *result);
void pet_tick_environment(pet_state_t *pet, uint32_t elapsed_seconds,
                          const weather_pet_effect_t *weather,
                          pet_tick_result_t *result);
void pet_tick_age_only(pet_state_t *pet, uint32_t elapsed_seconds,
                       pet_tick_result_t *result);
void pet_tick_travel(pet_state_t *pet, uint32_t elapsed_seconds,
                     pet_tick_result_t *result);
void pet_tick_travel_environment(pet_state_t *pet, uint32_t elapsed_seconds,
                                 const weather_pet_effect_t *weather,
                                 pet_tick_result_t *result);
void pet_note_food_consumed(pet_state_t *pet, uint16_t hunger_units);
uint8_t pet_dirt_percent(uint16_t hygiene);

pet_action_result_t pet_feed(pet_state_t *pet, bool snack);
pet_action_result_t pet_pet_pet(pet_state_t *pet);
pet_action_result_t pet_clean(pet_state_t *pet);
pet_action_result_t pet_sleep_readiness(const pet_state_t *pet);
pet_action_result_t pet_toggle_sleep(pet_state_t *pet);
pet_action_result_t pet_heal(pet_state_t *pet);
pet_action_result_t pet_discipline(pet_state_t *pet);
pet_treatment_result_t pet_treat(pet_state_t *pet, pet_medicine_t medicine);
pet_treatment_result_t pet_checkup(pet_state_t *pet);
uint16_t pet_medicine_price(pet_medicine_t medicine);
bool pet_is_hospitalized(const pet_state_t *pet);
bool pet_is_auto_sleeping(const pet_state_t *pet);
bool pet_is_night_sleeping(const pet_state_t *pet);
void pet_apply_game_reward(pet_state_t *pet, const pet_game_reward_t *reward);
pet_shop_result_t pet_shop_buy(pet_state_t *pet, pet_shop_item_t item);
uint16_t pet_shop_price(pet_shop_item_t item);
bool pet_shop_item_blanket_color(pet_shop_item_t item,
                                 pet_blanket_color_t *color);
pet_blanket_color_t pet_blanket_color(const pet_state_t *pet);
bool pet_blanket_owned(const pet_state_t *pet, pet_blanket_color_t color);
bool pet_blanket_select(pet_state_t *pet, pet_blanket_color_t color);

uint16_t pet_stat_percent(uint16_t value);
bool pet_needs_attention(const pet_state_t *pet);
const char *pet_path_name_key(pet_path_t path);
