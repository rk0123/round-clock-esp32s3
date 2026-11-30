#include "game_explore.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "sprites.h"

enum {
    EXPLORE_HINT_NONE = 0,
    EXPLORE_HINT_HOT,
    EXPLORE_HINT_WARM,
    EXPLORE_HINT_COLD,
};

static const char *const s_regions_en[10] = {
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
};

static const char *const s_regions_zh[10] = {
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
};

static uint32_t explore_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static unsigned bit_index(unsigned scene, unsigned spirit)
{
    return scene * EXPLORE_SPIRITS_PER_SCENE + spirit;
}

static bool is_found(const uint32_t mask[EXPLORE_MASK_WORDS],
                     unsigned scene, unsigned spirit)
{
    unsigned bit = bit_index(scene, spirit);
    return (mask[bit / 32u] & (1u << (bit % 32u))) != 0;
}

static void mark_found(uint32_t mask[EXPLORE_MASK_WORDS],
                       unsigned scene, unsigned spirit)
{
    unsigned bit = bit_index(scene, spirit);
    mask[bit / 32u] |= 1u << (bit % 32u);
}

static unsigned scene_found_count(const uint32_t mask[EXPLORE_MASK_WORDS],
                                  unsigned scene)
{
    unsigned count = 0;
    for (unsigned spirit = 0; spirit < EXPLORE_SPIRITS_PER_SCENE; ++spirit) {
        count += is_found(mask, scene, spirit) ? 1u : 0u;
    }
    return count;
}

static unsigned total_found(const uint32_t mask[EXPLORE_MASK_WORDS])
{
    unsigned count = 0;
    for (int i = 0; i < EXPLORE_MASK_WORDS; ++i) {
        count += (unsigned)__builtin_popcount(mask[i]);
    }
    return count;
}

static int next_unfinished_scene(const explore_game_t *game, int after)
{
    for (int offset = 1; offset <= EXPLORE_SCENE_COUNT; ++offset) {
        int scene = (after + offset) % EXPLORE_SCENE_COUNT;
        if (scene_found_count(game->found_mask, scene) < EXPLORE_SPIRITS_PER_SCENE) {
            return scene;
        }
    }
    return -1;
}

static void place_hidden_spirits(explore_game_t *game)
{
    for (int scene = 0; scene < EXPLORE_SCENE_COUNT; ++scene) {
        for (int spirit = 0; spirit < EXPLORE_SPIRITS_PER_SCENE; ++spirit) {
            game->hidden_x[scene][spirit] =
                28.0f + (float)(explore_random(&game->seed) % 184u);
            game->hidden_y[scene][spirit] =
                58.0f + (float)(explore_random(&game->seed) % 132u);
        }
    }
}

void explore_game_start(explore_game_t *game, uint32_t best_score,
                        const uint32_t found_mask[EXPLORE_MASK_WORDS])
{
    if (game == NULL || found_mask == NULL) {
        return;
    }
    *game = (explore_game_t){
        .player_x = 120.0f,
        .player_y = 193.0f,
        .best = best_score,
        .seed = 0xE9700001u + best_score,
        .intro_ms = 250,
    };
    for (int i = 0; i < EXPLORE_MASK_WORDS; ++i) {
        game->found_mask[i] = found_mask[i];
    }
    place_hidden_spirits(game);
    int scene = next_unfinished_scene(game, EXPLORE_SCENE_COUNT - 1);
    if (scene < 0) {
        game->scene_index = 0;
        game->complete = true;
        game->world_complete = true;
    } else {
        game->scene_index = (uint16_t)scene;
    }
}

static void finish_explore(explore_game_t *game, bool world_complete)
{
    game->complete = true;
    game->world_complete = world_complete;
    if (world_complete) {
        game->score += 2500;
    }
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

void explore_game_update(explore_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return;
    }
    if (game->intro_ms > elapsed_ms) {
        game->intro_ms -= elapsed_ms;
    } else {
        game->intro_ms = 0;
    }
    if (game->scene_complete) {
        game->transition_ms += elapsed_ms;
        if (game->transition_ms >= 900) {
            ++game->scenes_visited;
            int scene = next_unfinished_scene(game, game->scene_index);
            if (scene < 0) {
                finish_explore(game, true);
                return;
            }
            if (game->scenes_visited >= EXPLORE_SCENES_PER_TRIP) {
                finish_explore(game, false);
                return;
            }
            game->scene_index = (uint16_t)scene;
            game->scene_complete = false;
            game->scene_success = false;
            game->last_hint = EXPLORE_HINT_NONE;
            game->transition_ms = 0;
            game->scene_searches = 0;
            game->intro_ms = 250;
            game->player_x = 120.0f;
            game->player_y = 193.0f;
        }
        return;
    }

    float dt = (float)elapsed_ms / 1000.0f;
    float speed = 62.0f;
    if (input_is_down(INPUT_KEY_LEFT)) {
        game->player_x -= speed * dt;
    }
    if (input_is_down(INPUT_KEY_RIGHT)) {
        game->player_x += speed * dt;
    }
    if (input_is_down(INPUT_KEY_UP)) {
        game->player_y -= speed * dt;
    }
    if (input_is_down(INPUT_KEY_DOWN)) {
        game->player_y += speed * dt;
    }
    if (game->player_x < 18.0f) {
        game->player_x = 18.0f;
    } else if (game->player_x > 222.0f) {
        game->player_x = 222.0f;
    }
    if (game->player_y < 48.0f) {
        game->player_y = 48.0f;
    } else if (game->player_y > 206.0f) {
        game->player_y = 206.0f;
    }
}

