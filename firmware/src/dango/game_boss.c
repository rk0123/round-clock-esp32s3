#include "game_boss.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define BOSS_BATTLE_LIMIT_MS 60000u
#define BOSS_PROJECTILE_MS 360u
#define BOSS_IMPACT_MS 180u
#define BOSS_UNGUARDED_DAMAGE_PERCENT 145u
#define BOSS_ATTACK_DAMAGE_PERCENT 150u
#define BOSS_HP_PERCENT 125u
#define BOSS_GUARD_COOLDOWN_MS 5000u

static uint32_t boss_random(uint32_t *state)
{
    *state = *state * 1103515245u + 12345u;
    return *state;
}

static uint16_t weapon_effect_color(uint8_t weapon)
{
    switch (weapon) {
    case 1:
        return DISPLAY_SKY;
    case 2:
        return DISPLAY_YELLOW;
    case 3:
        return DISPLAY_PINK;
    case 4:
        return DISPLAY_MINT;
    default:
        return DISPLAY_YELLOW;
    }
}

static void setup_target(world_boss_game_t *game)
{
    uint32_t seed = game->seed + game->battle_ms * 17u;
    game->marker = 0.0f;
    game->marker_speed = 0.68f + (float)(game->stage % 4u) * 0.08f;
    game->target_width = game->battle_ms > 35000u ? 0.14f : 0.2f;
    game->target_center = 0.18f + (float)(boss_random(&seed) % 650u) / 1000.0f;
}

void world_boss_game_start(world_boss_game_t *game, uint16_t stage,
                           uint16_t strength, uint8_t weapon_kind,
                           uint8_t weapon_bonus, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (world_boss_game_t){
        .phase = WORLD_BOSS_CHARGE,
        .boss_max_hp =
            (uint16_t)(((1250u + stage * 275u) * BOSS_HP_PERCENT) / 100u),
        .player_max_hp = (uint16_t)(170u + strength / 6u),
        .strength = (uint16_t)(strength + weapon_bonus * 12u),
        .weapon_kind = weapon_kind,
        .ally_shot_index = 2,
        .stage = stage,
        .best = best_score,
        .seed = 0xB0550001u + best_score,
    };
    game->boss_hp = game->boss_max_hp;
    game->player_hp = game->player_max_hp;
    setup_target(game);
}

static void finish_world_boss(world_boss_game_t *game, bool victory)
{
    if (game->complete) {
        return;
    }
    game->complete = true;
    game->victory = victory;
    game->phase = WORLD_BOSS_FINISHED;
    uint32_t score = (uint32_t)game->player_damage * 12u + (victory ? 1800u : 250u);
    if (score > game->best) {
        game->best = score;
        game->new_best = true;
    }
}

static float marker_accuracy(const world_boss_game_t *game)
{
    float distance = fabsf(game->marker - game->target_center);
    float half = game->target_width * 0.5f;
    if (distance > half) {
        float value = 1.0f - (distance - half) * 2.5f;
        return value < 0.15f ? 0.15f : value;
    }
    return 1.0f - (distance / (half + 0.001f)) * 0.25f;
}

static void ally_hit_boss(world_boss_game_t *game, uint16_t damage)
{
    if (damage >= game->boss_hp) {
        game->ally_damage += game->boss_hp;
        game->boss_hp = 0;
        finish_world_boss(game, true);
        return;
    }
    game->boss_hp -= damage;
    game->ally_damage += damage;
}

