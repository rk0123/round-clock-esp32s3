#include "game_parkour.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "audio.h"
#include "display.h"
#include "esp_random.h"
#include "i18n.h"
#include "sprites.h"

#define PARKOUR_PI                 3.14159265f
#define PARKOUR_ROAD_TOP           52
#define PARKOUR_ROAD_BOTTOM        220
#define PARKOUR_PLAYER_BOTTOM      202
#define PARKOUR_PLAYER_SIZE_PERCENT 42u
#if APP_COMPACT_INPUT
#define PARKOUR_JUMP_MS            1300u
#define PARKOUR_JUMP_LIFT          54.0f
#define PARKOUR_JUMP_GRACE_MS      400u
#define PARKOUR_START_SPEED        44.0f
#define PARKOUR_MAX_SPEED          72.0f
#define PARKOUR_FIRST_SPAWN_MS     2200u
#define PARKOUR_SPAWN_MIN_MS       2800u
#define PARKOUR_SPAWN_RANGE_MS     1200u
#else
#define PARKOUR_JUMP_MS            980u
#define PARKOUR_JUMP_LIFT          45.0f
#define PARKOUR_JUMP_GRACE_MS      0u
#define PARKOUR_START_SPEED        30.0f
#define PARKOUR_MAX_SPEED          52.0f
#define PARKOUR_FIRST_SPAWN_MS     2400u
#define PARKOUR_SPAWN_MIN_MS       3000u
#define PARKOUR_SPAWN_RANGE_MS     1200u
#endif
#define PARKOUR_SLIDE_MS           620u
#define PARKOUR_INVULNERABLE_MS    1200u
#define PARKOUR_SPEED_RAMP_UNITS   800.0f
#define PARKOUR_COIN_SFX_COOLDOWN_MS 140u

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    return value > maximum ? maximum : value;
}

static uint32_t parkour_random(parkour_game_t *game)
{
    uint32_t value = game->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = value;
    return value;
}

static int lane_center(uint8_t lane)
{
    static const int centers[3] = {68, 120, 172};
    return centers[lane < 3 ? lane : 1];
}

static float road_half_width(int y)
{
    float t = clamp_float(
        (float)(y - PARKOUR_ROAD_TOP) /
            (float)(PARKOUR_ROAD_BOTTOM - PARKOUR_ROAD_TOP),
        0.0f, 1.0f);
    return 24.0f + t * 92.0f;
}

static const char *map_name(uint8_t map_index)
{
    static const i18n_key_t keys[PARKOUR_MAP_COUNT] = {
        I18N_PARKOUR_BAMBOO,
        I18N_PARKOUR_DESERT,
        I18N_PARKOUR_FROST,
        I18N_PARKOUR_RUINS,
    };
    return i18n_text(keys[map_index < PARKOUR_MAP_COUNT
                              ? map_index : PARKOUR_MAP_BAMBOO]);
}

static void reset_entities(parkour_game_t *game)
{
    for (size_t i = 0; i < PARKOUR_ENTITY_POOL; ++i) {
        game->entities[i].active = false;
    }
}

static void begin_run(parkour_game_t *game)
{
    game->phase = PARKOUR_PHASE_RUNNING;
    game->speed = PARKOUR_START_SPEED;
    game->distance_remainder = 0.0f;
    game->distance_units = 0;
    game->score = 0;
    game->coins_collected = 0;
    game->spawn_elapsed_ms = 0;
    game->next_spawn_ms = PARKOUR_FIRST_SPAWN_MS;
    game->action_elapsed_ms = 0;
    game->invulnerable_ms = 0;
    game->coin_sound_cooldown_ms = 0;
    game->jump_grace_ms = 0;
    game->lane = 1;
    game->lives = 3;
    game->action = PARKOUR_ACTION_NONE;
    game->player_x = (float)lane_center(game->lane);
    game->paused = false;
    game->game_over = false;
    game->jump_button_was_down = false;
    game->suppress_jump_release = false;
    game->first_pattern_spawned = false;
    reset_entities(game);
}

void parkour_game_start(parkour_game_t *game, uint8_t avatar_path,
                        uint8_t avatar_stage)
{
    if (game == NULL) {
        return;
    }
    *game = (parkour_game_t){
        .phase = PARKOUR_PHASE_MAP_SELECT,
        .map_index = PARKOUR_MAP_BAMBOO,
        .lane = 1,
        .lives = 3,
        .avatar_path = avatar_path < 3 ? avatar_path : 0,
        .avatar_stage = avatar_stage < 4 ? avatar_stage : 0,
        .random_state = esp_random() | 1u,
    };
    game->player_x = (float)lane_center(game->lane);
    reset_entities(game);
}

