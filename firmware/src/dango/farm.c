#include "farm.h"

#include <stddef.h>
#include <string.h>

static const farm_crop_info_t s_crops[FARM_CROP_COUNT] = {
    [FARM_CROP_NONE] = {0},
    [FARM_CROP_CLOVER] = {PET_STAGE_BABY, 5u * 60u, 2, 5, 1},
    [FARM_CROP_CLOUD_BERRY] = {PET_STAGE_CHILD, 12u * 60u, 6, 14, 1},
    [FARM_CROP_SUN_TOMATO] = {PET_STAGE_CHILD, 20u * 60u, 10, 23, 2},
    [FARM_CROP_STAR_CORN] = {PET_STAGE_TEEN, 45u * 60u, 20, 48, 2},
    [FARM_CROP_FLUFF_PUMPKIN] = {PET_STAGE_TEEN, 90u * 60u, 35, 86, 2},
    [FARM_CROP_MOON_DEW] = {PET_STAGE_ADULT, 180u * 60u, 60, 160, 3},
    [FARM_CROP_POM_CARROT] = {PET_STAGE_BABY, 5u * 60u, 2, 5, 1},
    [FARM_CROP_MINT_LEAF] = {PET_STAGE_BABY, 7u * 60u, 3, 7, 1},
    [FARM_CROP_PADDY_RICE] = {PET_STAGE_BABY, 9u * 60u, 4, 10, 1},
    [FARM_CROP_BUTTON_MUSHROOM] = {PET_STAGE_BABY, 11u * 60u, 5, 13, 1},
    [FARM_CROP_HONEY_PEA] = {PET_STAGE_BABY, 14u * 60u, 7, 17, 1},
    [FARM_CROP_COCOA_BEAN] = {PET_STAGE_CHILD, 28u * 60u, 12, 31, 1},
    [FARM_CROP_RAINBOW_CHARD] = {PET_STAGE_CHILD, 34u * 60u, 14, 36, 1},
    [FARM_CROP_BUBBLE_LETTUCE] = {PET_STAGE_CHILD, 40u * 60u, 16, 42, 1},
    [FARM_CROP_PEACH_CORN] = {PET_STAGE_CHILD, 48u * 60u, 18, 48, 2},
    [FARM_CROP_BERRY_COTTON] = {PET_STAGE_CHILD, 55u * 60u, 20, 54, 1},
    [FARM_CROP_TINY_EGGPLANT] = {PET_STAGE_CHILD, 65u * 60u, 22, 61, 2},
    [FARM_CROP_LEMON_SPROUT] = {PET_STAGE_CHILD, 75u * 60u, 25, 70, 1},
    [FARM_CROP_MOON_RADISH] = {PET_STAGE_TEEN, 120u * 60u, 35, 110, 2},
    [FARM_CROP_COMET_WHEAT] = {PET_STAGE_TEEN, 135u * 60u, 38, 124, 2},
    [FARM_CROP_GALAXY_GRAPE] = {PET_STAGE_TEEN, 150u * 60u, 42, 140, 2},
    [FARM_CROP_NEBULA_CHILI] = {PET_STAGE_TEEN, 165u * 60u, 45, 155, 2},
    [FARM_CROP_AURORA_CABBAGE] = {PET_STAGE_TEEN, 180u * 60u, 48, 170, 2},
    [FARM_CROP_METEOR_POTATO] = {PET_STAGE_TEEN, 200u * 60u, 52, 192, 2},
    [FARM_CROP_CRYSTAL_CUCUMBER] = {PET_STAGE_TEEN, 220u * 60u, 55, 210, 2},
    [FARM_CROP_SUNSET_MELON] = {PET_STAGE_TEEN, 240u * 60u, 58, 230, 2},
    [FARM_CROP_CLOUD_BEAN] = {PET_STAGE_TEEN, 270u * 60u, 62, 255, 2},
    [FARM_CROP_STARLIGHT_ONION] = {PET_STAGE_TEEN, 300u * 60u, 65, 280, 2},
    [FARM_CROP_DRAGON_GRASS] = {PET_STAGE_ADULT, 360u * 60u, 75, 340, 3},
    [FARM_CROP_STARRY_LOTUS] = {PET_STAGE_ADULT, 390u * 60u, 80, 370, 3},
    [FARM_CROP_GOLDEN_RICE] = {PET_STAGE_ADULT, 420u * 60u, 86, 405, 3},
    [FARM_CROP_NIGHT_JASMINE] = {PET_STAGE_ADULT, 450u * 60u, 92, 445, 3},
    [FARM_CROP_AMBER_PEAR] = {PET_STAGE_ADULT, 480u * 60u, 98, 485, 3},
    [FARM_CROP_AURORA_ROSE] = {PET_STAGE_ADULT, 510u * 60u, 105, 530, 3},
    [FARM_CROP_DREAM_MELON] = {PET_STAGE_ADULT, 540u * 60u, 112, 580, 3},
    [FARM_CROP_SKY_GOURD] = {PET_STAGE_ADULT, 600u * 60u, 120, 640, 3},
};