void world_boss_game_update(world_boss_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->complete || game->exit_requested) {
        return;
    }
    game->battle_ms += elapsed_ms;
    game->phase_ms += elapsed_ms;
    game->ally_ms += elapsed_ms;
    game->guard_cooldown_ms =
        game->guard_cooldown_ms > elapsed_ms
            ? (uint16_t)(game->guard_cooldown_ms - elapsed_ms) : 0;

    if (game->battle_ms >= BOSS_BATTLE_LIMIT_MS) {
        finish_world_boss(game, false);
        return;
    }
    if (game->ally_projectile_active) {
        game->ally_fx_ms =
            game->ally_fx_ms > UINT16_MAX - elapsed_ms
                ? UINT16_MAX
                : (uint16_t)(game->ally_fx_ms + elapsed_ms);
        if (game->ally_fx_ms >= BOSS_PROJECTILE_MS) {
            game->ally_projectile_active = false;
            game->ally_impact_active = true;
            game->ally_impact_ms = 0;
            ally_hit_boss(game, game->ally_pending_damage);
            if (game->complete) {
                return;
            }
        }
    }
    if (game->ally_impact_active) {
        game->ally_impact_ms =
            game->ally_impact_ms > UINT16_MAX - elapsed_ms
                ? UINT16_MAX
                : (uint16_t)(game->ally_impact_ms + elapsed_ms);
        if (game->ally_impact_ms >= BOSS_IMPACT_MS) {
            game->ally_impact_active = false;
        }
    }
    if (!game->ally_projectile_active && game->ally_ms >= 1300) {
        game->ally_ms = 0;
        game->ally_fx_ms = 0;
        game->ally_shot_index =
            (uint8_t)((game->ally_shot_index + 1u) % 3u);
        game->ally_pending_damage =
            (uint16_t)(18u + game->stage * 5u +
                       boss_random(&game->seed) % 15u);
        game->ally_projectile_active = true;
    }

    if (game->phase == WORLD_BOSS_CHARGE ||
        game->phase == WORLD_BOSS_TELEGRAPH) {
        float dt = (float)elapsed_ms / 1000.0f;
        game->marker += game->marker_speed * dt;
        if (game->marker > 1.0f) {
            game->marker = 2.0f - game->marker;
            game->marker_speed = -game->marker_speed;
        } else if (game->marker < 0.0f) {
            game->marker = -game->marker;
            game->marker_speed = -game->marker_speed;
        }
    }

    if (game->phase == WORLD_BOSS_PLAYER_HIT && game->phase_ms >= 320) {
        game->phase = WORLD_BOSS_TELEGRAPH;
        game->phase_ms = 0;
        game->guarding = false;
        setup_target(game);
    } else if (game->phase == WORLD_BOSS_TELEGRAPH && game->phase_ms >= 1050) {
        uint16_t base_damage = (uint16_t)(28u + game->stage * 5u +
                                         boss_random(&game->seed) % 16u);
        uint16_t damage = game->guarding
                              ? base_damage / 2u
                              : (uint16_t)((base_damage *
                                            BOSS_UNGUARDED_DAMAGE_PERCENT + 50u) /
                                           100u);
        damage = (uint16_t)(((uint32_t)damage *
                             BOSS_ATTACK_DAMAGE_PERCENT + 50u) / 100u);
        game->boss_attack_pending_damage = damage;
        game->boss_attack_damage_applied = false;
        game->phase = WORLD_BOSS_ENEMY_HIT;
        game->phase_ms = 0;
    } else if (game->phase == WORLD_BOSS_ENEMY_HIT) {
        if (!game->boss_attack_damage_applied && game->phase_ms >= 220) {
            uint16_t damage = game->boss_attack_pending_damage;
            game->boss_attack_damage_applied = true;
            if (damage >= game->player_hp) {
                game->player_hp = 0;
                finish_world_boss(game, false);
                return;
            }
            game->player_hp -= damage;
        }
        if (game->phase_ms >= 450) {
            game->phase = WORLD_BOSS_CHARGE;
            game->phase_ms = 0;
            game->guarding = false;
            setup_target(game);
        }
    }
}

