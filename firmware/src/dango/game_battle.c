#include "game_battle.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"

static uint32_t battle_random(uint32_t *state)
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

static void setup_target(battle_game_t *game)
{
    uint32_t seed = (uint32_t)(game->turn * 613u + game->total_damage * 17u + 7u);
    game->marker = 0.0f;
    game->marker_speed = 0.72f + (float)(game->turn % 4u) * 0.09f;
    game->target_width = game->turn % 3u == 0 ? 0.16f : 0.22f;
    game->target_center = 0.18f + (float)(battle_random(&seed) % 650u) / 1000.0f;
}

void battle_game_start(battle_game_t *game, uint16_t strength,
                       uint8_t weapon_kind, uint8_t weapon_bonus,
                       uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (battle_game_t){
        .max_player_hp = (uint16_t)(80u + strength / 20u),
        .max_enemy_hp = (uint16_t)(110u + strength / 18u),
        .strength_bonus = (uint16_t)(strength / 45u + weapon_bonus),
        .weapon_kind = weapon_kind,
        .best = best_score,
        .enemy_kind = strength > 450 ? 1 : 0,
        .phase_timer_ms = 0,
    };
    game->player_hp = game->max_player_hp;
    game->enemy_hp = game->max_enemy_hp;
    setup_target(game);
}

static void finish_battle(battle_game_t *game)
{
    if (game->complete) {
        return;
    }
    game->complete = true;
    game->victory = game->enemy_hp == 0;
    uint32_t score = (uint32_t)game->total_damage * 12u + (game->victory ? 1200u : 200u);
    if (score > game->best) {
        game->best = score;
        game->new_best = true;
    }
    game->phase = BATTLE_PHASE_FINISHED;
}

static float marker_accuracy(const battle_game_t *game)
{
    float distance = fabsf(game->marker - game->target_center);
    float half_width = game->target_width * 0.5f;
    if (distance > half_width) {
        float value = 1.0f - (distance - half_width) * 2.2f;
        return value < 0.2f ? 0.2f : value;
    }
    return 1.0f - (distance / (half_width + 0.001f)) * 0.3f;
}

void battle_game_update(battle_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->complete || game->exit_requested) {
        return;
    }
    float dt = (float)elapsed_ms / 1000.0f;
    if (game->phase == BATTLE_PHASE_CHARGE || game->phase == BATTLE_PHASE_ENEMY_WINDUP) {
        game->marker += game->marker_speed * dt;
        if (game->marker > 1.0f) {
            game->marker = 2.0f - game->marker;
            game->marker_speed = -game->marker_speed;
        } else if (game->marker < 0.0f) {
            game->marker = -game->marker;
            game->marker_speed = -game->marker_speed;
        }
    }

    game->phase_timer_ms += elapsed_ms;
    if (game->phase == BATTLE_PHASE_PLAYER_ATTACK &&
        game->phase_timer_ms >= 300) {
        game->phase = BATTLE_PHASE_ENEMY_WINDUP;
        game->phase_timer_ms = 0;
        game->guarding = false;
        setup_target(game);
    } else if (game->phase == BATTLE_PHASE_ENEMY_WINDUP &&
               game->phase_timer_ms >= 900) {
        uint32_t seed = game->turn * 97u + game->marker * 1000u;
        int damage = 30 + (int)(battle_random(&seed) % 18u);
        if (game->enemy_kind == 1) {
            damage += 8;
        }
        if (game->guarding) {
            damage = damage / 3;
        }
        if (damage >= game->player_hp) {
            game->player_hp = 0;
        } else {
            game->player_hp -= (uint16_t)damage;
        }
        game->phase = BATTLE_PHASE_ENEMY_ATTACK;
        game->phase_timer_ms = 0;
        if (game->player_hp == 0) {
            finish_battle(game);
        }
    } else if (game->phase == BATTLE_PHASE_ENEMY_ATTACK &&
               game->phase_timer_ms >= 450) {
        ++game->turn;
        game->phase = BATTLE_PHASE_CHARGE;
        game->phase_timer_ms = 0;
        game->guarding = false;
        setup_target(game);
    }
}