static parkour_entity_t *free_entity(parkour_game_t *game)
{
    for (size_t i = 0; i < PARKOUR_ENTITY_POOL; ++i) {
        if (!game->entities[i].active) {
            return &game->entities[i];
        }
    }
    return NULL;
}

static void spawn_entity(parkour_game_t *game, uint8_t type, uint8_t lane,
                         float y)
{
    parkour_entity_t *entity = free_entity(game);
    if (entity == NULL) {
        return;
    }
    *entity = (parkour_entity_t){
        .y = y,
        .lane = lane,
        .type = type,
        .variant = game->map_index,
        .active = true,
    };
}

static void spawn_pattern(parkour_game_t *game)
{
#if APP_COMPACT_INPUT
    if (!game->first_pattern_spawned) {
        game->first_pattern_spawned = true;
        spawn_entity(game, PARKOUR_ENTITY_HURDLE, 1, 38.0f);
        return;
    }
#else
    game->first_pattern_spawned = true;
#endif
    uint32_t roll = parkour_random(game) % 100u;
    uint8_t lane = (uint8_t)(parkour_random(game) % 3u);
    if (roll < 38u) {
        for (uint8_t i = 0; i < 3; ++i) {
            spawn_entity(game, PARKOUR_ENTITY_COIN, lane,
                         38.0f - (float)i * 18.0f);
        }
    } else if (roll < 62u) {
        spawn_entity(game, PARKOUR_ENTITY_ROCK, lane, 38.0f);
    } else if (roll < 82u) {
        spawn_entity(game, PARKOUR_ENTITY_HURDLE, lane, 38.0f);
#if !APP_COMPACT_INPUT
    } else {
        spawn_entity(game, PARKOUR_ENTITY_ARCH, lane, 38.0f);
#endif
    }
}

static void begin_action(parkour_game_t *game, parkour_action_t action)
{
    game->action = (uint8_t)action;
    game->action_elapsed_ms = 0;
}

static float jump_lift(const parkour_game_t *game)
{
    if (game->action != PARKOUR_ACTION_JUMP) {
        return 0.0f;
    }
    float t = clamp_float(
        (float)game->action_elapsed_ms / (float)PARKOUR_JUMP_MS,
        0.0f, 1.0f);
    return sinf(t * PARKOUR_PI) * PARKOUR_JUMP_LIFT;
}

static bool avoids_obstacle(const parkour_game_t *game, uint8_t type)
{
    if (type == PARKOUR_ENTITY_ROCK ||
        type == PARKOUR_ENTITY_HURDLE) {
        return game->action == PARKOUR_ACTION_JUMP ||
               game->jump_grace_ms > 0;
    }
    if (type == PARKOUR_ENTITY_ARCH) {
        return game->action == PARKOUR_ACTION_SLIDE;
    }
    return false;
}

static void damage_player(parkour_game_t *game)
{
    if (game->invulnerable_ms > 0 || game->game_over) {
        return;
    }
    if (game->lives > 0) {
        --game->lives;
    }
    game->invulnerable_ms = PARKOUR_INVULNERABLE_MS;
    audio_play(AUDIO_FX_ALERT);
    if (game->lives == 0) {
        game->paused = false;
        game->action = PARKOUR_ACTION_NONE;
        game->game_over = true;
    }
}

static void resolve_entity_crossing(parkour_game_t *game,
                                    parkour_entity_t *entity)
{
    if (entity->lane != game->lane) {
        return;
    }
    if (entity->type == PARKOUR_ENTITY_COIN) {
        ++game->coins_collected;
        if (game->coin_sound_cooldown_ms == 0) {
            audio_play(AUDIO_FX_COIN);
            game->coin_sound_cooldown_ms =
                PARKOUR_COIN_SFX_COOLDOWN_MS;
        }
        entity->active = false;
        return;
    }
    if (!avoids_obstacle(game, entity->type)) {
        damage_player(game);
    }
    entity->active = false;
}

