#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

#define SURVIVOR_PLAYER_COUNT 2u
#define SURVIVOR_MAX_ENEMIES 64u
#define SURVIVOR_MAX_BULLETS 96u
#define SURVIVOR_MAX_PICKUPS 6u
#define SURVIVOR_MAX_DAMAGE_TEXT 16u
#define SURVIVOR_MAX_PARTICLES 64u
#define SURVIVOR_MAX_TURRETS 6u
#define SURVIVOR_WAVE_COUNT 50u
#define SURVIVOR_MAX_WEAPON_LEVEL 5u
#define SURVIVOR_PICKUP_HEAL 0xFFu
#define SURVIVOR_PICKUP_KNOCKBACK 0xFEu
#define SURVIVOR_REVIVE_MEDKIT_COST 2u
#define SURVIVOR_REVIVE_HP 4u
#define SURVIVOR_MAX_LEVEL_DURATION_MS 10000.0f
#define SURVIVOR_MAX_LEVEL_RESET 4u
#define SURVIVOR_SCREEN_UNLOCK_WAVE 31u
#define SURVIVOR_TURRET_UNLOCK_WAVE 21u

#define SURVIVOR_PROJECTILE_PULSE 0u
#define SURVIVOR_PROJECTILE_PLASMA 1u
#define SURVIVOR_PROJECTILE_LIGHTNING 2u
#define SURVIVOR_PROJECTILE_MISSILE 3u

#define SURVIVOR_BANNER_WEAPON 0u
#define SURVIVOR_BANNER_MEDKIT 1u
#define SURVIVOR_BANNER_REVIVE 2u
#define SURVIVOR_BANNER_KNOCKBACK 3u
#define SURVIVOR_BANNER_LEVEL_RESET 4u

#define SURVIVOR_SCREEN_FX_KNOCKBACK SURVIVOR_PICKUP_KNOCKBACK

typedef enum {
    SURVIVOR_WEAPON_BASIC = 0,
    SURVIVOR_WEAPON_SPREAD,
    SURVIVOR_WEAPON_RAPID,
    SURVIVOR_WEAPON_LASER,
    SURVIVOR_WEAPON_COUNT,
} survivor_weapon_t;

typedef enum {
    SURVIVOR_TURRET_GUN = 0,
    SURVIVOR_TURRET_LASER,
    SURVIVOR_TURRET_MORTAR,
} survivor_turret_kind_t;

typedef enum {
    SURVIVOR_INPUT_LEFT = 1u << 0,
    SURVIVOR_INPUT_RIGHT = 1u << 1,
    SURVIVOR_INPUT_ACTION = 1u << 2,
    SURVIVOR_INPUT_WAITING = 1u << 3,
} survivor_input_t;

typedef enum {
    SURVIVOR_PHASE_RUNNING = 0,
    SURVIVOR_PHASE_INTERMISSION,
    SURVIVOR_PHASE_COMPLETE,
} survivor_phase_t;

typedef struct {
    float x;
    float fire_cooldown_ms;
    float damage_cooldown_ms;
    float dash_ms;
    float dash_cooldown_ms;
    float muzzle_flash_ms;
    float special_cooldown_ms;
    float deploy_cooldown_ms;
    float weapon_max_timer_ms;
    uint16_t hp;
    uint16_t max_hp;
    uint8_t weapon;
    uint8_t weapon_level;
    uint8_t revive_medkits;
    bool knockback_ready;
    bool alive;
    bool waiting;
} survivor_player_t;

typedef struct {
    float x;
    float y;
    float speed;
    float hit_flash_ms;
    float sway_phase;
    float breach_ms;
    uint16_t hp;
    uint16_t max_hp;
    uint8_t kind;
    uint8_t breach_attack_count;
    bool boss;
    bool breached;
    bool turret_hunter;
    bool active;
} survivor_enemy_t;

typedef struct {
    float x;
    float y;
    float vx;
    float vy;
    float life_ms;
    uint8_t damage;
    uint8_t owner;
    uint8_t pierce;
    uint8_t splash;
    uint8_t turret_kind;
    uint8_t effect;
    bool turret;
    bool active;
} survivor_bullet_t;