bool battle_game_handle_key(battle_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_MENU || (key == INPUT_KEY_B && game->complete)) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_A) {
        if (game->complete) {
            game->exit_requested = true;
            return true;
        }
        if (game->phase == BATTLE_PHASE_CHARGE) {
            float accuracy = marker_accuracy(game);
            int damage = 10 + game->strength_bonus + (int)(accuracy * 22.0f);
            if (game->weapon_uses < UINT8_MAX) {
                ++game->weapon_uses;
            }
            if (damage >= game->enemy_hp) {
                game->enemy_hp = 0;
                game->total_damage += (uint16_t)damage;
                finish_battle(game);
            } else {
                game->enemy_hp -= (uint16_t)damage;
                game->total_damage += (uint16_t)damage;
                game->phase = BATTLE_PHASE_PLAYER_ATTACK;
                game->phase_timer_ms = 0;
            }
            return true;
        }
    }
#if APP_COMPACT_INPUT
    if (key == INPUT_KEY_A &&
        game->phase == BATTLE_PHASE_ENEMY_WINDUP) {
        game->guarding = true;
        return true;
    }
#else
    if (key == INPUT_KEY_B && game->phase == BATTLE_PHASE_ENEMY_WINDUP) {
        game->guarding = true;
        return true;
    }
#endif
    return false;
}

static void draw_health_bar(int x, int y, int width, uint16_t value, uint16_t maximum,
                            bool right_aligned)
{
    display_rect(x, y, width, 10, DISPLAY_NAVY);
    int inner = value * (width - 4) / (maximum > 0 ? maximum : 1);
    int fill_x = right_aligned ? x + width - 2 - inner : x + 2;
    uint16_t color = value * 3 > maximum * 2 ? DISPLAY_GREEN :
                     value * 3 > maximum ? DISPLAY_YELLOW : DISPLAY_CORAL;
    display_fill_rect(fill_x, y + 2, inner, 6, color);
}

static void draw_player_monster(int x, int y, uint32_t now_ms)
{
    int bounce = (now_ms / 180u) % 2u == 0 ? 0 : 1;
    uint16_t body = DISPLAY_RGB565(255, 248, 224);
    display_fill_circle(x, y - 8 - bounce, 19, body);
    display_fill_rect(x - 19, y - 8 - bounce, 38, 18, body);
    display_fill_circle(x - 13, y + 7 - bounce, 7, body);
    display_fill_circle(x + 13, y + 7 - bounce, 7, body);
    display_fill_rect(x - 8, y - 14 - bounce, 2, 9, DISPLAY_NAVY);
    display_fill_rect(x + 7, y - 14 - bounce, 2, 9, DISPLAY_NAVY);
}

static void draw_enemy_monster(int x, int y, int kind, uint32_t now_ms)
{
    int bounce = (now_ms / 150u) % 2u == 0 ? 0 : 1;
    if (kind == 0) {
        display_fill_circle(x, y - bounce, 19, DISPLAY_PURPLE);
        display_fill_rect(x - 16, y - 2 - bounce, 32, 18, DISPLAY_PURPLE);
        display_fill_circle(x - 6, y - 5 - bounce, 4, DISPLAY_WHITE);
        display_fill_circle(x + 7, y - 5 - bounce, 4, DISPLAY_WHITE);
        display_fill_rect(x - 6, y - 5 - bounce, 3, 3, DISPLAY_NAVY);
        display_fill_rect(x + 7, y - 5 - bounce, 3, 3, DISPLAY_NAVY);
    } else {
        display_fill_rect(x - 16, y - 14 - bounce, 32, 23, DISPLAY_CORAL);
        display_fill_rect(x - 23, y - 6 - bounce, 7, 18, DISPLAY_CORAL);
        display_fill_rect(x + 16, y - 6 - bounce, 7, 18, DISPLAY_CORAL);
        display_fill_rect(x - 9, y - 5 - bounce, 5, 4, DISPLAY_YELLOW);
        display_fill_rect(x + 5, y - 5 - bounce, 5, 4, DISPLAY_YELLOW);
        display_fill_rect(x - 7, y + 2 - bounce, 15, 3, DISPLAY_NAVY);
    }
}