void parkour_game_update(parkour_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->phase != PARKOUR_PHASE_RUNNING ||
        game->paused || game->game_over || game->exit_requested) {
        return;
    }

    float dt = (float)elapsed_ms / 1000.0f;
    game->elapsed_ms += elapsed_ms;
    float distance_step = game->speed * dt + game->distance_remainder;
    uint32_t whole_distance = (uint32_t)distance_step;
    game->distance_units += whole_distance;
    game->distance_remainder = distance_step - (float)whole_distance;
    game->speed = PARKOUR_START_SPEED +
                  fminf((float)game->distance_units /
                            PARKOUR_SPEED_RAMP_UNITS,
                        PARKOUR_MAX_SPEED - PARKOUR_START_SPEED);

#if APP_COMPACT_INPUT
    /* OK reports its short press on release; poll the held state for jump response. */
    bool jump_down = input_is_down(INPUT_KEY_A);
    if (jump_down && !game->jump_button_was_down &&
        game->action != PARKOUR_ACTION_JUMP) {
        begin_action(game, PARKOUR_ACTION_JUMP);
        game->suppress_jump_release = true;
    }
    game->jump_button_was_down = jump_down;
#endif

    if (game->action != PARKOUR_ACTION_NONE) {
        game->action_elapsed_ms += elapsed_ms;
        uint32_t duration = game->action == PARKOUR_ACTION_JUMP
                                ? PARKOUR_JUMP_MS : PARKOUR_SLIDE_MS;
        if (game->action_elapsed_ms >= duration) {
            if (game->action == PARKOUR_ACTION_JUMP) {
                game->jump_grace_ms = PARKOUR_JUMP_GRACE_MS;
            }
            game->action = PARKOUR_ACTION_NONE;
            game->action_elapsed_ms = 0;
        }
    }
    if (game->jump_grace_ms > elapsed_ms) {
        game->jump_grace_ms -= elapsed_ms;
    } else {
        game->jump_grace_ms = 0;
    }
    if (game->invulnerable_ms > elapsed_ms) {
        game->invulnerable_ms -= elapsed_ms;
    } else {
        game->invulnerable_ms = 0;
    }
    if (game->coin_sound_cooldown_ms > elapsed_ms) {
        game->coin_sound_cooldown_ms -= elapsed_ms;
    } else {
        game->coin_sound_cooldown_ms = 0;
    }

    float target_x = (float)lane_center(game->lane);
    float lane_step = 430.0f * dt;
    float lane_delta = target_x - game->player_x;
    if (fabsf(lane_delta) <= lane_step) {
        game->player_x = target_x;
    } else {
        game->player_x += lane_delta > 0.0f ? lane_step : -lane_step;
    }

    game->spawn_elapsed_ms += elapsed_ms;
    if (game->spawn_elapsed_ms >= game->next_spawn_ms) {
        game->spawn_elapsed_ms = 0;
        game->next_spawn_ms =
            PARKOUR_SPAWN_MIN_MS +
            parkour_random(game) % PARKOUR_SPAWN_RANGE_MS;
        spawn_pattern(game);
    }

    for (size_t i = 0; i < PARKOUR_ENTITY_POOL; ++i) {
        parkour_entity_t *entity = &game->entities[i];
        if (!entity->active) {
            continue;
        }
        entity->y += game->speed * dt;
        if (entity->y >= 178.0f && entity->y <= 207.0f) {
            resolve_entity_crossing(game, entity);
        }
        if (entity->y > 226.0f) {
            entity->active = false;
        }
    }

    game->score = game->distance_units / 10u +
                  game->coins_collected * 80u;
}

bool parkour_game_handle_key(parkour_game_t *game, input_key_t key)
{
    if (game == NULL || game->game_over || game->exit_requested) {
        return false;
    }
    if (game->phase == PARKOUR_PHASE_MAP_SELECT) {
        if (key == INPUT_KEY_UP || key == INPUT_KEY_LEFT) {
            game->map_index =
                game->map_index == 0 ? PARKOUR_MAP_COUNT - 1 :
                                      game->map_index - 1;
            return true;
        }
        if (key == INPUT_KEY_DOWN || key == INPUT_KEY_RIGHT) {
            game->map_index =
                (game->map_index + 1u) % PARKOUR_MAP_COUNT;
            return true;
        }
        if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            begin_run(game);
            return true;
        }
        if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
            game->exit_requested = true;
            return true;
        }
        return false;
    }

    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        game->paused = !game->paused;
        return true;
    }
    if (game->paused) {
        return false;
    }
    if (key == INPUT_KEY_LEFT) {
        if (game->lane > 0) {
            --game->lane;
        }
        return true;
    }
    if (key == INPUT_KEY_RIGHT) {
        if (game->lane < 2) {
            ++game->lane;
        }
        return true;
    }
    if (key == INPUT_KEY_A || key == INPUT_KEY_UP) {
#if APP_COMPACT_INPUT
        if (key == INPUT_KEY_A && game->suppress_jump_release) {
            game->suppress_jump_release = false;
            return true;
        }
#endif
        if (game->action != PARKOUR_ACTION_JUMP) {
            begin_action(game, PARKOUR_ACTION_JUMP);
            return true;
        }
    }
    if (key == INPUT_KEY_DOWN && game->action != PARKOUR_ACTION_SLIDE) {
        begin_action(game, PARKOUR_ACTION_SLIDE);
        return true;
    }
    return false;
}