bool world_boss_game_handle_key(world_boss_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_MENU) {
        if (!game->complete) {
            uint32_t score = (uint32_t)game->player_damage * 12u;
            if (score > game->best) {
                game->best = score;
            }
        }
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (game->complete) {
            game->exit_requested = true;
        } else {
            game->paused = !game->paused;
        }
        return true;
    }
    if (key == INPUT_KEY_A) {
        if (game->complete) {
            game->exit_requested = true;
            return true;
        }
        if (game->phase == WORLD_BOSS_CHARGE) {
            if (game->weapon_uses < UINT8_MAX) {
                ++game->weapon_uses;
            }
            uint16_t damage = (uint16_t)(18u + game->strength / 18u +
                                        (uint16_t)(marker_accuracy(game) * 28.0f));
            if (damage >= game->boss_hp) {
                game->player_damage += game->boss_hp;
                game->boss_hp = 0;
                finish_world_boss(game, true);
            } else {
                game->boss_hp -= damage;
                game->player_damage += damage;
                game->phase = WORLD_BOSS_PLAYER_HIT;
                game->phase_ms = 0;
            }
            return true;
        }
        if (game->phase == WORLD_BOSS_TELEGRAPH &&
            game->guard_cooldown_ms == 0) {
            game->guarding = true;
            game->guard_cooldown_ms = BOSS_GUARD_COOLDOWN_MS;
            return true;
        }
    }
    return false;
}

static void draw_boss(int x, int y, uint32_t now_ms)
{
    int pulse = (now_ms / 300u) % 2u == 0 ? 0 : 2;
    display_fill_rect(x - 31, y - 32, 62, 46, DISPLAY_RGB565(91, 115, 102));
    display_fill_circle(x, y - 35, 28, DISPLAY_RGB565(110, 135, 116));
    display_fill_circle(x - 14, y - 44, 7, DISPLAY_YELLOW);
    display_fill_circle(x + 14, y - 44, 7, DISPLAY_YELLOW);
    display_fill_circle(x - 9, y - 35, 3, DISPLAY_NAVY);
    display_fill_circle(x + 9, y - 35, 3, DISPLAY_NAVY);
    display_fill_rect(x - 20, y + 8, 12, 16, DISPLAY_BROWN);
    display_fill_rect(x + 8, y + 8, 12, 16, DISPLAY_BROWN);
    display_line(x - 30, y - 20, x - 42, y - 2 + pulse, DISPLAY_GRAY);
    display_line(x + 30, y - 20, x + 42, y - 2 - pulse, DISPLAY_GRAY);
    display_fill_rect(x - 18, y - 9, 36, 5, DISPLAY_DARK_GREEN);
}

static void draw_ally(int x, int y, uint16_t color, uint32_t now_ms)
{
    int bob = (int)(sinf(now_ms / 210.0f) * 2.0f);
    display_fill_circle(x, y + bob, 6, color);
    display_fill_rect(x + 4, y - 3 + bob, 4, 3, DISPLAY_YELLOW);
}

static void ally_projectile_position(uint8_t index, int *x, int *y)
{
    static const int xs[3] = {48, 69, 188};
    static const int ys[3] = {152, 139, 147};
    uint8_t safe = index < 3 ? index : 0;
    *x = xs[safe];
    *y = ys[safe];
}

static void draw_ally_projectile(const world_boss_game_t *game)
{
    if (!game->ally_projectile_active) {
        return;
    }
    static const uint16_t colors[3] = {
        DISPLAY_SKY, DISPLAY_PINK, DISPLAY_MINT,
    };
    int start_x;
    int start_y;
    ally_projectile_position(game->ally_shot_index, &start_x, &start_y);
    float progress = (float)game->ally_fx_ms / BOSS_PROJECTILE_MS;
    if (progress > 1.0f) {
        progress = 1.0f;
    }
    int target_x = 120;
    int target_y = 87;
    int x = start_x + (int)((target_x - start_x) * progress);
    int y = start_y + (int)((target_y - start_y) * progress);
    uint16_t color = colors[game->ally_shot_index % 3u];
    int tail_x = start_x + (int)((target_x - start_x) *
                                (progress > 0.12f ? progress - 0.12f : 0.0f));
    int tail_y = start_y + (int)((target_y - start_y) *
                                (progress > 0.12f ? progress - 0.12f : 0.0f));
    display_line(tail_x, tail_y, x, y, color);
    display_fill_circle(x, y, 4, color);
    display_fill_circle(x, y, 2, DISPLAY_WHITE);
    for (uint8_t i = 1; i <= 2; ++i) {
        int trail_x = start_x + (int)((target_x - start_x) *
                                     (progress > i * 0.05f
                                          ? progress - i * 0.05f : 0.0f));
        int trail_y = start_y + (int)((target_y - start_y) *
                                     (progress > i * 0.05f
                                          ? progress - i * 0.05f : 0.0f));
        display_fill_circle(trail_x, trail_y, 2, color);
    }
}