bool explore_game_handle_key(explore_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        if (game->score > game->best) {
            game->best = game->score;
            game->new_best = true;
        }
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_A && !game->complete && !game->scene_complete) {
        if (game->scene_searches >= EXPLORE_SEARCHES_PER_SCENE) {
            return true;
        }
        ++game->searches;
        ++game->scene_searches;
        int nearest = -1;
        float nearest_distance = 10000.0f;
        for (int spirit = 0; spirit < EXPLORE_SPIRITS_PER_SCENE; ++spirit) {
            if (is_found(game->found_mask, game->scene_index, spirit)) {
                continue;
            }
            float dx = game->player_x - game->hidden_x[game->scene_index][spirit];
            float dy = game->player_y - game->hidden_y[game->scene_index][spirit];
            float distance = sqrtf(dx * dx + dy * dy);
            if (distance < nearest_distance) {
                nearest_distance = distance;
                nearest = spirit;
            }
        }
        if (nearest >= 0 && nearest_distance <= 18.0f) {
            mark_found(game->found_mask, game->scene_index, nearest);
            mark_found(game->session_mask, game->scene_index, nearest);
            ++game->session_found;
            game->score += 400;
            game->last_hint = EXPLORE_HINT_HOT;
            if (scene_found_count(game->found_mask, game->scene_index) >=
                EXPLORE_SPIRITS_PER_SCENE) {
                game->scene_complete = true;
                game->scene_success = true;
                game->transition_ms = 0;
            }
        } else if (nearest_distance <= 48.0f) {
            game->last_hint = EXPLORE_HINT_HOT;
        } else if (nearest_distance <= 95.0f) {
            game->last_hint = EXPLORE_HINT_WARM;
        } else {
            game->last_hint = EXPLORE_HINT_COLD;
        }
        if (!game->scene_complete &&
            game->scene_searches >= EXPLORE_SEARCHES_PER_SCENE) {
            game->scene_complete = true;
            game->scene_success = false;
            game->transition_ms = 0;
        }
        return true;
    }
    return false;
}

static void draw_region(int region, uint32_t now_ms)
{
    display_sprite(&g_sprites_scene_bg[region % 10], 0, 0, 1);
    for (int i = 0; i < 6; ++i) {
        int x = 12 + (i * 47 + region * 13) % 220;
        int y = 40 + (i * 29 + region * 7) % 145;
        if (region == 1 || region == 8) {
            int wave_x = (x + (int)(now_ms / 90u)) % 250;
            display_line(wave_x, y, wave_x + 16, y, DISPLAY_LIGHT_GRAY);
        } else if (region == 3) {
            int cloud_x = (x + (int)(now_ms / 120u)) % 250;
            display_fill_circle(cloud_x, y, 5, DISPLAY_WHITE);
            display_fill_rect(cloud_x, y, 18, 5, DISPLAY_WHITE);
        } else {
            display_fill_circle(x, y, 2, DISPLAY_YELLOW);
        }
    }
}

static void draw_spirit(int x, int y, uint32_t now_ms)
{
    int bob = (int)(sinf(now_ms / 180.0f) * 2.0f);
    display_fill_circle(x, y + bob, 10, DISPLAY_CREAM);
    display_fill_circle(x - 4, y - 3 + bob, 2, DISPLAY_NAVY);
    display_fill_circle(x + 4, y - 3 + bob, 2, DISPLAY_NAVY);
    display_line(x, y - 9 + bob, x - 7, y - 17 + bob, DISPLAY_DARK_GREEN);
    display_line(x, y - 9 + bob, x + 7, y - 18 + bob, DISPLAY_GREEN);
    display_fill_circle(x - 9, y - 18 + bob, 4, DISPLAY_GREEN);
    display_fill_circle(x + 9, y - 19 + bob, 4, DISPLAY_GREEN);
}