static void map_colors(uint8_t map_index, uint16_t *sky, uint16_t *road,
                       uint16_t *edge, uint16_t *detail)
{
    switch (map_index) {
    case PARKOUR_MAP_DESERT:
        *sky = DISPLAY_RGB565(255, 184, 102);
        *road = DISPLAY_RGB565(226, 166, 92);
        *edge = DISPLAY_RGB565(145, 83, 55);
        *detail = DISPLAY_CORAL;
        break;
    case PARKOUR_MAP_FROST:
        *sky = DISPLAY_RGB565(128, 207, 255);
        *road = DISPLAY_RGB565(205, 230, 239);
        *edge = DISPLAY_RGB565(91, 135, 178);
        *detail = DISPLAY_WHITE;
        break;
    case PARKOUR_MAP_RUINS:
        *sky = DISPLAY_RGB565(126, 111, 204);
        *road = DISPLAY_RGB565(132, 126, 153);
        *edge = DISPLAY_RGB565(65, 57, 96);
        *detail = DISPLAY_PURPLE;
        break;
    default:
        *sky = DISPLAY_RGB565(105, 211, 255);
        *road = DISPLAY_RGB565(170, 202, 137);
        *edge = DISPLAY_RGB565(56, 126, 80);
        *detail = DISPLAY_GREEN;
        break;
    }
}

static void draw_sun_and_clouds(uint8_t map_index, uint32_t now_ms)
{
    if (map_index == PARKOUR_MAP_RUINS) {
        display_fill_circle(198, 65, 15, DISPLAY_CREAM);
        display_fill_circle(205, 60, 14, DISPLAY_RGB565(126, 111, 204));
        display_fill_circle(205, 73, 11, DISPLAY_RGB565(126, 111, 204));
        return;
    }
    uint16_t sun = map_index == PARKOUR_MAP_DESERT
                       ? DISPLAY_RGB565(255, 238, 145) : DISPLAY_YELLOW;
    display_fill_circle(198, 65, 15, sun);
    int drift = (int)((now_ms / 160u) % 40u);
    display_fill_rect(28 + drift, 63, 29, 6, DISPLAY_WHITE);
    display_fill_circle(39 + drift, 61, 6, DISPLAY_WHITE);
    display_fill_circle(51 + drift, 62, 5, DISPLAY_WHITE);
}

static void draw_side_decoration(uint8_t map_index, int x, int y, int size,
                                 uint16_t detail)
{
    if (map_index == PARKOUR_MAP_BAMBOO) {
        display_fill_rect(x - 2, y - size, 4, size, DISPLAY_DARK_GREEN);
        display_fill_circle(x - 5, y - size + 3, 4, detail);
        display_fill_circle(x + 5, y - size + 7, 4, detail);
    } else if (map_index == PARKOUR_MAP_DESERT) {
        display_fill_rect(x - 2, y - size, 4, size, DISPLAY_DARK_GREEN);
        display_fill_rect(x - 8, y - size + 4, 6, 3, DISPLAY_GREEN);
        display_fill_rect(x + 2, y - size + 9, 6, 3, DISPLAY_GREEN);
    } else if (map_index == PARKOUR_MAP_FROST) {
        display_line(x, y - size, x - 7, y, DISPLAY_WHITE);
        display_line(x, y - size, x + 7, y, DISPLAY_WHITE);
        display_line(x, y - size / 2, x - 9, y, DISPLAY_MINT);
        display_line(x, y - size / 2, x + 9, y, DISPLAY_MINT);
    } else {
        display_fill_rect(x - 5, y - size, 10, size, DISPLAY_GRAY);
        display_fill_rect(x - 8, y - size - 3, 16, 4, DISPLAY_CREAM);
        display_fill_rect(x - 8, y - 4, 16, 4, DISPLAY_CREAM);
    }
}