typedef struct {
    float x;
    float y;
    float bob_ms;
    uint8_t weapon;
    bool active;
} survivor_pickup_t;

typedef struct {
    float x;
    float y;
    float hp;
    float max_hp;
    float fire_cooldown_ms;
    float lifetime_ms;
    float hit_flash_ms;
    float land_flash_ms;
    uint8_t kind;
    uint8_t level;
    uint8_t owner;
    bool active;
} survivor_turret_t;

typedef struct {
    float x;
    float y;
    float life_ms;
    uint16_t value;
    bool active;
} survivor_damage_text_t;

typedef struct {
    float x;
    float y;
    float vx;
    float vy;
    float life_ms;
    uint16_t color;
    bool active;
} survivor_particle_t;

typedef struct {
    survivor_player_t players[SURVIVOR_PLAYER_COUNT];
    survivor_enemy_t enemies[SURVIVOR_MAX_ENEMIES];
    survivor_bullet_t bullets[SURVIVOR_MAX_BULLETS];
    survivor_pickup_t pickups[SURVIVOR_MAX_PICKUPS];
    survivor_turret_t turrets[SURVIVOR_MAX_TURRETS];
    survivor_damage_text_t damage_text[SURVIVOR_MAX_DAMAGE_TEXT];
    survivor_particle_t particles[SURVIVOR_MAX_PARTICLES];
    uint32_t rng;
    uint32_t fx_rng;
    uint32_t elapsed_ms;
    uint32_t update_accumulator_ms;
    uint32_t phase_ms;
    uint32_t score;
    uint32_t kills;
    uint32_t spawn_ms;
    uint32_t combo_ms;
    uint32_t upgrade_banner_ms;
    float screen_fx_ms;
    float screen_fx_x;
    float boss_warning_ms;
    float shoot_audio_cooldown_ms;
    float hit_audio_cooldown_ms;
    float breach_audio_cooldown_ms;
    float breach_flash_ms;
    float defense_regen_delay_ms;
    float defense_regen_accum_ms;
    uint8_t player_count;
    uint8_t local_player;
    uint8_t wave;
    uint8_t phase;
    uint8_t combo;
    uint8_t screen_fx_kind;
    uint8_t upgrade_banner_kind;
    uint8_t avatar_path;
    uint8_t avatar_stage;
    uint8_t remote_input;
    uint8_t remote_revive_event;
    uint8_t last_input[SURVIVOR_PLAYER_COUNT];
    bool local_waiting;
    uint16_t defense_hp;
    uint16_t defense_max_hp;
    bool boss_spawned;
    bool boss_warning_triggered;
    bool complete;
    bool victory;
    bool exit_requested;
} survivor_game_t;

void survivor_game_start(survivor_game_t *game, uint32_t seed,
                         uint8_t player_count, uint8_t local_player,
                         uint8_t avatar_path, uint8_t avatar_stage);
void survivor_game_set_remote_input(survivor_game_t *game, uint8_t input);
uint8_t survivor_game_take_remote_revive_event(survivor_game_t *game);
void survivor_game_apply_remote_revive(survivor_game_t *game,
                                       uint8_t player_index,
                                       uint16_t defense_hp);
void survivor_game_apply_authoritative_stats(survivor_game_t *game,
                                             uint32_t kills,
                                             uint32_t score,
                                             uint16_t defense_hp);
void survivor_game_set_local_waiting(survivor_game_t *game, bool waiting);
void survivor_game_update_controls(survivor_game_t *game, uint32_t elapsed_ms,
                                   uint8_t local_input, uint8_t remote_input);
void survivor_game_update(survivor_game_t *game, uint32_t elapsed_ms);
bool survivor_game_all_players_waiting(const survivor_game_t *game);
bool survivor_game_local_waiting_for_partner(const survivor_game_t *game);
bool survivor_game_handle_key(survivor_game_t *game, input_key_t key);
void survivor_game_draw(const survivor_game_t *game, uint32_t now_ms);
game_result_t survivor_game_result(const survivor_game_t *game);