void battle_game_draw(const battle_game_t *game, uint32_t now_ms)
{
    display_clear(DISPLAY_RGB565(122, 87, 206));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_BATTLE), DISPLAY_YELLOW, 1);
    char turn[24];
    snprintf(turn, sizeof(turn), "%s %u", i18n_text(I18N_ROUND), game->turn + 1u);
    display_text_right(232, 7, turn, DISPLAY_WHITE, 1);

    display_fill_rect(0, 31, DISPLAY_WIDTH, 105, DISPLAY_RGB565(91, 204, 255));
    display_fill_circle(214, 53, 16, DISPLAY_YELLOW);
    display_fill_rect(0, 118, DISPLAY_WIDTH, 18, DISPLAY_GREEN);
    display_fill_rect(0, 133, DISPLAY_WIDTH, 3, DISPLAY_DARK_GREEN);

    draw_player_monster(61, 116, now_ms);
    if (game->weapon_kind > 0) {
        uint16_t fx = weapon_effect_color(game->weapon_kind);
        for (int i = 0; i < 5; ++i) {
            int x = 61 + (int)(cosf(now_ms / 260.0f + i * 1.256f) * 25.0f);
            int y = 112 + (int)(sinf(now_ms / 210.0f + i * 1.256f) * 20.0f);
            display_fill_circle(x, y, i % 2 == 0 ? 2 : 1, fx);
        }
    }
    int enemy_shake = game->phase == BATTLE_PHASE_PLAYER_ATTACK
                          ? (int)(sinf(now_ms / 24.0f) * 3.0f) : 0;
    draw_enemy_monster(181 + enemy_shake, 115, game->enemy_kind, now_ms);
    draw_health_bar(12, 40, 88, game->player_hp, game->max_player_hp, false);
    draw_health_bar(140, 40, 88, game->enemy_hp, game->max_enemy_hp, true);

    display_fill_rect(0, 140, DISPLAY_WIDTH, 100, DISPLAY_LIGHT_GRAY);
    display_round_rect(18, 153, 204, 36, 7, DISPLAY_NAVY);
    display_fill_rect(23, 158, 194, 26, DISPLAY_WHITE);
    int target_x = 23 + (int)((game->target_center - game->target_width * 0.5f) * 194.0f);
    int target_w = (int)(game->target_width * 194.0f);
    display_fill_rect(target_x, 158, target_w, 26, DISPLAY_CORAL);
    display_fill_rect(target_x + target_w / 2 - 1, 158, 3, 26, DISPLAY_YELLOW);
    int marker_x = 23 + (int)(game->marker * 194.0f);
    display_fill_rect(marker_x - 2, 154, 5, 34, DISPLAY_BLUE);

    if (game->phase == BATTLE_PHASE_CHARGE) {
        display_text_center(120, 193, i18n_text(I18N_ATTACK), DISPLAY_NAVY, 1);
    } else if (game->phase == BATTLE_PHASE_ENEMY_WINDUP) {
        display_text_center(120, 193,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GUARD_COMPACT
                                          : I18N_GUARD),
                            DISPLAY_CORAL, 1);
    } else if (game->phase == BATTLE_PHASE_PLAYER_ATTACK) {
        uint16_t fx = weapon_effect_color(game->weapon_kind);
        for (int i = 0; i < 8; ++i) {
            float angle = i * 0.785398f;
            display_line(181, 103, 181 + (int)(cosf(angle) * 24.0f),
                         103 + (int)(sinf(angle) * 24.0f), fx);
        }
        display_text_center(120, 193, i18n_text(I18N_PERFECT), DISPLAY_DARK_GREEN, 1);
    } else if (game->phase == BATTLE_PHASE_ENEMY_ATTACK) {
        if (game->phase_timer_ms < 180) {
            display_overlay_blend(DISPLAY_CORAL, 70);
        }
        display_text_center(120, 193, i18n_text(I18N_HIT), DISPLAY_CORAL, 1);
    }

    char score[32];
    snprintf(score, sizeof(score), "%s %u", i18n_text(I18N_POWER),
             (unsigned)game->total_damage);
    display_text_center(120, 211, score, DISPLAY_NAVY, 1);

    if (game->complete) {
        display_fill_rect(31, 76, 178, 82, DISPLAY_NAVY);
        display_text_center(120, 88,
                            game->victory ? i18n_text(I18N_WIN) : i18n_text(I18N_LOSE),
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL, 1);
        display_text_center(120, 111,
                            game->new_best ? i18n_text(I18N_NEW_BEST) : score,
                            DISPLAY_WHITE, 1);
        display_text_center(120, 134,
                            i18n_text(APP_COMPACT_INPUT
                                          ? I18N_GAME_RETRY_COMPACT
                                          : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
    }
    display_text_center(120, 226,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_GAME_EXIT_COMPACT
                                      : I18N_GAME_EXIT),
                        DISPLAY_NAVY, 1);
}

game_result_t battle_game_result(const battle_game_t *game)
{
    int score = (int)game->total_damage * 12 + (game->victory ? 1200 : 200);
    game_result_t result = {
        .score = score,
        .coins = score / 30,
        .happiness = game->victory ? 120 : 25,
        .energy = -170,
        .strength = game->victory ? 80 : 30,
        .health = game->victory ? 20 : -20,
        .victory = game->victory,
    };
    return result;
}