static void draw_road_environment(const parkour_game_t *game, uint32_t now_ms)
{
    uint16_t sky;
    uint16_t road;
    uint16_t edge;
    uint16_t detail;
    map_colors(game->map_index, &sky, &road, &edge, &detail);
    display_clear(sky);
    draw_sun_and_clouds(game->map_index, now_ms);

    for (int y = PARKOUR_ROAD_TOP; y < PARKOUR_ROAD_BOTTOM; y += 4) {
        int half = (int)road_half_width(y);
        display_fill_rect(120 - half, y, half * 2, 4, road);
    }
    for (int y = PARKOUR_ROAD_TOP; y < PARKOUR_ROAD_BOTTOM; y += 3) {
        int half = (int)road_half_width(y);
        display_fill_rect(120 - half - 2, y, 2, 3, edge);
        display_fill_rect(120 + half, y, 2, 3, edge);
    }

    int scroll = (int)(game->distance_units % 28u);
    for (int y = PARKOUR_ROAD_TOP + 8 - scroll; y < PARKOUR_ROAD_BOTTOM;
         y += 28) {
        if (y < PARKOUR_ROAD_TOP) {
            continue;
        }
        int half = (int)road_half_width(y);
        display_fill_rect(120 - half + 3, y, half * 2 - 6, 2,
                          display_blend(road, DISPLAY_WHITE, 70));
    }
    for (int y = PARKOUR_ROAD_TOP + 13; y < PARKOUR_ROAD_BOTTOM; y += 17) {
        if (((y + scroll) / 8) % 2 != 0) {
            continue;
        }
        int half = (int)road_half_width(y);
        int offset = half * 2 / 3;
        display_fill_rect(120 - offset - 1, y, 2, 8,
                          display_blend(road, DISPLAY_WHITE, 130));
        display_fill_rect(120 + offset - 1, y, 2, 8,
                          display_blend(road, DISPLAY_WHITE, 130));
    }

    int decor_scroll = (int)(game->distance_units * 30u % 170u);
    for (int i = 0; i < 5; ++i) {
        int y = PARKOUR_ROAD_TOP + 18 +
                (i * 37 + decor_scroll) % 165;
        int half = (int)road_half_width(y);
        int size = 6 + (y - PARKOUR_ROAD_TOP) / 18;
        draw_side_decoration(game->map_index, 120 - half - 10, y,
                             size, detail);
        draw_side_decoration(game->map_index, 120 + half + 10, y,
                             size, detail);
    }
}

static void draw_entity(const parkour_game_t *game,
                        const parkour_entity_t *entity, uint32_t now_ms)
{
    if (!entity->active || entity->y < PARKOUR_ROAD_TOP - 6 ||
        entity->y > PARKOUR_ROAD_BOTTOM + 8) {
        return;
    }
    int x = lane_center(entity->lane);
    int y = (int)entity->y;
    int scale = 5 + (y - PARKOUR_ROAD_TOP) / 12;
    if (entity->type == PARKOUR_ENTITY_COIN) {
        int bob = (int)((now_ms / 170u + entity->lane) & 1u);
        display_fill_circle(x, y - bob, scale, DISPLAY_ORANGE);
        display_fill_circle(x, y - bob, scale - 2, DISPLAY_YELLOW);
        display_fill_rect(x, y - bob - scale + 2, 2, scale * 2 - 4,
                          DISPLAY_WHITE);
        return;
    }
    if (entity->type == PARKOUR_ENTITY_ROCK) {
        display_fill_circle(x, y - scale / 2, scale, DISPLAY_BROWN);
        display_fill_circle(x - 3, y - scale, scale / 2, DISPLAY_GRAY);
        display_line(x - scale + 2, y - 1, x + scale - 2, y - 1,
                     DISPLAY_NAVY);
    } else if (entity->type == PARKOUR_ENTITY_HURDLE) {
        display_fill_rect(x - scale * 2, y - scale, scale * 4, 4,
                          DISPLAY_ORANGE);
        display_fill_rect(x - scale * 2 + 2, y - scale - 4, 3, scale,
                          DISPLAY_CREAM);
        display_fill_rect(x + scale * 2 - 5, y - scale - 4, 3, scale,
                          DISPLAY_CREAM);
    } else {
        display_fill_rect(x - scale * 2, y - scale * 2, 3, scale * 2,
                          DISPLAY_CREAM);
        display_fill_rect(x + scale * 2 - 3, y - scale * 2, 3, scale * 2,
                          DISPLAY_CREAM);
        display_fill_rect(x - scale * 2, y - scale * 2, scale * 4, 3,
                          DISPLAY_PINK);
        display_fill_circle(x, y - scale * 2, 2, DISPLAY_YELLOW);
    }
}

