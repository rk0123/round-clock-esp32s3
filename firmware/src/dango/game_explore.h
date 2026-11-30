#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* Persistent spirit collection and per-trip exploration limits. */
/* 森之精灵共有 100 个场景，每场景 3 个收集点。 */
#define EXPLORE_SCENE_COUNT 100
#define EXPLORE_SPIRITS_PER_SCENE 3
/* 32 位收集位图需要 10 个 word 才能覆盖 300 个收集点。 */
#define EXPLORE_MASK_WORDS 10
/* 单个场景搜索上限和一次远征最多访问场景数。 */
#define EXPLORE_SEARCHES_PER_SCENE 6
#define EXPLORE_SCENES_PER_TRIP 12

typedef struct {
    float hidden_x[EXPLORE_SCENE_COUNT][EXPLORE_SPIRITS_PER_SCENE];
    float hidden_y[EXPLORE_SCENE_COUNT][EXPLORE_SPIRITS_PER_SCENE];
    uint32_t found_mask[EXPLORE_MASK_WORDS];
    uint32_t session_mask[EXPLORE_MASK_WORDS];
    float player_x;
    float player_y;
    uint32_t score;
    uint32_t best;
    uint32_t seed;
    uint32_t transition_ms;
    uint16_t intro_ms;
    uint16_t scene_index;
    uint16_t searches;
    uint16_t session_found;
    uint8_t last_hint;
    uint8_t scene_searches;
    uint8_t scenes_visited;
    bool scene_complete;
    bool scene_success;
    bool complete;
    bool world_complete;
    bool exit_requested;
    bool new_best;
} explore_game_t;

void explore_game_start(explore_game_t *game, uint32_t best_score,
                        const uint32_t found_mask[EXPLORE_MASK_WORDS]);
void explore_game_update(explore_game_t *game, uint32_t elapsed_ms);
bool explore_game_handle_key(explore_game_t *game, input_key_t key);
void explore_game_draw(const explore_game_t *game, uint32_t now_ms);
game_result_t explore_game_result(const explore_game_t *game);