static void draw_ally_impact(const world_boss_game_t *game)
{
    if (!game->ally_impact_active) {
        return;
    }
    static const uint16_t colors[3] = {
        DISPLAY_SKY, DISPLAY_PINK, DISPLAY_MINT,
    };
    uint16_t color = colors[game->ally_shot_index % 3u];
    int radius = 9 + game->ally_impact_ms / 24;
    for (uint8_t i = 0; i < 8; ++i) {
        float angle = i * 0.785398f;
        display_line(120, 87,
                     120 + (int)(cosf(angle) * radius),
                     87 + (int)(sinf(angle) * radius), color);
    }
    display_fill_circle(120, 87, 7, DISPLAY_WHITE);
    display_fill_circle(120, 87, 4, color);
}

static void draw_battle_player(uint32_t now_ms)
{
    int x = 40;
    int y = 174 + (int)(sinf(now_ms / 210.0f) * 2.0f);
    uint16_t body = DISPLAY_RGB565(255, 248, 224);
    display_fill_circle(x, y, 9, body);
    display_fill_rect(x - 9, y, 19, 8, body);
    display_fill_rect(x - 4, y - 5, 2, 6, DISPLAY_NAVY);
    display_fill_rect(x + 4, y - 5, 2, 6, DISPLAY_NAVY);
}

static void draw_boss_projectile(const world_boss_game_t *game)
{
    if (game->phase != WORLD_BOSS_ENEMY_HIT ||
        game->boss_attack_damage_applied) {
        return;
    }
    float progress = (float)game->phase_ms / 220.0f;
    if (progress > 1.0f) {
        progress = 1.0f;
    }
    int start_x = 120;
    int start_y = 101;
    int target_x = 40;
    int target_y = 171;
    int x = start_x + (int)((target_x - start_x) * progress);
    int y = start_y + (int)((target_y - start_y) * progress);
    int tail_x = start_x + (int)((target_x - start_x) *
                                (progress > 0.14f ? progress - 0.14f : 0.0f));
    int tail_y = start_y + (int)((target_y - start_y) *
                                (progress > 0.14f ? progress - 0.14f : 0.0f));
    display_line(tail_x, tail_y, x, y, DISPLAY_CORAL);
    display_fill_circle(x, y, 5, DISPLAY_CORAL);
    display_fill_circle(x, y, 2, DISPLAY_YELLOW);
}

static void draw_boss_attack_screen_fx(const world_boss_game_t *game,
                                       uint32_t now_ms)
{
    if (game->phase == WORLD_BOSS_TELEGRAPH) {
        uint8_t pulse = (uint8_t)(16u + (now_ms / 110u) % 4u * 7u);
        display_overlay_blend(DISPLAY_CORAL, pulse);
        display_fill_rect(0, 30, 3, DISPLAY_HEIGHT - 30, DISPLAY_CORAL);
        display_fill_rect(DISPLAY_WIDTH - 3, 30, 3,
                          DISPLAY_HEIGHT - 30, DISPLAY_CORAL);
        int scan_y = 32 + (int)((now_ms / 18u) % 196u);
        display_fill_rect(0, scan_y, DISPLAY_WIDTH, 2, DISPLAY_CORAL);
        return;
    }
    if (game->phase != WORLD_BOSS_ENEMY_HIT) {
        return;
    }
    if (!game->boss_attack_damage_applied) {
        display_overlay_blend(DISPLAY_CORAL, 28);
        display_fill_rect(0, 30, DISPLAY_WIDTH, 2, DISPLAY_YELLOW);
        return;
    }
    if (game->phase_ms < 290) {
        display_overlay_blend(DISPLAY_WHITE,
                              game->guarding ? 62 : 125);
    } else if (game->phase_ms < 400) {
        uint8_t amount = (uint8_t)((game->guarding ? 34u : 70u) -
                                   (game->phase_ms - 290u) / 2u);
        display_overlay_blend(DISPLAY_CORAL, amount);
    }
    for (uint8_t i = 0; i < 7; ++i) {
        int y = 42 + i * 28;
        int offset = (int)((now_ms / 22u + i * 9u) % 17u);
        display_line(0, y + offset, DISPLAY_WIDTH, y - 5 + offset,
                     i % 2u == 0 ? DISPLAY_YELLOW : DISPLAY_CORAL);
    }
}

