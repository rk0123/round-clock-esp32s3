#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

#define FARM_PLOT_COUNT 8
/* Small care rewards keep routine farming useful without outpacing game payouts. */
#define FARM_WATER_REWARD_COINS 1
#define FARM_WEED_REWARD_COINS 2
#define FARM_PEST_REWARD_COINS 2
#define FARM_FERTILIZER_STOCK_MAX 99
#define FARM_HARVEST_FULL_SECONDS (24u * 60u * 60u)
#define FARM_HARVEST_DECAY_SECONDS (48u * 60u * 60u)
#define FARM_HARVEST_MIN_PERCENT 25u

#define FARM_PLOT_FLAG_WATERED   0x01u
#define FARM_PLOT_FLAG_FERTILIZED 0x02u
#define FARM_PLOT_FLAG_WEEDS     0x04u
#define FARM_PLOT_FLAG_PESTS     0x08u
/* Kept only so farms saved by older firmware remain readable. */
#define FARM_PLOT_FLAG_LEGACY_WITHERED 0x10u

typedef enum {
    FARM_CROP_NONE = 0,
    FARM_CROP_CLOVER,
    FARM_CROP_CLOUD_BERRY,
    FARM_CROP_SUN_TOMATO,
    FARM_CROP_STAR_CORN,
    FARM_CROP_FLUFF_PUMPKIN,
    FARM_CROP_MOON_DEW,
    FARM_CROP_POM_CARROT,
    FARM_CROP_MINT_LEAF,
    FARM_CROP_PADDY_RICE,
    FARM_CROP_BUTTON_MUSHROOM,
    FARM_CROP_HONEY_PEA,
    FARM_CROP_COCOA_BEAN,
    FARM_CROP_RAINBOW_CHARD,
    FARM_CROP_BUBBLE_LETTUCE,
    FARM_CROP_PEACH_CORN,
    FARM_CROP_BERRY_COTTON,
    FARM_CROP_TINY_EGGPLANT,
    FARM_CROP_LEMON_SPROUT,
    FARM_CROP_MOON_RADISH,
    FARM_CROP_COMET_WHEAT,
    FARM_CROP_GALAXY_GRAPE,
    FARM_CROP_NEBULA_CHILI,
    FARM_CROP_AURORA_CABBAGE,
    FARM_CROP_METEOR_POTATO,
    FARM_CROP_CRYSTAL_CUCUMBER,
    FARM_CROP_SUNSET_MELON,
    FARM_CROP_CLOUD_BEAN,
    FARM_CROP_STARLIGHT_ONION,
    FARM_CROP_DRAGON_GRASS,
    FARM_CROP_STARRY_LOTUS,
    FARM_CROP_GOLDEN_RICE,
    FARM_CROP_NIGHT_JASMINE,
    FARM_CROP_AMBER_PEAR,
    FARM_CROP_AURORA_ROSE,
    FARM_CROP_DREAM_MELON,
    FARM_CROP_SKY_GOURD,
    FARM_CROP_COUNT,
} farm_crop_t;

typedef enum {
    FARM_RESULT_OK = 0,
    FARM_RESULT_LOCKED,
    FARM_RESULT_NOT_EMPTY,
    FARM_RESULT_EMPTY,
    FARM_RESULT_NOT_READY,
    FARM_RESULT_NO_COINS,
    FARM_RESULT_ALREADY_WATERED,
    FARM_RESULT_ALREADY_FERTILIZED,
    FARM_RESULT_NEEDS_CARE,
    FARM_RESULT_NOT_NEEDED,
    FARM_RESULT_NO_FERTILIZER,
    FARM_RESULT_INVALID,
} farm_result_t;

typedef enum {
    FARM_FERTILIZER_SPROUT = 0,
    FARM_FERTILIZER_BLOOM,
    FARM_FERTILIZER_STARLIGHT,
    FARM_FERTILIZER_COUNT,
} farm_fertilizer_t;

typedef struct {
    pet_stage_t min_stage;
    uint32_t grow_seconds;
    uint16_t seed_cost;
    uint16_t harvest_coins;
    uint8_t harvest_amount;
} farm_crop_info_t;

typedef struct {
    uint16_t price;
    uint8_t speed_percent;
} farm_fertilizer_info_t;

typedef struct {
    uint32_t remaining_seconds;
    uint32_t weed_timer_seconds;
    uint32_t pest_timer_seconds;
    uint32_t growth_millis;
    uint32_t ready_seconds;
    uint32_t legacy_wither_seconds;
    uint16_t total_seconds;
    uint8_t crop;
    uint8_t flags;
} farm_plot_t;

typedef struct {
    farm_plot_t plots[FARM_PLOT_COUNT];
    uint16_t inventory[FARM_CROP_COUNT];
    uint16_t fertilizer_stock[FARM_FERTILIZER_COUNT];
    uint32_t experience;
    uint32_t harvests;
} farm_state_t;

void farm_state_default(farm_state_t *farm);
bool farm_state_valid(const farm_state_t *farm);
uint8_t farm_plot_limit(pet_stage_t stage);
bool farm_crop_unlocked(farm_crop_t crop, pet_stage_t stage);
const farm_crop_info_t *farm_crop_get(farm_crop_t crop);
const farm_fertilizer_info_t *farm_fertilizer_get(farm_fertilizer_t type);
const farm_crop_t *farm_crop_order(uint8_t *count);
uint8_t farm_crop_position(farm_crop_t crop);
farm_crop_t farm_crop_at(uint8_t position);
bool farm_plot_ready(const farm_plot_t *plot);
uint8_t farm_ready_count(const farm_state_t *farm);
uint8_t farm_plot_progress(const farm_plot_t *plot);
uint8_t farm_plot_harvest_percent(const farm_plot_t *plot);
uint16_t farm_plot_harvest_coins(const farm_plot_t *plot);
farm_result_t farm_plant(farm_state_t *farm, uint8_t plot_index,
                         farm_crop_t crop, pet_stage_t stage,
                         uint16_t *coins);
farm_result_t farm_water(farm_state_t *farm, uint8_t plot_index,
                         pet_stage_t stage, uint16_t *coins);
farm_result_t farm_buy_fertilizer(farm_state_t *farm,
                                  farm_fertilizer_t type,
                                  uint16_t *coins);
farm_result_t farm_fertilize(farm_state_t *farm, uint8_t plot_index,
                             farm_fertilizer_t type);
farm_result_t farm_clear_weeds(farm_state_t *farm, uint8_t plot_index,
                               uint16_t *coins);
farm_result_t farm_clear_pests(farm_state_t *farm, uint8_t plot_index,
                               uint16_t *coins);
farm_result_t farm_harvest(farm_state_t *farm, uint8_t plot_index,
                           pet_stage_t stage, uint16_t *coins);
farm_result_t farm_remove_crop(farm_state_t *farm, uint8_t plot_index);
/* Shared farm time advances independently of the currently selected pet. */
void farm_advance(farm_state_t *farm, uint32_t elapsed_seconds,
                  pet_stage_t stage);