static void draw_player(const parkour_game_t *game, uint32_t now_ms)
{
    (void)now_ms;
    if (game->invulnerable_ms > 0 &&
        (game->invulnerable_ms / 100u) % 2u == 0) {
        return;
    }
    const sprite_image_t *sprite =
        &g_sprites_dino[game->avatar_path][game->avatar_stage];
    float lift = jump_lift(game);
    uint8_t width_percent = PARKOUR_PLAYER_SIZE_PERCENT;
    uint8_t height_percent = PARKOUR_PLAYER_SIZE_PERCENT;
    if (game->action == PARKOUR_ACTION_SLIDE) {
        width_percent = 54;
        height_percent = 27;
    }
    int width = sprite->width * width_percent / 100;
    int height = sprite->height * height_percent / 100;
    int x = (int)game->player_x - width / 2;
    int y = PARKOUR_PLAYER_BOTTOM - height - (int)lift;
    display_fill_circle((int)game->player_x, PARKOUR_PLAYER_BOTTOM + 3,
                        width / 3, DISPLAY_RGB565(67, 77, 87));
    display_sprite_sized(sprite, x, y, width_percent, height_percent);

    if (game->action == PARKOUR_ACTION_JUMP) {
        display_fill_circle((int)game->player_x - 15,
                            PARKOUR_PLAYER_BOTTOM - 4, 2, DISPLAY_YELLOW);
        display_fill_circle((int)game->player_x + 16,
                            PARKOUR_PLAYER_BOTTOM - 9, 2, DISPLAY_MINT);
    } else if (game->action == PARKOUR_ACTION_SLIDE) {
        display_fill_rect(x - 6, PARKOUR_PLAYER_BOTTOM - 3, 12, 2,
                          DISPLAY_WHITE);
        display_fill_rect(x + width - 2, PARKOUR_PLAYER_BOTTOM - 5, 9, 2,
                          DISPLAY_CREAM);
    }
}

static void draw_hud(const parkour_game_t *game)
{
    char text[32];
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(7, 6, i18n_text(I18N_PARKOUR), DISPLAY_YELLOW, 1);
    snprintf(text, sizeof(text), "%lu", (unsigned long)game->score);
    display_text_right(232, 6, text, DISPLAY_WHITE, 1);

    display_fill_rect(0, 29, DISPLAY_WIDTH, 20,
                      DISPLAY_RGB565(29, 38, 58));
    display_text(7, 31, map_name(game->map_index), DISPLAY_MINT, 1);
    snprintf(text, sizeof(text), "%s %lu", i18n_text(I18N_PARKOUR_DISTANCE),
             (unsigned long)(game->distance_units / 10u));
    display_text_center(120, 31, text, DISPLAY_WHITE, 1);
    snprintf(text, sizeof(text), "%s %lu", i18n_text(I18N_COINS),
             (unsigned long)game->coins_collected);
    display_text_right(232, 31, text, DISPLAY_YELLOW, 1);

    for (int i = 0; i < 3; ++i) {
        uint16_t color = i < game->lives ? DISPLAY_CORAL : DISPLAY_GRAY;
        display_fill_circle(13 + i * 12, 54, 4, color);
    }
    display_text_center(120, 225,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_PARKOUR_HINT_RUN_COMPACT
                                      : I18N_PARKOUR_HINT_RUN),
                        DISPLAY_NAVY, 1);
}