static const farm_crop_t s_crop_order[] = {
    FARM_CROP_CLOVER,
    FARM_CROP_POM_CARROT,
    FARM_CROP_MINT_LEAF,
    FARM_CROP_PADDY_RICE,
    FARM_CROP_BUTTON_MUSHROOM,
    FARM_CROP_HONEY_PEA,
    FARM_CROP_CLOUD_BERRY,
    FARM_CROP_SUN_TOMATO,
    FARM_CROP_COCOA_BEAN,
    FARM_CROP_RAINBOW_CHARD,
    FARM_CROP_BUBBLE_LETTUCE,
    FARM_CROP_PEACH_CORN,
    FARM_CROP_BERRY_COTTON,
    FARM_CROP_TINY_EGGPLANT,
    FARM_CROP_LEMON_SPROUT,
    FARM_CROP_STAR_CORN,
    FARM_CROP_FLUFF_PUMPKIN,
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
    FARM_CROP_MOON_DEW,
    FARM_CROP_DRAGON_GRASS,
    FARM_CROP_STARRY_LOTUS,
    FARM_CROP_GOLDEN_RICE,
    FARM_CROP_NIGHT_JASMINE,
    FARM_CROP_AMBER_PEAR,
    FARM_CROP_AURORA_ROSE,
    FARM_CROP_DREAM_MELON,
    FARM_CROP_SKY_GOURD,
};

static const farm_fertilizer_info_t
    s_fertilizers[FARM_FERTILIZER_COUNT] = {
        [FARM_FERTILIZER_SPROUT] = {3, 15},
        [FARM_FERTILIZER_BLOOM] = {8, 30},
        [FARM_FERTILIZER_STARLIGHT] = {18, 50},
    };

static void add_coins(uint16_t *coins, uint32_t amount)
{
    if (*coins > UINT16_MAX - amount) {
        *coins = UINT16_MAX;
    } else {
        *coins = (uint16_t)(*coins + amount);
    }
}

static void add_saturating(uint32_t *value, uint32_t amount)
{
    *value = amount > UINT32_MAX - *value ? UINT32_MAX : *value + amount;
}

static uint32_t hazard_delay(const farm_plot_t *plot, uint8_t plot_index,
                             bool pests, bool initial)
{
    uint32_t seed = (uint32_t)plot_index * 53u +
                    (uint32_t)plot->crop * 97u;
    uint8_t modifier =
        (uint8_t)((seed + (pests ? 17u : 7u)) %
                  (pests ? 10u : 8u));
    uint8_t percent = initial
                          ? (uint8_t)((pests ? 30u : 14u) + modifier)
                          : (uint8_t)((pests ? 20u : 10u) + modifier);
    uint32_t basis = initial ? plot->total_seconds : plot->remaining_seconds;
    if (basis == 0) {
        basis = plot->total_seconds;
    }
    uint32_t delay = basis * percent / 100u;
    uint32_t minimum = initial ? (pests ? 150u : 75u)
                               : (pests ? 180u : 90u);
    uint32_t maximum = pests ? 3600u : 1800u;
    return delay < minimum ? minimum : delay > maximum ? maximum : delay;
}

void farm_state_default(farm_state_t *farm)
{
    if (farm != NULL) {
        memset(farm, 0, sizeof(*farm));
        farm->fertilizer_stock[FARM_FERTILIZER_SPROUT] = 3;
    }
}