void world_boss_game_draw(const world_boss_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(84, 74, 118));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_WORLD_BOSS), DISPLAY_YELLOW, 1);
    char info[48];
    uint32_t remaining = BOSS_BATTLE_LIMIT_MS > game->battle_ms
                             ? BOSS_BATTLE_LIMIT_MS - game->battle_ms : 0;
    snprintf(info, sizeof(info), "%lu  %s %u", (unsigned long)(remaining / 1000u),
             i18n_text(I18N_ALLIES), 3u);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    display_fill_circle(205, 55, 17, DISPLAY_CORAL);
    display_fill_rect(0, 112, DISPLAY_WIDTH, 128, DISPLAY_RGB565(93, 121, 79));
    int shake = game->phase == WORLD_BOSS_TELEGRAPH
                    ? (int)(sinf(now_ms / 30.0f) * 3.0f) : 0;
    draw_boss(120 + shake, 118, now_ms);
    draw_ally(48, 152, DISPLAY_SKY, now_ms);
    draw_ally(69, 139, DISPLAY_PINK, now_ms + 70u);
    draw_ally(188, 147, DISPLAY_MINT, now_ms + 140u);
    draw_battle_player(now_ms);
    draw_ally_projectile(game);
    draw_ally_impact(game);
    draw_boss_projectile(game);
    if (game->weapon_kind > 0) {
        uint16_t fx = weapon_effect_color(game->weapon_kind);
        for (int i = 0; i < 6; ++i) {
            int x = 120 + (int)(cosf(now_ms / 300.0f + i * 1.047f) * 62.0f);
            int y = 148 + (int)(sinf(now_ms / 240.0f + i * 1.047f) * 24.0f);
            display_fill_circle(x, y, i % 2 == 0 ? 2 : 1, fx);
        }
    }

    display_text(8, 36, "BOSS", DISPLAY_WHITE, 1);
    int boss_fill = game->boss_hp * 150 / game->boss_max_hp;
    display_round_rect(44, 36, 152, 10, 4, DISPLAY_NAVY);
    display_fill_rect(47, 39, boss_fill, 4, DISPLAY_CORAL);
    display_text(8, 50, "HP", DISPLAY_WHITE, 1);
    int player_fill = game->player_hp * 88 / game->player_max_hp;
    display_round_rect(34, 50, 92, 10, 4, DISPLAY_NAVY);
    uint16_t player_color =
        game->player_hp * 3 > game->player_max_hp * 2 ? DISPLAY_GREEN :
        game->player_hp * 3 > game->player_max_hp ? DISPLAY_YELLOW :
                                                     DISPLAY_CORAL;
    display_fill_rect(36, 52, player_fill, 6, player_color);
    snprintf(info, sizeof(info), "%u/%u",
             game->player_hp, game->player_max_hp);
    display_text(132, 50, info, DISPLAY_WHITE, 1);

    display_round_rect(18, 189, 204, 29, 6, DISPLAY_NAVY);
    display_fill_rect(23, 194, 194, 19, DISPLAY_WHITE);
    int target_x = 23 + (int)((game->target_center - game->target_width / 2.0f) * 194.0f);
    int target_w = (int)(game->target_width * 194.0f);
    display_fill_rect(target_x, 194, target_w, 19, DISPLAY_CORAL);
    int marker_x = 23 + (int)(game->marker * 194.0f);
    display_fill_rect(marker_x - 2, 191, 5, 25, DISPLAY_BLUE);

    if (game->phase == WORLD_BOSS_CHARGE) {
        display_text_center(120, 220, i18n_text(I18N_ATTACK), DISPLAY_YELLOW, 1);
    } else if (game->phase == WORLD_BOSS_TELEGRAPH) {
        for (int i = 0; i < 10; ++i) {
            int x = 120 + (int)(cosf(i * 0.628f) * 47.0f);
            int y = 95 + (int)(sinf(i * 0.628f) * 35.0f);
            display_fill_circle(x, y, 2, DISPLAY_CORAL);
        }
        if (game->guard_cooldown_ms == 0) {
            display_text_center(120, 220,
                                i18n_text(APP_COMPACT_INPUT
                                              ? I18N_GUARD_COMPACT
                                              : I18N_GUARD),
                                DISPLAY_CORAL, 1);
        } else {
            snprintf(info, sizeof(info), "%s CD %u.%us",
                     i18n_text(APP_COMPACT_INPUT
                                   ? I18N_GUARD_COMPACT
                                   : I18N_GUARD),
                     game->guard_cooldown_ms / 1000u,
                     (game->guard_cooldown_ms % 1000u) / 100u);
            display_text_center(120, 220, info, DISPLAY_YELLOW, 1);
        }
    } else if (game->phase == WORLD_BOSS_PLAYER_HIT) {
        uint16_t fx = weapon_effect_color(game->weapon_kind);
        for (int i = 0; i < 8; ++i) {
            float angle = i * 0.785398f;
            display_line(120, 106, 120 + (int)(cosf(angle) * 40.0f),
                         106 + (int)(sinf(angle) * 32.0f), fx);
        }
    } else if (game->phase == WORLD_BOSS_ENEMY_HIT &&
               game->boss_attack_damage_applied && game->phase_ms < 400) {
        for (uint8_t i = 0; i < 8; ++i) {
            float angle = i * 0.785398f;
            display_line(40, 171,
                         40 + (int)(cosf(angle) * 18.0f),
                         171 + (int)(sinf(angle) * 18.0f), DISPLAY_YELLOW);
        }
        snprintf(info, sizeof(info), "-%u", game->boss_attack_pending_damage);
        display_text(54, 155, info, DISPLAY_CORAL, 1);
    }
    snprintf(info, sizeof(info), "%s %u", i18n_text(I18N_CONTRIBUTION),
             game->player_damage);
    display_text_center(145, 180, info, DISPLAY_WHITE, 1);

    draw_boss_attack_screen_fx(game, now_ms);

    if (game->paused) {
        display_fill_rect(40, 82, 160, 42, DISPLAY_NAVY);
        display_text_center(120, 95, i18n_text(I18N_GAME_PAUSED), DISPLAY_YELLOW, 1);
    }
    if (game->complete) {
        display_fill_rect(25, 70, 190, 93, DISPLAY_NAVY);
        display_text_center(120, 83,
                            game->victory ? i18n_text(I18N_WIN) : i18n_text(I18N_RETREAT),
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %u  %s %lu", i18n_text(I18N_CONTRIBUTION),
                 game->player_damage, i18n_text(I18N_GAME_SCORE),
                 (unsigned long)(game->player_damage * 12u +
                                 (game->victory ? 1800u : 250u)));
        display_text_center(120, 108, info, DISPLAY_WHITE, 1);
        display_text_center(120, 136,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_EXIT_COMPACT
                                          : I18N_GAME_EXIT),
                            DISPLAY_GREEN, 1);
    }
}

game_result_t world_boss_game_result(const world_boss_game_t *game)
{
    int score = (int)game->player_damage * 12 + (game->victory ? 1800 : 250);
    game_result_t result = {
        .score = score,
        .coins = score / 28,
        .happiness = game->victory ? 180 : 55,
        .energy = -180,
        .strength = game->victory ? 100 : 45,
        .health = game->victory ? 25 : -10,
        .victory = game->victory,
    };
    return result;
}