void explore_game_draw(const explore_game_t *game, uint32_t now_ms)
{
    uint16_t scene = game->scene_index;
    uint8_t region = scene / 10u;
    draw_region(region, now_ms);

    for (int spirit = 0; spirit < EXPLORE_SPIRITS_PER_SCENE; ++spirit) {
        int x = (int)game->hidden_x[scene][spirit];
        int y = (int)game->hidden_y[scene][spirit];
        if (is_found(game->found_mask, scene, spirit)) {
            draw_spirit(x, y, now_ms + spirit * 120u);
        } else {
            float dx = game->player_x - x;
            float dy = game->player_y - y;
            if (dx * dx + dy * dy < 4900.0f) {
                for (int i = 0; i < 3; ++i) {
                    int py = y - 16 - (int)((now_ms / 100u + i * 7u) % 16u);
                    display_fill_circle(x + (i - 1) * 9, py, 2, DISPLAY_YELLOW);
                }
            }
        }
    }

    int px = (int)game->player_x;
    int py = (int)game->player_y;
    int step = ((now_ms / 150u) % 2u == 0) ? 0 : 1;
    display_fill_circle(px, py - 10, 9, DISPLAY_GREEN);
    display_fill_rect(px - 7, py - 6, 14, 12, DISPLAY_GREEN);
    display_fill_rect(px + 4, py - 14, 6, 7, DISPLAY_GREEN);
    display_fill_rect(px + 8, py - 12, 4, 2, DISPLAY_ORANGE);
    display_fill_rect(px + 5, py - 12, 2, 2, DISPLAY_NAVY);
    display_fill_rect(px - 6, py + 5 + step, 5, 5, DISPLAY_DARK_GREEN);
    display_fill_rect(px + 2, py + 5, 5, 5, DISPLAY_DARK_GREEN);

    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_EXPLORE), DISPLAY_YELLOW, 1);
    const char *region_name =
        i18n_language() == APP_LANGUAGE_ZH ? s_regions_zh[region]
                                           : s_regions_en[region];
    display_text_right(232, 7, region_name, DISPLAY_WHITE, 1);

    char info[48];
    snprintf(info, sizeof(info), "%s %u/%u  TRIP %u/%u", i18n_text(I18N_SEEDS),
             total_found(game->found_mask),
             EXPLORE_SCENE_COUNT * EXPLORE_SPIRITS_PER_SCENE,
             game->scenes_visited + 1u, EXPLORE_SCENES_PER_TRIP);
    display_text_center(120, 211, info, DISPLAY_WHITE, 1);
    if (game->last_hint != EXPLORE_HINT_NONE) {
        snprintf(info, sizeof(info), "%s %u/%u  %s", i18n_text(I18N_SEARCH),
                 game->scene_searches, EXPLORE_SEARCHES_PER_SCENE,
                 game->last_hint == EXPLORE_HINT_HOT ? i18n_text(I18N_HOT) :
                 game->last_hint == EXPLORE_HINT_WARM ? i18n_text(I18N_WARM)
                                                      : i18n_text(I18N_COLD));
        display_text_center(120, 227,
                            info,
                            game->last_hint == EXPLORE_HINT_HOT ? DISPLAY_CORAL :
                            game->last_hint == EXPLORE_HINT_WARM ? DISPLAY_YELLOW
                                                                 : DISPLAY_LIGHT_GRAY,
                            1);
    }
    if (game->scene_complete) {
        uint8_t alpha = (uint8_t)(game->transition_ms * 170u / 900u);
        display_overlay_blend(DISPLAY_NAVY, alpha);
        for (int i = 0; i < 9; ++i) {
            int x = (int)((now_ms / 4u + i * 29u) % 240u);
            int y = (int)((game->transition_ms / 2u + i * 23u) % 210u);
            display_fill_rect(x, y, 3, 3, i % 2 ? DISPLAY_GREEN : DISPLAY_YELLOW);
        }
        display_round_rect(55, 84, 130, 40, 7, DISPLAY_NAVY);
        display_text_center(120, 95,
                            game->scene_success ? i18n_text(I18N_FOUND)
                                                : i18n_text(I18N_RETREAT),
                            game->scene_success ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
    }
    if (game->complete) {
        display_fill_rect(24, 68, 192, 96, DISPLAY_NAVY);
        display_text_center(120, 81,
                            game->world_complete ? i18n_text(I18N_WIN)
                                                 : i18n_text(I18N_TRIP_END),
                            game->world_complete ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %u  %s %lu", i18n_text(I18N_SEEDS),
                 total_found(game->found_mask), i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 107, info, DISPLAY_WHITE, 1);
        display_text_center(120, 135,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 153, i18n_text(I18N_GAME_EXIT), DISPLAY_YELLOW, 1);
    } else if (game->intro_ms > 0) {
        display_overlay_blend(DISPLAY_NAVY, (uint8_t)(game->intro_ms * 180u / 250u));
    }
}

game_result_t explore_game_result(const explore_game_t *game)
{
    game_result_t result = {
        .score = (int)game->score,
        .coins = game->session_found * 12,
        .happiness = 35 + game->session_found * 18,
        .energy = -40 - game->session_found * 8,
        .strength = 5,
        .health = 3,
        .seeds = game->session_found,
        .victory = game->world_complete,
    };
    for (int i = 0; i < EXPLORE_MASK_WORDS; ++i) {
        result.seed_mask[i] = game->session_mask[i];
    }
    return result;
}