static void draw_map_card(uint8_t map_index, int y, bool selected,
                          uint32_t now_ms)
{
    uint16_t sky;
    uint16_t road;
    uint16_t edge;
    uint16_t detail;
    map_colors(map_index, &sky, &road, &edge, &detail);
    if (selected) {
        int pulse = (int)((now_ms / 180u) & 1u);
        display_round_rect(15 - pulse, y - pulse, 210 + pulse * 2,
                           36 + pulse * 2, 7, DISPLAY_YELLOW);
    }
    display_round_rect(17, y, 206, 36, 6, DISPLAY_NAVY);
    display_fill_rect(22, y + 5, 26, 26, sky);
    display_fill_rect(25, y + 21, 20, 7, road);
    display_line(26, y + 28, 44, y + 12, edge);
    display_fill_circle(41, y + 10, 3, detail);
    display_text(57, y + 4, map_name(map_index),
                 selected ? DISPLAY_YELLOW : DISPLAY_WHITE, 1);
    display_text(57, y + 21,
                 selected ? i18n_text(I18N_PARKOUR_SELECTED)
                          : i18n_text(APP_COMPACT_INPUT
                                          ? I18N_PARKOUR_MAP_READY_COMPACT
                                          : I18N_PARKOUR_MAP_READY),
                 selected ? DISPLAY_MINT : DISPLAY_GRAY, 1);
}

static void draw_map_select(const parkour_game_t *game, uint32_t now_ms)
{
    uint16_t sky;
    uint16_t road;
    uint16_t edge;
    uint16_t detail;
    map_colors(game->map_index, &sky, &road, &edge, &detail);
    display_clear(display_blend(DISPLAY_NAVY, sky, 90));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_PARKOUR), DISPLAY_YELLOW, 1);
    display_text_right(232, 6, i18n_text(I18N_PARKOUR_MAP_SELECT),
                       DISPLAY_WHITE, 1);
    for (uint8_t i = 0; i < PARKOUR_MAP_COUNT; ++i) {
        draw_map_card(i, 36 + i * 40, i == game->map_index, now_ms);
    }
    display_text_center(120, 214,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_PARKOUR_HINT_SELECT_COMPACT
                                      : I18N_PARKOUR_HINT_SELECT),
                        DISPLAY_WHITE, 1);
}

void parkour_game_draw(const parkour_game_t *game, uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    if (game->phase == PARKOUR_PHASE_MAP_SELECT) {
        draw_map_select(game, now_ms);
        return;
    }

    draw_road_environment(game, now_ms);
    for (size_t i = 0; i < PARKOUR_ENTITY_POOL; ++i) {
        draw_entity(game, &game->entities[i], now_ms);
    }
    draw_player(game, now_ms);
    draw_hud(game);

    if (game->paused && !game->game_over) {
        display_round_rect(47, 86, 146, 45, 7, DISPLAY_NAVY);
        display_text_center(120, 100, i18n_text(I18N_GAME_PAUSED),
                            DISPLAY_YELLOW, 1);
    }
    if (game->game_over) {
        char text[32];
        display_fill_rect(28, 69, 184, 104, DISPLAY_NAVY);
        display_rect(31, 72, 178, 98, DISPLAY_CORAL);
        display_text_center(120, 81, i18n_text(I18N_GAME_OVER),
                            DISPLAY_CORAL, 1);
        snprintf(text, sizeof(text), "%s %lu",
                 i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score);
        display_text_center(120, 103, text, DISPLAY_WHITE, 1);
        snprintf(text, sizeof(text), "%s %lu  %s %lu",
                 i18n_text(I18N_PARKOUR_DISTANCE),
                 (unsigned long)(game->distance_units / 10u),
                 i18n_text(I18N_COINS),
                 (unsigned long)game->coins_collected);
        display_text_center(120, 122, text, DISPLAY_MINT, 1);
        display_text_center(120, 143,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(120, 160,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_YELLOW, 1);
    }
}

game_result_t parkour_game_result(const parkour_game_t *game)
{
    if (game == NULL) {
        return (game_result_t){0};
    }
    uint32_t score = game->distance_units / 10u +
                     game->coins_collected * 80u;
    int result_score = score > (uint32_t)INT_MAX ? INT_MAX : (int)score;
    int happiness = 55 + (int)fminf((float)game->distance_units / 90.0f,
                                    130.0f);
    int strength = 18 + (int)fminf((float)game->distance_units / 110.0f,
                                   80.0f);
    game_result_t result = {
        .score = result_score,
        .coins = (int)game->coins_collected +
                 (int)(game->distance_units / 90u),
        .happiness = happiness,
        .energy = -175,
        .strength = strength,
        .health = 4,
        .victory = game->distance_units >= 900u ||
                   game->coins_collected >= 18u,
    };
    return result;
}