bool farm_state_valid(const farm_state_t *farm)
{
    if (farm == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        const farm_plot_t *plot = &farm->plots[i];
        if (plot->crop >= FARM_CROP_COUNT ||
            plot->growth_millis >= 1000u ||
            (plot->flags & (uint8_t)~(FARM_PLOT_FLAG_WATERED |
                                      FARM_PLOT_FLAG_FERTILIZED |
                                      FARM_PLOT_FLAG_WEEDS |
                                      FARM_PLOT_FLAG_PESTS |
                                      FARM_PLOT_FLAG_LEGACY_WITHERED)) != 0) {
            return false;
        }
        if (plot->crop == FARM_CROP_NONE) {
            if (plot->remaining_seconds != 0 || plot->total_seconds != 0 ||
                plot->weed_timer_seconds != 0 ||
                plot->pest_timer_seconds != 0 ||
                plot->growth_millis != 0 || plot->ready_seconds != 0 ||
                plot->legacy_wither_seconds != 0 ||
                (plot->flags & FARM_PLOT_FLAG_LEGACY_WITHERED) != 0) {
                return false;
            }
        } else if (plot->total_seconds == 0 ||
                   plot->remaining_seconds > plot->total_seconds ||
                   (plot->remaining_seconds != 0 &&
                    plot->ready_seconds != 0)) {
            return false;
        }
    }
    for (uint8_t i = 0; i < FARM_FERTILIZER_COUNT; ++i) {
        if (farm->fertilizer_stock[i] > FARM_FERTILIZER_STOCK_MAX) {
            return false;
        }
    }
    return true;
}

static uint8_t growth_percent(uint8_t flags)
{
    if (flags & FARM_PLOT_FLAG_PESTS) {
        return 35u;
    }
    if (flags & FARM_PLOT_FLAG_WEEDS) {
        return 55u;
    }
    return 100u;
}

static uint32_t apply_growth(farm_plot_t *plot, uint32_t elapsed_seconds,
                             uint8_t percent)
{
    uint64_t effective_millis =
        (uint64_t)elapsed_seconds * percent * 10u + plot->growth_millis;
    uint64_t needed_millis = (uint64_t)plot->remaining_seconds * 1000u;
    if (effective_millis >= needed_millis) {
        uint64_t missing = needed_millis > plot->growth_millis
                               ? needed_millis - plot->growth_millis : 0;
        uint64_t per_second = percent * 10u;
        uint32_t consumed =
            per_second == 0
                ? elapsed_seconds
                : (uint32_t)((missing + per_second - 1u) / per_second);
        if (consumed > elapsed_seconds) {
            consumed = elapsed_seconds;
        }
        plot->remaining_seconds = 0;
        plot->growth_millis = 0;
        return consumed;
    } else {
        uint32_t gained_seconds = (uint32_t)(effective_millis / 1000u);
        plot->growth_millis = (uint32_t)(effective_millis % 1000u);
        plot->remaining_seconds -= gained_seconds;
    }
    return elapsed_seconds;
}

uint8_t farm_plot_limit(pet_stage_t stage)
{
    switch (stage) {
    case PET_STAGE_BABY:
        return 2;
    case PET_STAGE_CHILD:
        return 4;
    case PET_STAGE_TEEN:
        return 6;
    case PET_STAGE_ADULT:
        return FARM_PLOT_COUNT;
    default:
        return 0;
    }
}

bool farm_crop_unlocked(farm_crop_t crop, pet_stage_t stage)
{
    const farm_crop_info_t *info = farm_crop_get(crop);
    return info != NULL && info->grow_seconds != 0 && stage >= info->min_stage;
}

const farm_crop_info_t *farm_crop_get(farm_crop_t crop)
{
    return crop > FARM_CROP_NONE && crop < FARM_CROP_COUNT
               ? &s_crops[crop] : NULL;
}

const farm_fertilizer_info_t *farm_fertilizer_get(farm_fertilizer_t type)
{
    return type >= FARM_FERTILIZER_SPROUT &&
                   type < FARM_FERTILIZER_COUNT
               ? &s_fertilizers[type] : NULL;
}

const farm_crop_t *farm_crop_order(uint8_t *count)
{
    if (count != NULL) {
        *count = sizeof(s_crop_order) / sizeof(s_crop_order[0]);
    }
    return s_crop_order;
}

uint8_t farm_crop_position(farm_crop_t crop)
{
    for (uint8_t i = 0; i < sizeof(s_crop_order) / sizeof(s_crop_order[0]);
         ++i) {
        if (s_crop_order[i] == crop) {
            return i;
        }
    }
    return 0;
}

