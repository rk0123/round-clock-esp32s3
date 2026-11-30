#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* RPG 世界容量与位图宽度；改动会影响宠物主存档中的探索状态。 */
/* 共 16 张随机探索地图。 */
#define RPG_MAP_COUNT          16
/* 每张地图最多 6 个营地。 */
#define RPG_CAMP_COUNT         6
/* 每张地图的材料/药品资源点上限。 */
#define RPG_RESOURCE_COUNT     8
/* 每张地图的宝箱数量。 */
#define RPG_CHEST_COUNT        4
/* 解锁 Boss 前需要清理的营地数量。 */
#define RPG_BOSS_CAMP_REQUIRED 4
/* 横版探索世界最大坐标，防止地图状态越界。 */
#define RPG_MAX_WORLD_WIDTH    3600
#define RPG_MAX_WORLD_HEIGHT   1100
/* 16 张地图对应的 16 位解锁/通关掩码。 */
#define RPG_MAP_MASK           ((uint16_t)((1u << RPG_MAP_COUNT) - 1u))

typedef struct {
    uint32_t expedition_seed;
    uint16_t player_x;
    uint16_t player_y;
    uint16_t herbs;
    uint16_t potions;
    uint16_t ethers;
    uint16_t skill_progress;
    uint16_t crystals;
    uint8_t current_map;
    uint8_t unlocked_maps;
    uint8_t camp_mask;
    uint8_t boss_mask;
    uint8_t chest_mask;
    uint8_t resource_mask;
    uint8_t armor_mask;
    uint8_t charm_mask;
    uint8_t equipped_armor;
    uint8_t equipped_charm;
    uint8_t skill_levels[3];
    uint8_t unlocked_maps_hi;
    uint8_t run_active;
} pet_rpg_state_t;

static inline uint16_t rpg_unlocked_maps(const pet_rpg_state_t *rpg)
{
    return rpg != NULL
               ? (uint16_t)(rpg->unlocked_maps |
                            ((uint16_t)rpg->unlocked_maps_hi << 8))
               : 0;
}

static inline void rpg_set_unlocked_maps(pet_rpg_state_t *rpg, uint16_t mask)
{
    if (rpg != NULL) {
        rpg->unlocked_maps = (uint8_t)(mask & 0xFFu);
        rpg->unlocked_maps_hi = (uint8_t)(mask >> 8);
    }
}

static inline bool rpg_map_unlocked(const pet_rpg_state_t *rpg, uint8_t map)
{
    return rpg != NULL && map < RPG_MAP_COUNT &&
           (rpg_unlocked_maps(rpg) & (1u << map)) != 0;
}

static inline void rpg_unlock_map(pet_rpg_state_t *rpg, uint8_t map)
{
    if (rpg != NULL && map < RPG_MAP_COUNT) {
        rpg_set_unlocked_maps(
            rpg, (uint16_t)(rpg_unlocked_maps(rpg) | (1u << map)));
    }
}

static inline uint16_t rpg_boss_mask(const pet_rpg_state_t *rpg)
{
    if (rpg == NULL) {
        return 0;
    }
    uint16_t high =
        (uint16_t)(((rpg->armor_mask & 0xF0u) << 4) |
                   ((rpg->charm_mask & 0xF0u) << 8));
    return (uint16_t)(rpg->boss_mask | high);
}

static inline void rpg_set_boss_mask(pet_rpg_state_t *rpg, uint16_t mask)
{
    if (rpg != NULL) {
        rpg->boss_mask = (uint8_t)(mask & 0xFFu);
        rpg->armor_mask =
            (uint8_t)((rpg->armor_mask & 0x0Fu) |
                      (((mask >> 8) & 0x0Fu) << 4));
        rpg->charm_mask =
            (uint8_t)((rpg->charm_mask & 0x0Fu) |
                      (((mask >> 12) & 0x0Fu) << 4));
    }
}

static inline bool rpg_map_boss_cleared(const pet_rpg_state_t *rpg,
                                        uint8_t map)
{
    return rpg != NULL && map < RPG_MAP_COUNT &&
           (rpg_boss_mask(rpg) & (1u << map)) != 0;
}

static inline void rpg_mark_boss_cleared(pet_rpg_state_t *rpg, uint8_t map)
{
    if (rpg != NULL && map < RPG_MAP_COUNT) {
        rpg_set_boss_mask(rpg,
                          (uint16_t)(rpg_boss_mask(rpg) | (1u << map)));
    }
}

static inline bool rpg_state_valid(const pet_rpg_state_t *rpg)
{
    if (rpg == NULL) {
        return false;
    }
    uint16_t unlocked = rpg_unlocked_maps(rpg);
    uint16_t bosses = rpg_boss_mask(rpg);
    return rpg->current_map < RPG_MAP_COUNT &&
           unlocked != 0 &&
           (unlocked & (uint16_t)~RPG_MAP_MASK) == 0 &&
           (unlocked & (1u << rpg->current_map)) != 0 &&
           rpg->camp_mask <= 0x3Fu &&
           (bosses & (uint16_t)~RPG_MAP_MASK) == 0 &&
           rpg->chest_mask <= 0x0Fu &&
           (rpg->armor_mask & 0x01u) == 0 &&
           (rpg->charm_mask & 0x01u) == 0 &&
           rpg->equipped_armor <= 3 &&
           rpg->equipped_charm <= 3 &&
           rpg->skill_levels[0] <= 5 &&
           rpg->skill_levels[1] <= 5 &&
           rpg->skill_levels[2] <= 5 &&
           (rpg->skill_progress & 0x8000u) == 0 &&
           (rpg->equipped_armor == 0 ||
            (rpg->armor_mask & (1u << rpg->equipped_armor)) != 0) &&
           (rpg->equipped_charm == 0 ||
            (rpg->charm_mask & (1u << rpg->equipped_charm)) != 0) &&
           (!rpg->run_active ||
            (rpg->player_x < RPG_MAX_WORLD_WIDTH &&
             rpg->player_y < RPG_MAX_WORLD_HEIGHT));
}