farm_crop_t farm_crop_at(uint8_t position)
{
    uint8_t count = sizeof(s_crop_order) / sizeof(s_crop_order[0]);
    return position < count ? s_crop_order[position] : FARM_CROP_CLOVER;
}

bool farm_plot_ready(const farm_plot_t *plot)
{
    return plot != NULL && plot->crop > FARM_CROP_NONE &&
           plot->crop < FARM_CROP_COUNT && plot->remaining_seconds == 0;
}

uint8_t farm_ready_count(const farm_state_t *farm)
{
    if (farm == NULL) {
        return 0;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        if (farm_plot_ready(&farm->plots[i])) {
            ++count;
        }
    }
    return count;
}

uint8_t farm_plot_progress(const farm_plot_t *plot)
{
    if (plot == NULL || plot->crop == FARM_CROP_NONE ||
        plot->total_seconds == 0) {
        return 0;
    }
    if (plot->remaining_seconds == 0) {
        return 100;
    }
    uint32_t elapsed = plot->total_seconds - plot->remaining_seconds;
    return (uint8_t)(1u + elapsed * 98u / plot->total_seconds);
}

uint8_t farm_plot_harvest_percent(const farm_plot_t *plot)
{
    if (plot == NULL || plot->crop == FARM_CROP_NONE ||
        plot->remaining_seconds != 0) {
        return 100;
    }
    if (plot->ready_seconds <= FARM_HARVEST_FULL_SECONDS) {
        return 100;
    }
    uint32_t overdue = plot->ready_seconds - FARM_HARVEST_FULL_SECONDS;
    if (overdue >= FARM_HARVEST_DECAY_SECONDS) {
        return FARM_HARVEST_MIN_PERCENT;
    }
    uint32_t reduction =
        (uint64_t)overdue *
        (100u - FARM_HARVEST_MIN_PERCENT) /
        FARM_HARVEST_DECAY_SECONDS;
    return (uint8_t)(100u - reduction);
}

uint16_t farm_plot_harvest_coins(const farm_plot_t *plot)
{
    const farm_crop_info_t *info =
        plot != NULL ? farm_crop_get((farm_crop_t)plot->crop) : NULL;
    if (info == NULL) {
        return 0;
    }
    uint16_t coins =
        (uint16_t)((uint32_t)info->harvest_coins *
                   farm_plot_harvest_percent(plot) / 100u);
    return coins > 0 ? coins : 1u;
}

farm_result_t farm_plant(farm_state_t *farm, uint8_t plot_index,
                         farm_crop_t crop, pet_stage_t stage,
                         uint16_t *coins)
{
    if (farm == NULL || coins == NULL || plot_index >= FARM_PLOT_COUNT ||
        plot_index >= farm_plot_limit(stage)) {
        return FARM_RESULT_INVALID;
    }
    if (!farm_crop_unlocked(crop, stage)) {
        return FARM_RESULT_LOCKED;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (plot->crop != FARM_CROP_NONE) {
        return FARM_RESULT_NOT_EMPTY;
    }
    const farm_crop_info_t *info = farm_crop_get(crop);
    if (*coins < info->seed_cost) {
        return FARM_RESULT_NO_COINS;
    }
    *coins -= info->seed_cost;
    plot->crop = (uint8_t)crop;
    plot->flags = 0;
    plot->growth_millis = 0;
    plot->ready_seconds = 0;
    plot->legacy_wither_seconds = 0;
    plot->total_seconds =
        (uint16_t)(info->grow_seconds > UINT16_MAX
                       ? UINT16_MAX : info->grow_seconds);
    plot->remaining_seconds = info->grow_seconds;
    /*
     * Give the player a short care window before the first hazard.  Pests
     * always follow weeds by at least one minute so hazards never stack.
     */
    plot->weed_timer_seconds =
        hazard_delay(plot, plot_index, false, true);
    plot->pest_timer_seconds =
        hazard_delay(plot, plot_index, true, true);
    uint32_t seed = plot_index * 53u + (uint8_t)crop * 31u;
    if (plot->pest_timer_seconds < plot->weed_timer_seconds + 60u) {
        plot->pest_timer_seconds =
            plot->weed_timer_seconds + 60u + seed % 61u;
    }
    return FARM_RESULT_OK;
}

farm_result_t farm_water(farm_state_t *farm, uint8_t plot_index,
                         pet_stage_t stage, uint16_t *coins)
{
    (void)stage;
    if (farm == NULL || coins == NULL || plot_index >= FARM_PLOT_COUNT) {
        return FARM_RESULT_INVALID;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (plot->crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    if (plot->flags & FARM_PLOT_FLAG_WATERED) {
        return FARM_RESULT_ALREADY_WATERED;
    }
    plot->flags |= FARM_PLOT_FLAG_WATERED;
    uint32_t bonus = plot->remaining_seconds / 10u;
    if (plot->remaining_seconds > 0 && bonus == 0) {
        bonus = 1;
    }
    plot->remaining_seconds =
        plot->remaining_seconds > bonus
            ? plot->remaining_seconds - bonus : 0;
    add_coins(coins, FARM_WATER_REWARD_COINS);
    return FARM_RESULT_OK;
}

farm_result_t farm_buy_fertilizer(farm_state_t *farm,
                                  farm_fertilizer_t type,
                                  uint16_t *coins)
{
    if (farm == NULL || coins == NULL) {
        return FARM_RESULT_INVALID;
    }
    const farm_fertilizer_info_t *info = farm_fertilizer_get(type);
    if (info == NULL) {
        return FARM_RESULT_INVALID;
    }
    if (*coins < info->price) {
        return FARM_RESULT_NO_COINS;
    }
    if (farm->fertilizer_stock[type] >= FARM_FERTILIZER_STOCK_MAX) {
        return FARM_RESULT_NOT_NEEDED;
    }
    *coins -= info->price;
    ++farm->fertilizer_stock[type];
    return FARM_RESULT_OK;
}

farm_result_t farm_fertilize(farm_state_t *farm, uint8_t plot_index,
                             farm_fertilizer_t type)
{
    const farm_fertilizer_info_t *info = farm_fertilizer_get(type);
    if (farm == NULL || info == NULL || plot_index >= FARM_PLOT_COUNT) {
        return FARM_RESULT_INVALID;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (plot->crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    if (plot->flags & FARM_PLOT_FLAG_FERTILIZED) {
        return FARM_RESULT_ALREADY_FERTILIZED;
    }
    if (plot->flags & (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) {
        return FARM_RESULT_NEEDS_CARE;
    }
    if (farm->fertilizer_stock[type] == 0) {
        return FARM_RESULT_NO_FERTILIZER;
    }
    --farm->fertilizer_stock[type];
    plot->flags |= FARM_PLOT_FLAG_FERTILIZED;
    uint32_t bonus =
        plot->remaining_seconds * info->speed_percent / 100u;
    if (plot->remaining_seconds > 0 && bonus == 0) {
        bonus = 1;
    }
    plot->remaining_seconds =
        plot->remaining_seconds > bonus
            ? plot->remaining_seconds - bonus : 0;
    return FARM_RESULT_OK;
}

farm_result_t farm_clear_weeds(farm_state_t *farm, uint8_t plot_index,
                               uint16_t *coins)
{
    if (farm == NULL || coins == NULL || plot_index >= FARM_PLOT_COUNT ||
        farm->plots[plot_index].crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if ((plot->flags & FARM_PLOT_FLAG_WEEDS) == 0) {
        return FARM_RESULT_NOT_NEEDED;
    }
    plot->flags &= (uint8_t)~FARM_PLOT_FLAG_WEEDS;
    plot->weed_timer_seconds =
        hazard_delay(plot, plot_index, false, false);
    uint32_t seed = plot_index * 59u + plot->crop * 37u;
    if (plot->pest_timer_seconds < plot->weed_timer_seconds + 60u) {
        plot->pest_timer_seconds =
            plot->weed_timer_seconds + 60u + seed % 61u;
    }
    add_coins(coins, FARM_WEED_REWARD_COINS);
    return FARM_RESULT_OK;
}

farm_result_t farm_clear_pests(farm_state_t *farm, uint8_t plot_index,
                               uint16_t *coins)
{
    if (farm == NULL || coins == NULL || plot_index >= FARM_PLOT_COUNT ||
        farm->plots[plot_index].crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if ((plot->flags & FARM_PLOT_FLAG_PESTS) == 0) {
        return FARM_RESULT_NOT_NEEDED;
    }
    plot->flags &= (uint8_t)~FARM_PLOT_FLAG_PESTS;
    plot->pest_timer_seconds =
        hazard_delay(plot, plot_index, true, false);
    uint32_t seed = plot_index * 61u + plot->crop * 41u;
    if (plot->weed_timer_seconds < plot->pest_timer_seconds + 60u) {
        plot->weed_timer_seconds =
            plot->pest_timer_seconds + 60u + seed % 61u;
    }
    add_coins(coins, FARM_PEST_REWARD_COINS);
    return FARM_RESULT_OK;
}

farm_result_t farm_harvest(farm_state_t *farm, uint8_t plot_index,
                           pet_stage_t stage, uint16_t *coins)
{
    (void)stage;
    if (farm == NULL || coins == NULL || plot_index >= FARM_PLOT_COUNT) {
        return FARM_RESULT_INVALID;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (plot->crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    if (!farm_plot_ready(plot)) {
        return FARM_RESULT_NOT_READY;
    }
    if (plot->flags & (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) {
        return FARM_RESULT_NEEDS_CARE;
    }
    const farm_crop_info_t *info = farm_crop_get((farm_crop_t)plot->crop);
    if (info == NULL) {
        return FARM_RESULT_INVALID;
    }
    uint16_t harvest_coins = farm_plot_harvest_coins(plot);
    add_coins(coins, harvest_coins);
    farm->inventory[plot->crop] =
        (uint16_t)(farm->inventory[plot->crop] + info->harvest_amount);
    farm->experience += 10u + harvest_coins / 2u;
    ++farm->harvests;
    memset(plot, 0, sizeof(*plot));
    return FARM_RESULT_OK;
}

farm_result_t farm_remove_crop(farm_state_t *farm, uint8_t plot_index)
{
    if (farm == NULL || plot_index >= FARM_PLOT_COUNT) {
        return FARM_RESULT_INVALID;
    }
    farm_plot_t *plot = &farm->plots[plot_index];
    if (plot->crop == FARM_CROP_NONE) {
        return FARM_RESULT_EMPTY;
    }
    memset(plot, 0, sizeof(*plot));
    return FARM_RESULT_OK;
}

void farm_advance(farm_state_t *farm, uint32_t elapsed_seconds,
                  pet_stage_t stage)
{
    /*
     * The farm belongs to the account rather than the selected pet.  Keep it
     * advancing even while the active roster entry is still an egg.
     */
    (void)stage;
    if (farm == NULL || elapsed_seconds == 0) {
        return;
    }
    for (uint8_t i = 0; i < FARM_PLOT_COUNT; ++i) {
        farm_plot_t *plot = &farm->plots[i];
        if (plot->crop == FARM_CROP_NONE) {
            continue;
        }

        uint32_t remaining = elapsed_seconds;
        while (remaining > 0) {
            if (plot->flags &
                (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) {
                if (plot->remaining_seconds > 0) {
                    uint32_t consumed =
                        apply_growth(plot, remaining,
                                     growth_percent(plot->flags));
                    add_saturating(&plot->ready_seconds,
                                   remaining - consumed);
                } else {
                    add_saturating(&plot->ready_seconds, remaining);
                }
                break;
            }

            uint32_t slice = remaining;
            if (plot->weed_timer_seconds < slice) {
                slice = plot->weed_timer_seconds;
            }
            if (plot->pest_timer_seconds < slice) {
                slice = plot->pest_timer_seconds;
            }
            if (plot->remaining_seconds > 0) {
                uint32_t consumed = apply_growth(plot, slice, 100u);
                add_saturating(&plot->ready_seconds, slice - consumed);
            } else {
                add_saturating(&plot->ready_seconds, slice);
            }
            plot->weed_timer_seconds =
                plot->weed_timer_seconds > slice
                    ? plot->weed_timer_seconds - slice : 0;
            plot->pest_timer_seconds =
                plot->pest_timer_seconds > slice
                    ? plot->pest_timer_seconds - slice : 0;
            remaining -= slice;
            if (plot->weed_timer_seconds == 0 &&
                !(plot->flags & FARM_PLOT_FLAG_WEEDS)) {
                plot->flags |= FARM_PLOT_FLAG_WEEDS;
            } else if (plot->pest_timer_seconds == 0 &&
                       !(plot->flags & FARM_PLOT_FLAG_PESTS)) {
                plot->flags |= FARM_PLOT_FLAG_PESTS;
            }
            if (slice == 0 && remaining > 0 &&
                (plot->flags &
                 (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) == 0) {
                break;
            }
        }
    }
}
