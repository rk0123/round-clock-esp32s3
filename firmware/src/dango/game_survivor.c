#include "game_survivor.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "app_config.h"
#include "audio.h"
#include "display.h"
#include "dango_pet.h"
#include "sprites.h"

#define SURVIVOR_PLAYER_Y 202.0f
#define SURVIVOR_PLAYER_RADIUS 8.0f
#define SURVIVOR_DEFENSE_LINE_Y 174.0f
#define SURVIVOR_GUN_Y 187.0f
#define SURVIVOR_DEFENSE_MAX_HP 100u
#define SURVIVOR_DEFENSE_REGEN_DELAY_MS 1600.0f
#define SURVIVOR_DEFENSE_REGEN_PER_SECOND 3.0f
#define SURVIVOR_TURRET_LIFETIME_MS 11000.0f
#define SURVIVOR_TURRET_DEPLOY_COOLDOWN_MS 3200.0f
#define SURVIVOR_COOP_TURRET_DEPLOY_COOLDOWN_MS 5200.0f
#define SURVIVOR_FIXED_STEP_MS 50u
#define SURVIVOR_SCREEN_WEAPON_LEVEL 3u
#define SURVIVOR_INTERMISSION_MS 2600u
#define SURVIVOR_BULLET_SPEED 255.0f
#define SURVIVOR_SOLO_SCALING_STOP_WAVE 30u
#define SURVIVOR_SOLO_LATE_PRESSURE 30u
#define SURVIVOR_COOP_PRESSURE_START_WAVE 20u
#define SURVIVOR_KNOCKBACK_DISTANCE 36.0f
#define SURVIVOR_SOLO_SCREEN_COOLDOWN_MS 10000.0f

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

static uint32_t survivor_wave_duration_ms(uint8_t wave)
{
    if (wave <= 20u) {
        return 12000u;
    }
    if (wave <= 50u) {
        return 9000u;
    }
    return 7000u;
}

static uint8_t survivor_difficulty_wave(const survivor_game_t *game)
{
    /* Base threat rises every wave; mode pressure keeps retained weapons in check. */
    if (game->player_count == 1 &&
        game->wave > SURVIVOR_SOLO_SCALING_STOP_WAVE) {
        return (uint8_t)(game->wave + SURVIVOR_SOLO_LATE_PRESSURE);
    }
    if (game->player_count > 1 &&
        game->wave > SURVIVOR_COOP_PRESSURE_START_WAVE) {
        uint8_t late_wave =
            (uint8_t)(game->wave - SURVIVOR_COOP_PRESSURE_START_WAVE);
        return (uint8_t)(game->wave + late_wave);
    }
    return game->wave;
}

static uint32_t survivor_random(survivor_game_t *game)
{
    uint32_t value = game->rng != 0 ? game->rng : 0x51A7C0DEu;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->rng = value != 0 ? value : 0x51A7C0DEu;
    return game->rng;
}

static float survivor_random_unit(survivor_game_t *game)
{
    return (float)(survivor_random(game) & 0xFFFFu) / 65535.0f;
}

static uint16_t survivor_outgoing_damage(const survivor_game_t *game,
                                         uint16_t damage)
{
    if (game->player_count == 1 &&
        game->wave > SURVIVOR_SOLO_SCALING_STOP_WAVE) {
        damage = (uint16_t)((damage + 9u) / 10u);
        return damage > 0 ? damage : 1u;
    }
    return damage;
}

static float survivor_turret_max_hp(const survivor_game_t *game,
                                    uint8_t level)
{
    float hp = 8.0f + level * 4.0f;
    return game->player_count > 1 ? hp * 0.75f : hp;
}

static float survivor_turret_lifetime(const survivor_game_t *game,
                                      uint8_t level)
{
    float lifetime =
        SURVIVOR_TURRET_LIFETIME_MS + level * 1200.0f;
    return game->player_count > 1 ? lifetime * 0.75f : lifetime;
}

static uint16_t survivor_turret_damage(const survivor_game_t *game,
                                       uint16_t damage)
{
    damage = survivor_outgoing_damage(game, damage);
    if (game->player_count > 1) {
        damage = (uint16_t)((damage * 4u + 4u) / 5u);
    }
    return damage > 0 ? damage : 1u;
}

static uint32_t survivor_fx_random(survivor_game_t *game)
{
    uint32_t value =
        game->fx_rng != 0 ? game->fx_rng : 0xA5C31E7Bu;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->fx_rng = value != 0 ? value : 0xA5C31E7Bu;
    return game->fx_rng;
}

static float survivor_fx_random_unit(survivor_game_t *game)
{
    return (float)(survivor_fx_random(game) & 0xFFFFu) / 65535.0f;
}

static float point_segment_distance_sq(float px, float py,
                                       float ax, float ay,
                                       float bx, float by)
{
    float dx = bx - ax;
    float dy = by - ay;
    float length_sq = dx * dx + dy * dy;
    if (length_sq <= 0.0001f) {
        dx = px - ax;
        dy = py - ay;
        return dx * dx + dy * dy;
    }
    float t = ((px - ax) * dx + (py - ay) * dy) / length_sq;
    t = clamp_float(t, 0.0f, 1.0f);
    float closest_x = ax + t * dx;
    float closest_y = ay + t * dy;
    dx = px - closest_x;
    dy = py - closest_y;
    return dx * dx + dy * dy;
}

static bool any_player_alive(const survivor_game_t *game)
{
    for (uint8_t i = 0; i < game->player_count; ++i) {
        if (game->players[i].alive) {
            return true;
        }
    }
    return false;
}

bool survivor_game_local_waiting_for_partner(const survivor_game_t *game)
{
    if (game == NULL || game->player_count <= 1 ||
        game->local_player >= game->player_count) {
        return false;
    }
    const survivor_player_t *local = &game->players[game->local_player];
    return local->waiting || (!local->alive && any_player_alive(game));
}

bool survivor_game_all_players_waiting(const survivor_game_t *game)
{
    if (game == NULL || game->player_count <= 1) {
        return false;
    }
    bool has_waiting_player = false;
    for (uint8_t i = 0; i < game->player_count; ++i) {
        const survivor_player_t *player = &game->players[i];
        if (!player->alive) {
            return false;
        }
        if (!player->waiting) {
            return false;
        }
        has_waiting_player = true;
    }
    return has_waiting_player;
}

static survivor_enemy_t *free_enemy(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        if (!game->enemies[i].active) {
            return &game->enemies[i];
        }
    }
    return NULL;
}

static survivor_bullet_t *free_bullet(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_BULLETS; ++i) {
        if (!game->bullets[i].active) {
            return &game->bullets[i];
        }
    }
    return NULL;
}

static survivor_pickup_t *free_pickup(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_PICKUPS; ++i) {
        if (!game->pickups[i].active) {
            return &game->pickups[i];
        }
    }
    return NULL;
}

static survivor_turret_t *free_turret(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        if (!game->turrets[i].active) {
            return &game->turrets[i];
        }
    }
    survivor_turret_t *oldest = &game->turrets[0];
    for (uint8_t i = 1; i < SURVIVOR_MAX_TURRETS; ++i) {
        if (game->turrets[i].lifetime_ms < oldest->lifetime_ms) {
            oldest = &game->turrets[i];
        }
    }
    return oldest;
}

static survivor_damage_text_t *free_damage_text(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_DAMAGE_TEXT; ++i) {
        if (!game->damage_text[i].active) {
            return &game->damage_text[i];
        }
    }
    return NULL;
}

static survivor_particle_t *free_particle(survivor_game_t *game)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_PARTICLES; ++i) {
        if (!game->particles[i].active) {
            return &game->particles[i];
        }
    }
    return NULL;
}

static void add_damage_text(survivor_game_t *game, float x, float y,
                            uint16_t value)
{
    survivor_damage_text_t *text = free_damage_text(game);
    if (text == NULL) {
        return;
    }
    text->x = x;
    text->y = y;
    text->life_ms = 520.0f;
    text->value = value;
    text->active = true;
}

static void add_particle(survivor_game_t *game, float x, float y,
                         float speed, uint16_t color)
{
    survivor_particle_t *particle = free_particle(game);
    if (particle == NULL) {
        return;
    }
    float angle = survivor_fx_random_unit(game) * 6.2831853f;
    float velocity = speed * (0.45f + survivor_fx_random_unit(game) * 0.55f);
    particle->x = x;
    particle->y = y;
    particle->vx = cosf(angle) * velocity;
    particle->vy = sinf(angle) * velocity;
    particle->life_ms = 360.0f + survivor_fx_random_unit(game) * 260.0f;
    particle->color = color;
    particle->active = true;
}

static void burst_particles(survivor_game_t *game, float x, float y,
                            uint8_t count, uint16_t color)
{
    for (uint8_t i = 0; i < count; ++i) {
        add_particle(game, x, y, 46.0f, color);
    }
}

static uint8_t survivor_random_weapon_drop(survivor_game_t *game)
{
    uint8_t weapon_count =
        (uint8_t)(SURVIVOR_WEAPON_COUNT - SURVIVOR_WEAPON_SPREAD);
    uint8_t choice =
        (uint8_t)(survivor_random(game) % (weapon_count + 1u));
    return choice < weapon_count
               ? (uint8_t)(SURVIVOR_WEAPON_SPREAD + choice)
               : SURVIVOR_PICKUP_KNOCKBACK;
}

static void trigger_knockback(survivor_game_t *game, uint8_t player_index)
{
    survivor_player_t *player = &game->players[player_index];
    if (!player->alive || !player->knockback_ready || player->waiting) {
        return;
    }
    player->knockback_ready = false;
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        survivor_enemy_t *enemy = &game->enemies[i];
        if (!enemy->active || !enemy->breached) {
            continue;
        }
        enemy->y = fmaxf(40.0f,
                         enemy->y -
                             (enemy->boss
                                  ? SURVIVOR_KNOCKBACK_DISTANCE * 0.75f
                                  : SURVIVOR_KNOCKBACK_DISTANCE));
        enemy->breached = false;
        enemy->breach_ms = 0.0f;
        enemy->breach_attack_count = 0;
        burst_particles(game, enemy->x, enemy->y + 8.0f, 3, DISPLAY_SKY);
    }
    game->screen_fx_kind = SURVIVOR_SCREEN_FX_KNOCKBACK;
    game->screen_fx_ms = 720.0f;
    game->screen_fx_x = player->x;
    audio_play(AUDIO_FX_SKILL);
}

static void sync_downed_players(survivor_game_t *game)
{
    for (uint8_t i = 0; i < game->player_count; ++i) {
        survivor_player_t *player = &game->players[i];
        if (!player->alive) {
            player->hp = 0;
            player->waiting = false;
        }
    }
}

static void revive_downed_player(survivor_game_t *game,
                                 survivor_player_t *downed,
                                 survivor_player_t *collector)
{
    downed->alive = true;
    downed->waiting = false;
    downed->hp = downed->max_hp > SURVIVOR_REVIVE_HP
                     ? SURVIVOR_REVIVE_HP : downed->max_hp;
    downed->revive_medkits = 0;
    downed->damage_cooldown_ms = 1200.0f;
    downed->fire_cooldown_ms = 300.0f;

    float offset = collector->x < 120.0f ? 20.0f : -20.0f;
    downed->x = clamp_float(collector->x + offset,
                            SURVIVOR_PLAYER_RADIUS,
                            240.0f - SURVIVOR_PLAYER_RADIUS);
    game->upgrade_banner_kind = SURVIVOR_BANNER_REVIVE;
    game->upgrade_banner_ms = 1500;
    burst_particles(game, downed->x, SURVIVOR_PLAYER_Y - 16.0f, 18,
                    DISPLAY_MINT);
    audio_play(AUDIO_FX_SURVIVOR_UPGRADE);
    uint8_t downed_index = (uint8_t)(downed - game->players);
    if (downed_index != game->local_player) {
        game->remote_revive_event = (uint8_t)(downed_index + 1u);
    }
}

static void spawn_enemy(survivor_game_t *game)
{
    survivor_enemy_t *enemy = free_enemy(game);
    if (enemy == NULL) {
        return;
    }
    uint8_t difficulty_wave = survivor_difficulty_wave(game);
    uint8_t advanced =
        difficulty_wave > 1u ? difficulty_wave - 1u : 0u;
    enemy->x = 14.0f + survivor_random_unit(game) * 212.0f;
    enemy->y = 46.0f + survivor_random_unit(game) * 30.0f;
    uint8_t speed_wave = advanced < 29u ? advanced : 29u;
    enemy->speed = 18.0f + speed_wave * 1.2f +
                   survivor_random_unit(game) * 10.0f;
    enemy->hit_flash_ms = 0.0f;
    enemy->sway_phase = survivor_random_unit(game) * 6.2831853f;
    enemy->breach_ms = 0.0f;
    enemy->hp = (uint16_t)(1u + advanced / 2u);
    if ((survivor_random(game) % 7u) == 0u && difficulty_wave > 1u) {
        ++enemy->hp;
    }
    if (difficulty_wave >= 10u &&
        (survivor_random(game) % 6u) == 0u) {
        enemy->hp = (uint16_t)(enemy->hp + 2u);
        enemy->speed *= 1.18f;
    }
    if (difficulty_wave >= 20u &&
        (survivor_random(game) % 4u) == 0u) {
        ++enemy->hp;
    }
    if (game->player_count > 1) {
        enemy->hp = (uint16_t)((enemy->hp * 6u + 4u) / 5u);
    }
    enemy->max_hp = enemy->hp;
    enemy->kind = (uint8_t)(survivor_random(game) % 3u);
    uint8_t hunter_chance =
        enemy->kind == 1
            ? (uint8_t)(50u + difficulty_wave / 2u) :
        enemy->kind == 0
            ? (uint8_t)(18u + difficulty_wave / 3u) :
              (uint8_t)(8u + difficulty_wave / 5u);
    if (hunter_chance > 68u) {
        hunter_chance = 68u;
    }
    enemy->turret_hunter =
        (survivor_random(game) % 100u) < hunter_chance;
    enemy->boss = false;
    enemy->breach_attack_count = 0;
    enemy->breached = false;
    enemy->active = true;
}

static void spawn_boss(survivor_game_t *game)
{
    survivor_enemy_t *enemy = free_enemy(game);
    if (enemy == NULL) {
        for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
            if (game->enemies[i].active && !game->enemies[i].boss) {
                enemy = &game->enemies[i];
                break;
            }
        }
    }
    if (enemy == NULL) {
        return;
    }
    enemy->x = 20.0f + survivor_random_unit(game) * 200.0f;
    enemy->y = 50.0f;
    enemy->speed = 7.0f + (game->wave < 50u ? game->wave : 50u) * 0.5f;
    enemy->hit_flash_ms = 0.0f;
    enemy->sway_phase = 0.0f;
    enemy->breach_ms = 0.0f;
    enemy->hp = (uint16_t)(300u + game->wave * 80u);
    enemy->max_hp = enemy->hp;
    enemy->kind = 2;
    enemy->boss = true;
    enemy->breach_attack_count = 0;
    enemy->turret_hunter = false;
    enemy->breached = false;
    enemy->active = true;
    game->boss_spawned = true;
}

static void spawn_pickup(survivor_game_t *game, float x, float y,
                         uint8_t weapon)
{
    survivor_pickup_t *pickup = free_pickup(game);
    if (pickup == NULL) {
        return;
    }
    pickup->x = clamp_float(x, 14.0f, 226.0f);
    pickup->y = clamp_float(y, 44.0f, 174.0f);
    pickup->bob_ms = survivor_fx_random_unit(game) * 1000.0f;
    pickup->weapon = weapon;
    pickup->active = true;
}

static void drop_reward(survivor_game_t *game, float x, float y, bool boss)
{
    if (boss) {
        for (uint8_t i = 0; i < 2; ++i) {
            spawn_pickup(game, x + (i == 0 ? -12.0f : 12.0f), y,
                         survivor_random_weapon_drop(game));
        }
        spawn_pickup(game, x, y + 12.0f, SURVIVOR_PICKUP_HEAL);
    } else {
        if ((game->kills % 6u) == 0u) {
            spawn_pickup(game, x, y, survivor_random_weapon_drop(game));
        }
        if ((game->kills % 11u) == 0u) {
            spawn_pickup(game, x + 8.0f, y, SURVIVOR_PICKUP_HEAL);
        }
    }
}

static void spawn_bullet(survivor_game_t *game, uint8_t owner,
                         float x, float y, uint8_t damage, uint8_t pierce,
                         uint8_t splash, uint8_t effect)
{
    survivor_bullet_t *bullet = free_bullet(game);
    if (bullet == NULL) {
        return;
    }
    bullet->x = x;
    bullet->y = y;
    bullet->vx = 0.0f;
    bullet->vy = -SURVIVOR_BULLET_SPEED;
    bullet->life_ms = 1000.0f;
    bullet->damage =
        (uint8_t)survivor_outgoing_damage(game, damage);
    bullet->owner = owner;
    bullet->pierce = pierce;
    bullet->splash = splash;
    bullet->turret_kind = SURVIVOR_TURRET_GUN;
    bullet->effect = effect;
    bullet->turret = false;
    bullet->active = true;
}

static float fire_rate_scale(const survivor_game_t *game)
{
    if (game->combo >= 40u) {
        return 0.55f;
    }
    if (game->combo >= 20u) {
        return 0.70f;
    }
    if (game->combo >= 10u) {
        return 0.85f;
    }
    return 1.0f;
}

static void fire_weapon(survivor_game_t *game, uint8_t player_index)
{
    survivor_player_t *player = &game->players[player_index];
    uint8_t level = player->weapon_level;
    float muzzle_y = SURVIVOR_GUN_Y;
    switch ((survivor_weapon_t)player->weapon) {
    case SURVIVOR_WEAPON_SPREAD: {
        bool missiles = level >= 3u;
        uint8_t shots =
            missiles ? 3u : (uint8_t)(3u + level);
        uint16_t total_damage = (uint16_t)(3u * (3u + level));
        uint8_t damage =
            (uint8_t)((total_damage + shots - 1u) / shots);
        for (uint8_t i = 0; i < shots; ++i) {
            float offset =
                ((float)i - (shots - 1u) * 0.5f) *
                (missiles ? 11.0f : 8.0f);
            spawn_bullet(game, player_index, player->x + offset,
                         muzzle_y, damage, 1,
                         missiles ? 10u : 0u,
                         missiles ? SURVIVOR_PROJECTILE_MISSILE
                                  : SURVIVOR_PROJECTILE_PULSE);
        }
        player->fire_cooldown_ms = 330.0f - level * 45.0f;
        break;
    }
    case SURVIVOR_WEAPON_RAPID:
        if (level == 1u) {
            spawn_bullet(game, player_index, player->x, muzzle_y, 3, 1, 0,
                         SURVIVOR_PROJECTILE_PULSE);
        } else {
            uint8_t damage = level >= 3u ? 5u : 3u;
            spawn_bullet(game, player_index, player->x - 4.0f,
                         muzzle_y, damage,
                         level >= 3u ? 2u : 1u, 0,
                         level >= 3u ? SURVIVOR_PROJECTILE_LIGHTNING
                                     : SURVIVOR_PROJECTILE_PULSE);
            spawn_bullet(game, player_index, player->x + 4.0f,
                         muzzle_y, damage,
                         level >= 3u ? 2u : 1u, 0,
                         level >= 3u ? SURVIVOR_PROJECTILE_LIGHTNING
                                     : SURVIVOR_PROJECTILE_PULSE);
        }
        player->fire_cooldown_ms = 100.0f - level * 10.0f;
        break;
    case SURVIVOR_WEAPON_LASER:
        spawn_bullet(game, player_index, player->x, muzzle_y,
                     (uint8_t)(5u + level), (uint8_t)(3u + level), 0,
                     level >= 4u ? SURVIVOR_PROJECTILE_LIGHTNING
                                 : SURVIVOR_PROJECTILE_PLASMA);
        player->fire_cooldown_ms = 285.0f - level * 45.0f;
        break;
    case SURVIVOR_WEAPON_BASIC:
    default:
        if (level >= 3) {
            spawn_bullet(game, player_index, player->x, muzzle_y, 6, 3, 0,
                         SURVIVOR_PROJECTILE_PLASMA);
            spawn_bullet(game, player_index, player->x - 7.0f,
                         muzzle_y, 5, 1, 0, SURVIVOR_PROJECTILE_PULSE);
            spawn_bullet(game, player_index, player->x + 7.0f,
                         muzzle_y, 5, 1, 0, SURVIVOR_PROJECTILE_PULSE);
        } else if (level == 2u) {
            spawn_bullet(game, player_index, player->x, muzzle_y, 4, 2, 0,
                         SURVIVOR_PROJECTILE_PULSE);
            spawn_bullet(game, player_index, player->x - 7.0f,
                         muzzle_y, 4, 1, 0, SURVIVOR_PROJECTILE_PULSE);
            spawn_bullet(game, player_index, player->x + 7.0f,
                         muzzle_y, 4, 1, 0, SURVIVOR_PROJECTILE_PULSE);
        } else {
            spawn_bullet(game, player_index, player->x, muzzle_y, 6, 1, 0,
                         SURVIVOR_PROJECTILE_PULSE);
        }
        player->fire_cooldown_ms = 175.0f - level * 25.0f;
        break;
    }
    player->fire_cooldown_ms *= fire_rate_scale(game);
    player->muzzle_flash_ms = 70.0f;
    if (game->shoot_audio_cooldown_ms <= 0.0f) {
        audio_play(AUDIO_FX_SURVIVOR_SHOOT);
        game->shoot_audio_cooldown_ms = 70.0f;
    }
}

static uint8_t turret_kind_for_weapon(uint8_t weapon)
{
    if (weapon == SURVIVOR_WEAPON_LASER) {
        return SURVIVOR_TURRET_LASER;
    }
    if (weapon == SURVIVOR_WEAPON_SPREAD) {
        return SURVIVOR_TURRET_MORTAR;
    }
    return SURVIVOR_TURRET_GUN;
}

static survivor_enemy_t *nearest_enemy_from(survivor_game_t *game,
                                            float x, float y)
{
    survivor_enemy_t *nearest = NULL;
    float nearest_distance = 1000000.0f;
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        survivor_enemy_t *enemy = &game->enemies[i];
        if (!enemy->active) {
            continue;
        }
        float dx = enemy->x - x;
        float dy = enemy->y - y;
        float distance = dx * dx + dy * dy;
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = enemy;
        }
    }
    return nearest;
}

static survivor_turret_t *nearest_turret_from(survivor_game_t *game,
                                              float x, float y,
                                              float max_distance)
{
    survivor_turret_t *nearest = NULL;
    float nearest_distance = max_distance * max_distance;
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        survivor_turret_t *turret = &game->turrets[i];
        if (!turret->active) {
            continue;
        }
        float dx = turret->x - x;
        float dy = turret->y - y;
        float distance = dx * dx + dy * dy;
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = turret;
        }
    }
    return nearest;
}

static void sync_player_turrets(survivor_game_t *game, uint8_t player_index)
{
    survivor_player_t *player = &game->players[player_index];
    uint8_t kind = turret_kind_for_weapon(player->weapon);
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        survivor_turret_t *turret = &game->turrets[i];
        if (!turret->active || turret->owner != player_index ||
            turret->kind != kind) {
            continue;
        }
        if (player->weapon_level > turret->level) {
            turret->level = player->weapon_level;
            turret->max_hp =
                survivor_turret_max_hp(game, turret->level);
            turret->hp = turret->max_hp;
            turret->land_flash_ms = 420.0f;
            burst_particles(game, turret->x, turret->y, 8,
                            DISPLAY_MINT);
        }
    }
}

static void deploy_turret(survivor_game_t *game, uint8_t player_index)
{
    survivor_player_t *player = &game->players[player_index];
    if (game->wave < SURVIVOR_TURRET_UNLOCK_WAVE ||
        !player->alive || player->waiting ||
        player->deploy_cooldown_ms > 0.0f) {
        return;
    }
    survivor_turret_t *turret = free_turret(game);
    if (turret == NULL) {
        return;
    }
    float offset = 38.0f + player->weapon_level * 6.0f;
    bool throw_right = ((game->kills + player_index) & 1u) == 0u;
    float turret_x = player->x + (throw_right ? offset : -offset);
    if (turret_x < 18.0f || turret_x > 222.0f) {
        turret_x = player->x + (throw_right ? -offset : offset);
    }
    turret->x = clamp_float(turret_x, 18.0f, 222.0f);
    turret->y = SURVIVOR_DEFENSE_LINE_Y - 54.0f;
    turret->level = player->weapon_level;
    turret->kind = turret_kind_for_weapon(player->weapon);
    turret->owner = player_index;
    turret->max_hp = survivor_turret_max_hp(game, turret->level);
    turret->hp = turret->max_hp;
    turret->fire_cooldown_ms = 90.0f;
    turret->lifetime_ms =
        survivor_turret_lifetime(game, turret->level);
    turret->hit_flash_ms = 0.0f;
    turret->land_flash_ms = 480.0f;
    turret->active = true;
    player->deploy_cooldown_ms =
        game->player_count > 1
            ? SURVIVOR_COOP_TURRET_DEPLOY_COOLDOWN_MS
            : SURVIVOR_TURRET_DEPLOY_COOLDOWN_MS;
    burst_particles(game, turret->x, turret->y, 10, DISPLAY_YELLOW);
    audio_play(AUDIO_FX_PINBALL_LAUNCH);
}

static void damage_turret(survivor_game_t *game, survivor_turret_t *turret,
                          float damage)
{
    if (!turret->active) {
        return;
    }
    turret->hp -= damage;
    turret->hit_flash_ms = 160.0f;
    if (turret->hp > 0.0f) {
        return;
    }
    turret->hp = 0.0f;
    turret->active = false;
    burst_particles(game, turret->x, turret->y, 12, DISPLAY_CORAL);
    if (game->hit_audio_cooldown_ms <= 0.0f) {
        audio_play(AUDIO_FX_SURVIVOR_HIT);
        game->hit_audio_cooldown_ms = 110.0f;
    }
}

static void damage_nearest_player(survivor_game_t *game,
                                  const survivor_enemy_t *enemy)
{
    if (game->player_count <= 1) {
        return;
    }
    survivor_player_t *target = NULL;
    float nearest_distance = 1000000.0f;
    for (uint8_t i = 0; i < game->player_count; ++i) {
        survivor_player_t *player = &game->players[i];
        if (!player->alive || player->waiting) {
            continue;
        }
        float distance = fabsf(player->x - enemy->x);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            target = player;
        }
    }
    if (target == NULL || target->damage_cooldown_ms > 0.0f) {
        return;
    }
    target->damage_cooldown_ms = 1100.0f;
    if (target->hp > 0) {
        --target->hp;
    }
    burst_particles(game, target->x, SURVIVOR_PLAYER_Y - 8.0f, 6,
                    DISPLAY_CORAL);
    if (target->hp > 0) {
        if (game->hit_audio_cooldown_ms <= 0.0f) {
            audio_play(AUDIO_FX_SURVIVOR_HIT);
            game->hit_audio_cooldown_ms = 130.0f;
        }
        return;
    }
    target->hp = 0;
    target->alive = false;
    target->waiting = false;
    target->revive_medkits = 0;
    target->fire_cooldown_ms = 0.0f;
    burst_particles(game, target->x, SURVIVOR_PLAYER_Y - 12.0f, 18,
                    DISPLAY_CORAL);
}

static void spawn_turret_projectile(survivor_game_t *game,
                                    survivor_turret_t *turret,
                                    float target_x, float target_y,
                                    float angle_offset, uint8_t damage,
                                    uint8_t pierce, uint8_t splash,
                                    float speed)
{
    survivor_bullet_t *bullet = free_bullet(game);
    if (bullet == NULL) {
        return;
    }
    float angle = atan2f(target_y - turret->y, target_x - turret->x) +
                  angle_offset;
    bullet->x = turret->x;
    bullet->y = turret->y - 7.0f;
    bullet->vx = cosf(angle) * speed;
    bullet->vy = sinf(angle) * speed;
    bullet->life_ms = 2200.0f;
    bullet->damage = (uint8_t)survivor_turret_damage(game, damage);
    bullet->owner = turret->owner;
    bullet->pierce = pierce;
    bullet->splash = splash;
    bullet->turret_kind = turret->kind;
    bullet->effect =
        turret->kind == SURVIVOR_TURRET_LASER
            ? SURVIVOR_PROJECTILE_LIGHTNING :
        turret->kind == SURVIVOR_TURRET_MORTAR
            ? SURVIVOR_PROJECTILE_MISSILE
            : SURVIVOR_PROJECTILE_PULSE;
    bullet->turret = true;
    bullet->active = true;
}

static void fire_turret(survivor_game_t *game, survivor_turret_t *turret)
{
    survivor_enemy_t *target =
        nearest_enemy_from(game, turret->x, turret->y);
    if (target == NULL) {
        return;
    }
    switch ((survivor_turret_kind_t)turret->kind) {
    case SURVIVOR_TURRET_LASER:
        spawn_turret_projectile(game, turret, target->x, target->y,
                                0.0f, (uint8_t)(4u + turret->level),
                                (uint8_t)(3u + turret->level), 0, 260.0f);
        turret->fire_cooldown_ms = 360.0f - turret->level * 55.0f;
        break;
    case SURVIVOR_TURRET_MORTAR:
        spawn_turret_projectile(game, turret, target->x, target->y,
                                0.0f, (uint8_t)(5u + turret->level), 1,
                                (uint8_t)(13u + turret->level * 5u), 92.0f);
        turret->fire_cooldown_ms = 900.0f - turret->level * 115.0f;
        break;
    case SURVIVOR_TURRET_GUN:
    default: {
        uint8_t shots = turret->level < 3u ? turret->level : 3u;
        uint16_t total_damage = (uint16_t)(3u * turret->level);
        uint8_t damage =
            (uint8_t)((total_damage + shots - 1u) / shots);
        for (uint8_t i = 0; i < shots; ++i) {
            float offset =
                ((float)i - (shots - 1u) * 0.5f) * 0.055f;
            spawn_turret_projectile(game, turret, target->x, target->y,
                                    offset, damage, 1, 0, 250.0f);
        }
        turret->fire_cooldown_ms = 190.0f - turret->level * 28.0f;
        break;
    }
    }
    if (game->player_count > 1) {
        turret->fire_cooldown_ms *= 1.35f;
    }
    if (game->shoot_audio_cooldown_ms <= 0.0f) {
        audio_play(AUDIO_FX_SURVIVOR_SHOOT);
        game->shoot_audio_cooldown_ms = 70.0f;
    }
}

static void update_turrets(survivor_game_t *game, float dt_seconds)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        survivor_turret_t *turret = &game->turrets[i];
        if (!turret->active) {
            continue;
        }
        turret->lifetime_ms -= dt_seconds * 1000.0f;
        turret->fire_cooldown_ms -= dt_seconds * 1000.0f;
        turret->hit_flash_ms =
            fmaxf(0.0f, turret->hit_flash_ms - dt_seconds * 1000.0f);
        turret->land_flash_ms =
            fmaxf(0.0f, turret->land_flash_ms - dt_seconds * 1000.0f);
        if (turret->lifetime_ms <= 0.0f) {
            turret->active = false;
            burst_particles(game, turret->x, turret->y, 8, DISPLAY_SKY);
            continue;
        }
        if (turret->fire_cooldown_ms <= 0.0f) {
            fire_turret(game, turret);
        }
    }
}

static void damage_defense(survivor_game_t *game, uint16_t damage)
{
    if (game->complete || damage == 0) {
        return;
    }
    if (game->defense_hp > damage) {
        game->defense_hp = (uint16_t)(game->defense_hp - damage);
    } else {
        game->defense_hp = 0;
        game->complete = true;
        game->victory = false;
        game->phase = SURVIVOR_PHASE_COMPLETE;
        audio_play(AUDIO_FX_LOSE);
    }
    game->breach_flash_ms = 650.0f;
    game->defense_regen_delay_ms =
        SURVIVOR_DEFENSE_REGEN_DELAY_MS;
    game->defense_regen_accum_ms = 0.0f;
    if (game->hit_audio_cooldown_ms <= 0.0f) {
        audio_play(AUDIO_FX_SURVIVOR_HIT);
        game->hit_audio_cooldown_ms = 130.0f;
    }
}

static void damage_enemy(survivor_game_t *game, survivor_enemy_t *enemy,
                         uint16_t damage)
{
    if (!enemy->active) {
        return;
    }
    uint16_t applied = enemy->hp < damage ? enemy->hp : damage;
    enemy->hit_flash_ms = 110.0f;
    if (game->hit_audio_cooldown_ms <= 0.0f) {
        audio_play(AUDIO_FX_SURVIVOR_HIT);
        game->hit_audio_cooldown_ms = 135.0f;
    }
    add_damage_text(game, enemy->x + 5.0f, enemy->y - 10.0f,
                    applied * 10u);
    if (enemy->hp > damage) {
        enemy->hp = (uint16_t)(enemy->hp - damage);
        return;
    }
    enemy->hp = 0;
    enemy->active = false;
    ++game->kills;
    game->combo = game->combo < UINT8_MAX ? (uint8_t)(game->combo + 1u)
                                          : UINT8_MAX;
    game->combo_ms = 1700;
    uint8_t capped_combo = game->combo < 40u ? game->combo : 40u;
    uint32_t combo_bonus = 1u + capped_combo / 8u;
    uint32_t base_points =
        enemy->boss ? 300u + game->wave * 4u :
                      10u + game->wave / 4u;
    uint32_t points = base_points * combo_bonus;
    game->score += points;
    burst_particles(game, enemy->x, enemy->y,
                    enemy->boss ? 24 : 7,
                    enemy->boss ? DISPLAY_YELLOW : DISPLAY_GREEN);
    drop_reward(game, enemy->x, enemy->y, enemy->boss);
}

static void trigger_screen_weapon(survivor_game_t *game,
                                  uint8_t player_index)
{
    survivor_player_t *player = &game->players[player_index];
    uint8_t damage = 4;
    switch ((survivor_weapon_t)player->weapon) {
    case SURVIVOR_WEAPON_SPREAD:
        damage = 9;
        break;
    case SURVIVOR_WEAPON_RAPID:
        damage = 7;
        break;
    case SURVIVOR_WEAPON_LASER:
        damage = 18;
        break;
    case SURVIVOR_WEAPON_BASIC:
    default:
        damage = 12;
        break;
    }
    if (player->weapon_level > SURVIVOR_SCREEN_WEAPON_LEVEL) {
        damage = (uint8_t)(damage +
                           (player->weapon_level -
                            SURVIVOR_SCREEN_WEAPON_LEVEL) * 2u);
    }
    game->screen_fx_kind = player->weapon;
    game->screen_fx_ms = 720.0f;
    game->screen_fx_x = player->x;
    float screen_cooldown =
        game->player_count == 1
            ? SURVIVOR_SOLO_SCREEN_COOLDOWN_MS : 4800.0f;
    player->special_cooldown_ms =
        screen_cooldown - player->weapon_level * 250.0f;
    damage = (uint8_t)survivor_outgoing_damage(game, damage);
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        if (game->enemies[i].active) {
            damage_enemy(game, &game->enemies[i], damage);
        }
    }
    burst_particles(game, player->x, SURVIVOR_PLAYER_Y - 20.0f, 24,
                    DISPLAY_YELLOW);
    audio_play(AUDIO_FX_SKILL);
}

static void update_player(survivor_game_t *game, uint8_t index,
                          uint8_t input, float dt_seconds)
{
    survivor_player_t *player = &game->players[index];
    if (!player->alive || player->waiting) {
        return;
    }
    player->damage_cooldown_ms =
        fmaxf(0.0f, player->damage_cooldown_ms - dt_seconds * 1000.0f);
    player->fire_cooldown_ms =
        fmaxf(0.0f, player->fire_cooldown_ms - dt_seconds * 1000.0f);
    player->deploy_cooldown_ms =
        fmaxf(0.0f, player->deploy_cooldown_ms - dt_seconds * 1000.0f);
    player->muzzle_flash_ms =
        fmaxf(0.0f, player->muzzle_flash_ms - dt_seconds * 1000.0f);
    player->special_cooldown_ms =
        fmaxf(0.0f, player->special_cooldown_ms - dt_seconds * 1000.0f);
    if (game->phase == SURVIVOR_PHASE_RUNNING &&
        player->weapon_level >= SURVIVOR_MAX_WEAPON_LEVEL &&
        player->weapon_max_timer_ms > 0.0f) {
        player->weapon_max_timer_ms =
            fmaxf(0.0f, player->weapon_max_timer_ms -
                            dt_seconds * 1000.0f);
        if (player->weapon_max_timer_ms <= 0.0f) {
            player->weapon_level = SURVIVOR_MAX_LEVEL_RESET;
            game->upgrade_banner_kind = SURVIVOR_BANNER_LEVEL_RESET;
            game->upgrade_banner_ms = 1200;
        }
    }

    int direction = 0;
    if ((input & SURVIVOR_INPUT_LEFT) != 0) {
        --direction;
    }
    if ((input & SURVIVOR_INPUT_RIGHT) != 0) {
        ++direction;
    }
    player->x = clamp_float(
        player->x + direction * 82.0f * dt_seconds,
        SURVIVOR_PLAYER_RADIUS, 240.0f - SURVIVOR_PLAYER_RADIUS);
    if (player->fire_cooldown_ms <= 0.0f) {
        fire_weapon(game, index);
    }
    bool screen_special_enabled =
        game->wave >= SURVIVOR_SCREEN_UNLOCK_WAVE;
    if (screen_special_enabled &&
        player->weapon_level >= SURVIVOR_SCREEN_WEAPON_LEVEL &&
        player->special_cooldown_ms <= 0.0f) {
        trigger_screen_weapon(game, index);
    }
}

static void update_enemies(survivor_game_t *game, float dt_seconds)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        survivor_enemy_t *enemy = &game->enemies[i];
        if (!enemy->active) {
            continue;
        }
        enemy->hit_flash_ms =
            fmaxf(0.0f, enemy->hit_flash_ms - dt_seconds * 1000.0f);
        enemy->sway_phase += dt_seconds * (enemy->boss ? 0.6f : 1.7f);
        survivor_turret_t *turret =
            enemy->turret_hunter
                ? nearest_turret_from(game, enemy->x, enemy->y, 145.0f)
                : NULL;
        if (turret != NULL) {
            float dx = turret->x - enemy->x;
            float dy = turret->y - enemy->y;
            float distance = sqrtf(dx * dx + dy * dy);
            if (enemy->breached) {
                enemy->breached = false;
                enemy->breach_ms = 0.0f;
                enemy->breach_attack_count = 0;
            }
            if (distance > 12.0f) {
                float step = enemy->speed * dt_seconds;
                if (step > distance) {
                    step = distance;
                }
                enemy->x += dx / distance * step;
                enemy->y += dy / distance * step;
            } else {
                enemy->breach_ms += dt_seconds * 1000.0f;
                float attack_interval = enemy->boss ? 520.0f : 680.0f;
                if (enemy->breach_ms >= attack_interval) {
                    enemy->breach_ms -= attack_interval;
                    damage_turret(game, turret,
                                  enemy->boss ? 5.0f : 2.0f);
                }
            }
            continue;
        }

        float target_x = enemy->x;
        float target_distance = 1000000.0f;
        for (uint8_t player_index = 0;
             player_index < game->player_count; ++player_index) {
            survivor_player_t *player = &game->players[player_index];
            if (!player->alive || player->waiting) {
                continue;
            }
            float distance = fabsf(player->x - enemy->x);
            if (distance < target_distance) {
                target_distance = distance;
                target_x = player->x;
            }
        }
        float track_speed =
            enemy->boss ? 4.0f : 5.0f + game->wave * 0.08f;
        if (target_x < enemy->x - 1.0f) {
            enemy->x -= track_speed * dt_seconds;
        } else if (target_x > enemy->x + 1.0f) {
            enemy->x += track_speed * dt_seconds;
        }
        enemy->x = clamp_float(
            enemy->x + sinf(enemy->sway_phase) * dt_seconds *
                           (enemy->boss ? 2.0f : 4.0f),
            10.0f, 230.0f);
        enemy->y += enemy->speed * dt_seconds;
        if (enemy->y >= SURVIVOR_DEFENSE_LINE_Y) {
            enemy->y = SURVIVOR_DEFENSE_LINE_Y;
            if (!enemy->breached) {
                enemy->breached = true;
                enemy->breach_ms = enemy->boss ? 250.0f : 420.0f;
                game->breach_flash_ms = 650.0f;
                if (game->breach_audio_cooldown_ms <= 0.0f) {
                    audio_play(AUDIO_FX_ALERT);
                    game->breach_audio_cooldown_ms = 1200.0f;
                }
            }
            enemy->breach_ms += dt_seconds * 1000.0f;
            float attack_interval = enemy->boss ? 620.0f : 820.0f;
            if (enemy->breach_ms >= attack_interval) {
                enemy->breach_ms -= attack_interval;
                ++enemy->breach_attack_count;
                uint8_t melee_period = enemy->boss ? 4u : 6u;
                if ((enemy->breach_attack_count % melee_period) == 0u) {
                    damage_nearest_player(game, enemy);
                }
                damage_defense(game, enemy->boss ? 5u : 1u);
            }
        } else {
            enemy->breached = false;
            enemy->breach_attack_count = 0;
        }
    }
}

static void update_defense_regen(survivor_game_t *game, float dt_seconds)
{
    bool under_attack = false;
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        if (game->enemies[i].active && game->enemies[i].breached) {
            under_attack = true;
            break;
        }
    }
    if (under_attack) {
        game->defense_regen_delay_ms =
            SURVIVOR_DEFENSE_REGEN_DELAY_MS;
        game->defense_regen_accum_ms = 0.0f;
        return;
    }
    if (game->defense_hp >= game->defense_max_hp) {
        game->defense_regen_delay_ms = 0.0f;
        game->defense_regen_accum_ms = 0.0f;
        return;
    }
    float regen_seconds = dt_seconds;
    if (game->defense_regen_delay_ms > 0.0f) {
        float delay_seconds = game->defense_regen_delay_ms / 1000.0f;
        if (dt_seconds <= delay_seconds) {
            game->defense_regen_delay_ms -= dt_seconds * 1000.0f;
            return;
        }
        regen_seconds -= delay_seconds;
        game->defense_regen_delay_ms = 0.0f;
    }
    game->defense_regen_accum_ms +=
        regen_seconds * SURVIVOR_DEFENSE_REGEN_PER_SECOND;
    while (game->defense_regen_accum_ms >= 1.0f &&
           game->defense_hp < game->defense_max_hp) {
        ++game->defense_hp;
        game->defense_regen_accum_ms -= 1.0f;
    }
    if (game->defense_hp >= game->defense_max_hp) {
        game->defense_hp = game->defense_max_hp;
        game->defense_regen_accum_ms = 0.0f;
    }
}

static void update_bullets(survivor_game_t *game, float dt_seconds)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_BULLETS; ++i) {
        survivor_bullet_t *bullet = &game->bullets[i];
        if (!bullet->active) {
            continue;
        }
        float previous_x = bullet->x;
        float previous_y = bullet->y;
        bullet->x += bullet->vx * dt_seconds;
        bullet->y += bullet->vy * dt_seconds;
        bullet->life_ms -= dt_seconds * 1000.0f;
        if (bullet->life_ms <= 0.0f || bullet->y < 40.0f ||
            bullet->x < 0.0f || bullet->x > 240.0f) {
            bullet->active = false;
            continue;
        }
        for (uint8_t enemy_index = 0;
             enemy_index < SURVIVOR_MAX_ENEMIES; ++enemy_index) {
            survivor_enemy_t *enemy = &game->enemies[enemy_index];
            if (!enemy->active) {
                continue;
            }
            float radius = enemy->boss ? 11.0f : 6.0f;
            float distance_sq = point_segment_distance_sq(
                enemy->x, enemy->y, previous_x, previous_y,
                bullet->x, bullet->y);
            if (distance_sq > (radius + 2.0f) * (radius + 2.0f)) {
                continue;
            }
            damage_enemy(game, enemy, bullet->damage);
            uint16_t impact_color =
                bullet->effect == SURVIVOR_PROJECTILE_LIGHTNING
                    ? DISPLAY_MINT :
                bullet->effect == SURVIVOR_PROJECTILE_MISSILE
                    ? DISPLAY_ORANGE :
                bullet->owner == 0 ? DISPLAY_YELLOW : DISPLAY_SKY;
            burst_particles(game, bullet->x, bullet->y,
                            bullet->effect == SURVIVOR_PROJECTILE_MISSILE
                                ? 5 : 2,
                            impact_color);
            if (bullet->splash > 0) {
                for (uint8_t splash_index = 0;
                     splash_index < SURVIVOR_MAX_ENEMIES; ++splash_index) {
                    survivor_enemy_t *other =
                        &game->enemies[splash_index];
                    if (!other->active || other == enemy) {
                        continue;
                    }
                    float dx = other->x - enemy->x;
                    float dy = other->y - enemy->y;
                    if (dx * dx + dy * dy <=
                        (float)bullet->splash * bullet->splash) {
                        damage_enemy(game, other,
                                     (uint8_t)(bullet->damage / 2u));
                    }
                }
                burst_particles(game, enemy->x, enemy->y, 10,
                                DISPLAY_ORANGE);
            }
            if (bullet->pierce > 1) {
                --bullet->pierce;
            } else {
                bullet->active = false;
            }
            break;
        }
    }
}

static void upgrade_player_weapon(survivor_game_t *game,
                                  survivor_player_t *player,
    uint8_t weapon)
{
    if (weapon == SURVIVOR_PICKUP_KNOCKBACK) {
        if (player->knockback_ready) {
            game->score += 300;
        } else {
            player->knockback_ready = true;
        }
        game->upgrade_banner_kind = SURVIVOR_BANNER_KNOCKBACK;
        game->upgrade_banner_ms = 1200;
        audio_play(AUDIO_FX_SURVIVOR_UPGRADE);
        burst_particles(game, player->x, SURVIVOR_PLAYER_Y - 20.0f, 10,
                        DISPLAY_SKY);
        return;
    }
    if (weapon == SURVIVOR_PICKUP_HEAL) {
        if (game->defense_hp < game->defense_max_hp) {
            game->defense_hp =
                game->defense_hp <= game->defense_max_hp - 12u
                    ? (uint16_t)(game->defense_hp + 12u)
                    : game->defense_max_hp;
        } else {
            game->score += 300;
        }
        game->upgrade_banner_kind = SURVIVOR_BANNER_MEDKIT;
        if (game->player_count > 1) {
            for (uint8_t i = 0; i < game->player_count; ++i) {
                survivor_player_t *downed = &game->players[i];
                if (downed == player || downed->alive) {
                    continue;
                }
                if (downed->revive_medkits <
                    SURVIVOR_REVIVE_MEDKIT_COST) {
                    ++downed->revive_medkits;
                }
                if (downed->revive_medkits >=
                    SURVIVOR_REVIVE_MEDKIT_COST) {
                    revive_downed_player(game, downed, player);
                }
                break;
            }
        }
        game->upgrade_banner_ms = 900;
        if (game->upgrade_banner_kind == SURVIVOR_BANNER_REVIVE) {
            game->upgrade_banner_ms = 1500;
        }
        audio_play(AUDIO_FX_HEAL);
        burst_particles(game, player->x, SURVIVOR_DEFENSE_LINE_Y, 10,
                        DISPLAY_MINT);
        return;
    }
    if (player->weapon == weapon) {
        if (player->weapon_level < SURVIVOR_MAX_WEAPON_LEVEL) {
            ++player->weapon_level;
            if (player->weapon_level >= SURVIVOR_MAX_WEAPON_LEVEL) {
                player->weapon_max_timer_ms =
                    SURVIVOR_MAX_LEVEL_DURATION_MS;
            }
            sync_player_turrets(game, (uint8_t)(player - game->players));
        } else {
            game->score += 600;
        }
    } else {
        player->weapon = weapon;
    }
    game->upgrade_banner_kind = SURVIVOR_BANNER_WEAPON;
    game->upgrade_banner_ms = 1200;
    audio_play(AUDIO_FX_SURVIVOR_UPGRADE);
    burst_particles(game, player->x, SURVIVOR_PLAYER_Y - 24.0f, 8,
                    DISPLAY_YELLOW);
}

static void update_pickups(survivor_game_t *game, float dt_seconds)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_PICKUPS; ++i) {
        survivor_pickup_t *pickup = &game->pickups[i];
        if (!pickup->active) {
            continue;
        }
        pickup->bob_ms += dt_seconds * 1000.0f;
        if (pickup->y < 178.0f) {
            pickup->y = fminf(178.0f, pickup->y + 27.0f * dt_seconds);
        }
        for (uint8_t player_index = 0;
             player_index < game->player_count; ++player_index) {
            survivor_player_t *player = &game->players[player_index];
            if (!player->alive || player->waiting ||
                fabsf(player->x - pickup->x) > 15.0f ||
                fabsf(SURVIVOR_PLAYER_Y - pickup->y) > 35.0f) {
                continue;
            }
            upgrade_player_weapon(game, player, pickup->weapon);
            pickup->active = false;
            break;
        }
    }
}

static void update_effects(survivor_game_t *game, float dt_seconds)
{
    for (uint8_t i = 0; i < SURVIVOR_MAX_DAMAGE_TEXT; ++i) {
        survivor_damage_text_t *text = &game->damage_text[i];
        if (!text->active) {
            continue;
        }
        text->life_ms -= dt_seconds * 1000.0f;
        text->y -= 24.0f * dt_seconds;
        if (text->life_ms <= 0.0f) {
            text->active = false;
        }
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_PARTICLES; ++i) {
        survivor_particle_t *particle = &game->particles[i];
        if (!particle->active) {
            continue;
        }
        particle->life_ms -= dt_seconds * 1000.0f;
        particle->x += particle->vx * dt_seconds;
        particle->y += particle->vy * dt_seconds;
        particle->vy += 70.0f * dt_seconds;
        if (particle->life_ms <= 0.0f) {
            particle->active = false;
        }
    }
    if (game->combo_ms > 0) {
        uint32_t elapsed = (uint32_t)(dt_seconds * 1000.0f);
        game->combo_ms =
            game->combo_ms > elapsed ? game->combo_ms - elapsed : 0;
        if (game->combo_ms == 0) {
            game->combo = 0;
        }
    }
    if (game->upgrade_banner_ms > 0) {
        uint32_t elapsed = (uint32_t)(dt_seconds * 1000.0f);
        game->upgrade_banner_ms =
            game->upgrade_banner_ms > elapsed
                ? game->upgrade_banner_ms - elapsed : 0;
    }
    if (game->screen_fx_ms > 0.0f) {
        game->screen_fx_ms =
            fmaxf(0.0f, game->screen_fx_ms - dt_seconds * 1000.0f);
    }
    if (game->boss_warning_ms > 0.0f) {
        game->boss_warning_ms =
            fmaxf(0.0f, game->boss_warning_ms -
                            dt_seconds * 1000.0f);
    }
    game->shoot_audio_cooldown_ms =
        fmaxf(0.0f, game->shoot_audio_cooldown_ms -
                        dt_seconds * 1000.0f);
    game->hit_audio_cooldown_ms =
        fmaxf(0.0f, game->hit_audio_cooldown_ms -
                        dt_seconds * 1000.0f);
    game->breach_audio_cooldown_ms =
        fmaxf(0.0f, game->breach_audio_cooldown_ms -
                        dt_seconds * 1000.0f);
    game->breach_flash_ms =
        fmaxf(0.0f, game->breach_flash_ms - dt_seconds * 1000.0f);
}

static void advance_phase(survivor_game_t *game, uint32_t elapsed_ms)
{
    game->phase_ms += elapsed_ms;
    if (game->phase == SURVIVOR_PHASE_RUNNING &&
        game->phase_ms >= survivor_wave_duration_ms(game->wave)) {
        game->score += 25u * game->wave;
        for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
            game->enemies[i].active = false;
        }
        for (uint8_t i = 0; i < game->player_count; ++i) {
            survivor_player_t *player = &game->players[i];
            if (player->alive) {
                player->hp =
                    player->max_hp > SURVIVOR_REVIVE_HP
                        ? SURVIVOR_REVIVE_HP : player->max_hp;
                if (player->weapon_level < SURVIVOR_MAX_WEAPON_LEVEL) {
                    ++player->weapon_level;
                    if (player->weapon_level >=
                        SURVIVOR_MAX_WEAPON_LEVEL) {
                        player->weapon_max_timer_ms =
                            SURVIVOR_MAX_LEVEL_DURATION_MS;
                    }
                    sync_player_turrets(game, i);
                }
            }
            player->damage_cooldown_ms = 900.0f;
        }
        game->upgrade_banner_ms = 0;
        if (game->wave >= SURVIVOR_WAVE_COUNT) {
            game->phase = SURVIVOR_PHASE_COMPLETE;
            game->complete = true;
            game->victory = true;
        } else {
            game->phase = SURVIVOR_PHASE_INTERMISSION;
            game->phase_ms = 0;
            audio_play(AUDIO_FX_SURVIVOR_WAVE);
        }
    } else if (game->phase == SURVIVOR_PHASE_INTERMISSION &&
               game->phase_ms >= SURVIVOR_INTERMISSION_MS) {
        ++game->wave;
        game->phase = SURVIVOR_PHASE_RUNNING;
        game->phase_ms = 0;
        game->spawn_ms = 0;
        game->boss_spawned = false;
        game->boss_warning_triggered = false;
        game->boss_warning_ms = 0.0f;
    }
}

void survivor_game_start(survivor_game_t *game, uint32_t seed,
                         uint8_t player_count, uint8_t local_player,
                         uint8_t avatar_path, uint8_t avatar_stage)
{
    if (game == NULL) {
        return;
    }
    for (uint8_t i = 0; i < SURVIVOR_PLAYER_COUNT; ++i) {
        game->players[i] = (survivor_player_t){
            .x = player_count > 1
                     ? (i == 0 ? 86.0f : 154.0f) : 120.0f,
            .fire_cooldown_ms = (float)i * 110.0f,
            .hp = 8,
            .max_hp = 8,
            .weapon = SURVIVOR_WEAPON_BASIC,
            .weapon_level = 1,
            .weapon_max_timer_ms = 0.0f,
            .revive_medkits = 0,
            .knockback_ready = false,
            .alive = i < player_count,
            .waiting = false,
        };
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        game->enemies[i].active = false;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_BULLETS; ++i) {
        game->bullets[i].active = false;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_PICKUPS; ++i) {
        game->pickups[i].active = false;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        game->turrets[i].active = false;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_DAMAGE_TEXT; ++i) {
        game->damage_text[i].active = false;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_PARTICLES; ++i) {
        game->particles[i].active = false;
    }
    game->rng = seed != 0 ? seed : 0x51A7C0DEu;
    game->fx_rng = game->rng ^ 0xA5C31E7Bu;
    game->elapsed_ms = 0;
    game->update_accumulator_ms = 0;
    game->phase_ms = 0;
    game->score = 0;
    game->kills = 0;
    game->spawn_ms = 0;
    game->combo_ms = 0;
    game->upgrade_banner_ms = 0;
    game->screen_fx_ms = 0.0f;
    game->screen_fx_x = 120.0f;
    game->boss_warning_ms = 0.0f;
    game->shoot_audio_cooldown_ms = 0.0f;
    game->hit_audio_cooldown_ms = 0.0f;
    game->breach_audio_cooldown_ms = 0.0f;
    game->breach_flash_ms = 0.0f;
    game->defense_regen_delay_ms = 0.0f;
    game->defense_regen_accum_ms = 0.0f;
    game->defense_hp = SURVIVOR_DEFENSE_MAX_HP;
    game->defense_max_hp = SURVIVOR_DEFENSE_MAX_HP;
    game->player_count =
        player_count >= 1 && player_count <= SURVIVOR_PLAYER_COUNT
            ? player_count : 1;
    game->local_player =
        local_player < game->player_count ? local_player : 0;
    game->wave = 1;
    game->phase = SURVIVOR_PHASE_RUNNING;
    game->combo = 0;
    game->screen_fx_kind = SURVIVOR_WEAPON_BASIC;
    game->upgrade_banner_kind = SURVIVOR_BANNER_WEAPON;
    game->avatar_path =
        avatar_path <= PET_PATH_BATTLE ? avatar_path : PET_PATH_BALANCED;
    game->avatar_stage =
        avatar_stage >= PET_STAGE_BABY && avatar_stage <= PET_STAGE_ADULT
            ? avatar_stage : PET_STAGE_BABY;
    game->remote_input = 0;
    game->remote_revive_event = 0;
    game->local_waiting = false;
    for (uint8_t i = 0; i < SURVIVOR_PLAYER_COUNT; ++i) {
        game->last_input[i] = 0;
    }
    game->boss_spawned = false;
    game->boss_warning_triggered = false;
    game->complete = false;
    game->victory = false;
    game->exit_requested = false;
    for (uint8_t i = 0; i < 8; ++i) {
        spawn_enemy(game);
    }
    audio_play(AUDIO_FX_BATTLE_START);
}

void survivor_game_set_remote_input(survivor_game_t *game, uint8_t input)
{
    if (game != NULL) {
        game->remote_input = input & 0x0Fu;
    }
}

uint8_t survivor_game_take_remote_revive_event(survivor_game_t *game)
{
    if (game == NULL || game->remote_revive_event == 0) {
        return 0;
    }
    uint8_t target = game->remote_revive_event;
    game->remote_revive_event = 0;
    return target;
}

void survivor_game_apply_remote_revive(survivor_game_t *game,
                                       uint8_t player_index,
                                       uint16_t defense_hp)
{
    if (game == NULL || player_index >= game->player_count ||
        player_index != game->local_player) {
        return;
    }
    uint8_t collector_index = UINT8_MAX;
    for (uint8_t i = 0; i < game->player_count; ++i) {
        if (i != player_index) {
            collector_index = i;
            break;
        }
    }
    if (collector_index == UINT8_MAX) {
        return;
    }
    survivor_player_t *collector = &game->players[collector_index];
    if (!collector->alive) {
        collector->alive = true;
        collector->waiting = false;
        collector->hp = collector->max_hp > SURVIVOR_REVIVE_HP
                            ? SURVIVOR_REVIVE_HP : collector->max_hp;
        collector->revive_medkits = 0;
        collector->damage_cooldown_ms = 1200.0f;
    }
    if (!game->players[player_index].alive) {
        revive_downed_player(game, &game->players[player_index], collector);
    }
    if (defense_hp > 0) {
        game->defense_hp = defense_hp < game->defense_max_hp
                               ? defense_hp : game->defense_max_hp;
        game->defense_regen_delay_ms = 0.0f;
        game->defense_regen_accum_ms = 0.0f;
    }
    if (game->complete && !game->victory && game->defense_hp > 0 &&
        any_player_alive(game)) {
        game->complete = false;
        game->phase = SURVIVOR_PHASE_RUNNING;
        game->update_accumulator_ms = 0;
        game->exit_requested = false;
    }
}

void survivor_game_apply_authoritative_stats(survivor_game_t *game,
                                             uint32_t kills,
                                             uint32_t score,
                                             uint16_t defense_hp)
{
    if (game == NULL) {
        return;
    }
    game->kills = kills;
    game->score = score;
    if (defense_hp <= game->defense_max_hp) {
        game->defense_hp = defense_hp;
    }
}

void survivor_game_set_local_waiting(survivor_game_t *game, bool waiting)
{
    if (game == NULL) {
        return;
    }
    game->local_waiting = waiting;
    if (game->local_player < game->player_count) {
        game->players[game->local_player].waiting = waiting;
    }
}

static void survivor_game_step(survivor_game_t *game, uint32_t elapsed_ms,
                               uint8_t local_input, uint8_t remote_input)
{
    if (game == NULL || game->complete || elapsed_ms == 0) {
        return;
    }
    float dt_seconds = (float)elapsed_ms / 1000.0f;
    uint8_t inputs[SURVIVOR_PLAYER_COUNT] = {0};
    inputs[game->local_player] =
        (local_input & 0x07u) |
        (game->local_waiting ? SURVIVOR_INPUT_WAITING : 0u);
    if (game->player_count > 1) {
        inputs[game->local_player == 0 ? 1 : 0] =
            remote_input & 0x0Fu;
    }
    sync_downed_players(game);
    for (uint8_t i = 0; i < game->player_count; ++i) {
        uint8_t input = inputs[i];
        uint8_t control = input & 0x07u;
        survivor_player_t *player = &game->players[i];
        player->waiting =
            player->alive && game->player_count > 1 &&
            (input & SURVIVOR_INPUT_WAITING) != 0;
        bool action_pressed =
            !player->waiting &&
            (control & SURVIVOR_INPUT_ACTION) != 0 &&
            (game->last_input[i] & SURVIVOR_INPUT_ACTION) == 0;
        update_player(game, i, control, dt_seconds);
        if (action_pressed && player->knockback_ready) {
            trigger_knockback(game, i);
        } else if (action_pressed) {
            deploy_turret(game, i);
        }
        game->last_input[i] = control;
    }
    if (survivor_game_all_players_waiting(game)) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->phase == SURVIVOR_PHASE_RUNNING) {
        game->spawn_ms += elapsed_ms;
        uint8_t difficulty_wave = survivor_difficulty_wave(game);
        uint32_t interval;
        if (difficulty_wave <= 20u) {
            interval = 650u - difficulty_wave * 10u;
        } else {
            uint32_t pressure_step = difficulty_wave - 20u;
            interval = pressure_step < 66u
                           ? 450u - pressure_step * 5u : 120u;
        }
        if (game->player_count > 1) {
            interval = (interval * 9u + 9u) / 10u;
            if (interval < 120u) {
                interval = 120u;
            }
        }
        while (game->spawn_ms >= interval) {
            game->spawn_ms -= interval;
            uint8_t burst =
                (uint8_t)(1u + difficulty_wave / 8u +
                          survivor_random(game) %
                              (uint8_t)(1u + difficulty_wave / 20u));
            for (uint8_t i = 0; i < burst; ++i) {
                spawn_enemy(game);
            }
        }
        if ((game->wave % 5u) == 0u &&
            !game->boss_spawned && !game->boss_warning_triggered &&
            game->phase_ms >= 800u) {
            game->boss_warning_triggered = true;
            game->boss_warning_ms = 2000.0f;
            audio_play(AUDIO_FX_SURVIVOR_BOSS);
        }
    }
    update_turrets(game, dt_seconds);
    update_enemies(game, dt_seconds);
    if (game->complete) {
        update_effects(game, dt_seconds);
        return;
    }
    update_bullets(game, dt_seconds);
    update_pickups(game, dt_seconds);
    update_effects(game, dt_seconds);
    if (game->phase == SURVIVOR_PHASE_RUNNING &&
        game->boss_warning_triggered && !game->boss_spawned &&
        game->boss_warning_ms <= 0.0f) {
        spawn_boss(game);
    }
    update_defense_regen(game, dt_seconds);
    if (!any_player_alive(game)) {
        game->complete = true;
        game->victory = false;
        game->phase = SURVIVOR_PHASE_COMPLETE;
        return;
    }
    advance_phase(game, elapsed_ms);
}

void survivor_game_update_controls(survivor_game_t *game, uint32_t elapsed_ms,
                                   uint8_t local_input, uint8_t remote_input)
{
    if (game == NULL || game->complete || elapsed_ms == 0) {
        return;
    }
    game->update_accumulator_ms += elapsed_ms;
    while (game->update_accumulator_ms >= SURVIVOR_FIXED_STEP_MS &&
           !game->complete) {
        survivor_game_step(game, SURVIVOR_FIXED_STEP_MS,
                           local_input, remote_input);
        game->update_accumulator_ms -= SURVIVOR_FIXED_STEP_MS;
    }
}

void survivor_game_update(survivor_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL) {
        return;
    }
    uint8_t local_input = 0;
    if (input_is_down(INPUT_KEY_LEFT)) {
        local_input |= SURVIVOR_INPUT_LEFT;
    }
    if (input_is_down(INPUT_KEY_RIGHT)) {
        local_input |= SURVIVOR_INPUT_RIGHT;
    }
    if (input_is_down(INPUT_KEY_A)) {
        local_input |= SURVIVOR_INPUT_ACTION;
    }
    survivor_game_update_controls(game, elapsed_ms, local_input,
                                  game->remote_input);
}

bool survivor_game_handle_key(survivor_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    return key == INPUT_KEY_LEFT || key == INPUT_KEY_RIGHT ||
           key == INPUT_KEY_A;
}

static const char *weapon_name(uint8_t weapon)
{
    switch ((survivor_weapon_t)weapon) {
    case SURVIVOR_WEAPON_SPREAD:
        return "SPREAD";
    case SURVIVOR_WEAPON_RAPID:
        return "RAPID";
    case SURVIVOR_WEAPON_LASER:
        return "LASER";
    case SURVIVOR_WEAPON_BASIC:
    default:
        return "PULSE";
    }
}

static void draw_zombie(const survivor_enemy_t *enemy, uint32_t now_ms)
{
    uint16_t body = enemy->hit_flash_ms > 0.0f
                        ? DISPLAY_WHITE :
                      enemy->boss ? DISPLAY_PURPLE :
                      enemy->kind == 0 ? DISPLAY_DARK_GREEN :
                      enemy->kind == 1 ? DISPLAY_GREEN : DISPLAY_BROWN;
    int radius = enemy->boss ? 12 : 5;
    int x = (int)enemy->x;
    int y = (int)enemy->y;
    int sway = (int)(sinf((float)(now_ms + (uint32_t)x * 17u) / 120.0f) *
                     (enemy->boss ? 4.0f : 2.0f));
    display_line(x - radius, y + radius / 2,
                 x - radius - 7 + sway, y + radius + 8, body);
    display_line(x + radius, y + radius / 2,
                 x + radius + 7 - sway, y + radius + 8, body);
    display_fill_circle(x, y, radius, body);
    display_fill_circle(x - radius / 2, y - 2, 2, DISPLAY_CORAL);
    display_fill_circle(x + radius / 2, y - 2, 2, DISPLAY_CORAL);
    display_fill_rect(x - radius / 2, y + radius / 2,
                      radius, 2, DISPLAY_NAVY);
    if (enemy->boss) {
        display_circle(x, y, radius + 3, DISPLAY_YELLOW);
        display_fill_rect(x - radius, y - radius - 9,
                          radius * 2, 3, DISPLAY_CORAL);
        int hp = enemy->max_hp > 0
                     ? (radius * 2) * enemy->hp / enemy->max_hp : 0;
        display_fill_rect(x - radius, y - radius - 9,
                          hp, 3, DISPLAY_GREEN);
    } else if (enemy->hp > 1) {
        display_fill_rect(x - radius, y - radius - 6,
                          radius * 2, 2, DISPLAY_CORAL);
    }
}

static void draw_weapon_pickup(const survivor_pickup_t *pickup,
                               uint32_t now_ms)
{
    int x = (int)pickup->x;
    int y = (int)pickup->y +
            (int)(sinf((float)(now_ms + (uint32_t)pickup->bob_ms) /
                       130.0f) * 3.0f);
    if (pickup->weapon == SURVIVOR_PICKUP_HEAL) {
        display_round_rect(x - 8, y - 8, 16, 16, 3, DISPLAY_WHITE);
        display_fill_rect(x - 2, y - 6, 4, 12, DISPLAY_CORAL);
        display_fill_rect(x - 6, y - 2, 12, 4, DISPLAY_CORAL);
        return;
    }
    if (pickup->weapon == SURVIVOR_PICKUP_KNOCKBACK) {
        display_round_rect(x - 9, y - 8, 18, 16, 3, DISPLAY_SKY);
        display_rect(x - 8, y - 7, 16, 14, DISPLAY_NAVY);
        display_line(x - 5, y + 4, x, y - 2, DISPLAY_WHITE);
        display_line(x, y - 2, x + 5, y + 4, DISPLAY_WHITE);
        display_line(x - 5, y - 1, x, y - 7, DISPLAY_MINT);
        display_line(x, y - 7, x + 5, y - 1, DISPLAY_MINT);
        display_text_center(x, y + 9, "PUSH", DISPLAY_SKY, 1);
        return;
    }
    uint16_t color = pickup->weapon == SURVIVOR_WEAPON_SPREAD
                         ? DISPLAY_PURPLE :
                     pickup->weapon == SURVIVOR_WEAPON_RAPID
                         ? DISPLAY_YELLOW : DISPLAY_SKY;
    display_round_rect(x - 9, y - 8, 18, 16, 3, DISPLAY_NAVY);
    display_rect(x - 8, y - 7, 16, 14, color);
    for (int i = 0; i < 4; ++i) {
        display_fill_rect(x - 5 + i * 3, y - 4, 1, 8, color);
    }
    display_text_center(x, y + 8, weapon_name(pickup->weapon),
                        DISPLAY_WHITE, 1);
}

static void draw_turret(const survivor_turret_t *turret, uint32_t now_ms)
{
    int x = (int)turret->x;
    int y = (int)turret->y;
    uint16_t body = turret->hit_flash_ms > 0.0f
                        ? DISPLAY_WHITE :
                      turret->kind == SURVIVOR_TURRET_LASER
                          ? DISPLAY_SKY :
                      turret->kind == SURVIVOR_TURRET_MORTAR
                          ? DISPLAY_ORANGE : DISPLAY_YELLOW;
    display_fill_rect(x - 10, y + 6, 20, 4, DISPLAY_NAVY);
    display_line(x - 9, y + 8, x - 13, y + 14,
                 turret->kind == SURVIVOR_TURRET_MORTAR
                     ? DISPLAY_BROWN : DISPLAY_GRAY);
    display_line(x + 9, y + 8, x + 13, y + 14,
                 turret->kind == SURVIVOR_TURRET_MORTAR
                     ? DISPLAY_BROWN : DISPLAY_GRAY);
    if (turret->kind == SURVIVOR_TURRET_LASER) {
        display_fill_circle(x, y, 7, DISPLAY_NAVY);
        display_fill_circle(x, y, 5, DISPLAY_SKY);
        display_circle(x, y, 7 + (int)((now_ms / 120u) & 1u),
                       DISPLAY_WHITE);
        display_fill_rect(x - 1, y - 11, 2, 8, DISPLAY_WHITE);
    } else if (turret->kind == SURVIVOR_TURRET_MORTAR) {
        display_fill_circle(x, y, 7, DISPLAY_NAVY);
        display_line(x - 6, y + 5, x + 5, y - 10, DISPLAY_ORANGE);
        display_line(x - 3, y + 5, x + 8, y - 10, DISPLAY_YELLOW);
        display_fill_circle(x + 8, y - 11, 3, DISPLAY_CORAL);
    } else {
        display_round_rect(x - 7, y - 5, 14, 12, 3, DISPLAY_NAVY);
        display_fill_rect(x - 6, y - 4, 12, 9, DISPLAY_YELLOW);
        display_fill_rect(x - 5, y - 12, 2, 8, body);
        display_fill_rect(x + 3, y - 12 - turret->level, 2,
                          8 + turret->level, body);
    }
    if (turret->land_flash_ms > 0.0f) {
        display_circle(x, y, 13, DISPLAY_MINT);
    }
    float hp_percent = turret->max_hp > 0.0f
                           ? turret->hp / turret->max_hp : 0.0f;
    int hp_width = (int)(20.0f * hp_percent);
    display_fill_rect(x - 10, y - 18, 20, 3, DISPLAY_BLACK);
    display_fill_rect(x - 10, y - 18, hp_width, 3,
                      hp_percent <= 0.3f ? DISPLAY_CORAL : DISPLAY_GREEN);
    char level[8];
    snprintf(level, sizeof(level), "L%u", turret->level);
    display_text_center(x, y + 12, level, body, 1);
}

static void draw_player(const survivor_game_t *game, uint8_t index,
                        uint32_t now_ms)
{
    const survivor_player_t *player = &game->players[index];
    if (!player->alive) {
        display_text_center((int)player->x, 186, "DOWN", DISPLAY_CORAL, 1);
        return;
    }
    if (player->waiting) {
        display_text_center((int)player->x, 186, "SLEEP", DISPLAY_SKY, 1);
        return;
    }
    uint8_t path = game->player_count > 1
                       ? (uint8_t)((game->avatar_path + index) % 3u)
                       : game->avatar_path;
    uint8_t stage = game->avatar_stage - PET_STAGE_BABY;
    if (stage > 3) {
        stage = 0;
    }
    const sprite_image_t *sprite = &g_sprites_dino[path][stage];
    int bob = (int)(sinf((float)(now_ms + index * 180u) / 160.0f) * 2.0f);
    int x = (int)player->x - 12;
    int y = 190 + bob;
    if (player->damage_cooldown_ms > 0.0f &&
        (now_ms / 60u) % 2u == 0u) {
        display_sprite_sized(sprite, x, y, 36, 36);
    } else {
        display_sprite_sized(sprite, x, y, 38, 38);
    }
    uint16_t shot_color =
        player->weapon == SURVIVOR_WEAPON_LASER ? DISPLAY_SKY :
        player->weapon == SURVIVOR_WEAPON_SPREAD ? DISPLAY_PURPLE :
        player->weapon == SURVIVOR_WEAPON_RAPID ? DISPLAY_YELLOW :
                                                  DISPLAY_CORAL;
    if (player->muzzle_flash_ms > 0.0f) {
        display_fill_circle((int)player->x, 182, 4, DISPLAY_WHITE);
        display_fill_circle((int)player->x, 182, 2, shot_color);
    }
    if (index == game->local_player) {
        display_line((int)player->x - 4, 181, (int)player->x, 186,
                     DISPLAY_YELLOW);
        display_line((int)player->x + 4, 181, (int)player->x, 186,
                     DISPLAY_YELLOW);
    }
    if (player->knockback_ready) {
        int pulse = 12 + (int)((now_ms / 140u) % 3u);
        display_circle((int)player->x, 201, pulse, DISPLAY_SKY);
        display_fill_rect((int)player->x - 1, 187, 2, 7, DISPLAY_WHITE);
        display_fill_rect((int)player->x - 4, 190, 8, 2, DISPLAY_WHITE);
    }
}

static void draw_screen_weapon_fx(const survivor_game_t *game)
{
    if (game->screen_fx_ms <= 0.0f) {
        return;
    }
    float progress = 1.0f - game->screen_fx_ms / 720.0f;
    int center_x = (int)game->screen_fx_x;
    if (game->screen_fx_kind == SURVIVOR_SCREEN_FX_KNOCKBACK) {
        for (int row = 0; row < 4; ++row) {
            int y = 208 - (int)(progress * 176.0f) + row * 8;
            display_fill_rect(0, y, 240, 2,
                              row & 1 ? DISPLAY_MINT : DISPLAY_SKY);
        }
        for (int x = 12; x < 240; x += 34) {
            display_line(x, 202, x - 10, 190, DISPLAY_WHITE);
        }
        return;
    }
    switch ((survivor_weapon_t)game->screen_fx_kind) {
    case SURVIVOR_WEAPON_SPREAD: {
        int y = 210 - (int)(progress * 180.0f);
        for (int offset = -8; offset <= 8; offset += 4) {
            display_fill_rect(0, y + offset, 240, 2,
                              offset == 0 ? DISPLAY_WHITE
                                          : DISPLAY_PURPLE);
        }
        for (int x = 8; x < 240; x += 28) {
            display_line(x, y, x - 12, y + 30, DISPLAY_YELLOW);
        }
        break;
    }
    case SURVIVOR_WEAPON_RAPID:
        for (int i = 0; i < 18; ++i) {
            int x = (i * 37 + (int)(progress * 120.0f)) % 280 - 20;
            int y = 36 + (i * 29) % 176;
            display_line(x, y, x + 18, y + 12,
                         i & 1 ? DISPLAY_YELLOW : DISPLAY_WHITE);
        }
        break;
    case SURVIVOR_WEAPON_LASER:
        display_fill_rect(center_x - 5, 29, 10, 188, DISPLAY_SKY);
        display_fill_rect(center_x - 2, 29, 4, 188, DISPLAY_WHITE);
        display_fill_rect(0, (int)(36 + progress * 174.0f), 240, 3,
                          DISPLAY_SKY);
        break;
    case SURVIVOR_WEAPON_BASIC:
    default:
        for (int i = 0; i < 16; ++i) {
            float angle = (float)i * 0.39269908f;
            int inner = (int)(progress * 42.0f);
            int outer = (int)(progress * 188.0f);
            display_line(
                center_x + (int)(cosf(angle) * inner),
                204 + (int)(sinf(angle) * inner),
                center_x + (int)(cosf(angle) * outer),
                204 + (int)(sinf(angle) * outer),
                i & 1 ? DISPLAY_YELLOW : DISPLAY_WHITE);
        }
        break;
    }
}

static void draw_boss_warning(const survivor_game_t *game, uint32_t now_ms)
{
    if (game->boss_warning_ms <= 0.0f || game->boss_spawned) {
        return;
    }
    uint16_t color =
        (now_ms / 110u) % 2u == 0u ? DISPLAY_CORAL : DISPLAY_YELLOW;
    display_fill_rect(0, 29, 240, 5, color);
    display_fill_rect(0, 235, 240, 5, color);
    display_fill_rect(0, 29, 5, 211, color);
    display_fill_rect(235, 29, 5, 211, color);
    for (int y = 42; y < 226; y += 22) {
        display_fill_rect(8, y, 224, 2,
                          (y / 22) & 1 ? DISPLAY_CORAL : DISPLAY_ORANGE);
    }
    display_fill_rect(24, 76, 192, 70, DISPLAY_NAVY);
    display_rect(26, 78, 188, 66, color);
    display_text_center(120, 88, "BOSS WAVE", color, 2);
    char timer[20];
    unsigned remaining =
        (unsigned)((game->boss_warning_ms + 999.0f) / 1000.0f);
    snprintf(timer, sizeof(timer), "INCOMING %u", remaining);
    display_text_center(120, 119, timer, DISPLAY_WHITE, 1);
}

static void draw_segmented_gauge(int x, int y, int width, int height,
                                 uint8_t segments, uint8_t filled,
                                 uint16_t color)
{
    if (segments == 0) {
        return;
    }
    int gap = 2;
    int segment_width = (width - gap * (segments - 1)) / segments;
    for (uint8_t i = 0; i < segments; ++i) {
        int sx = x + i * (segment_width + gap);
        bool active = i < filled;
        display_fill_rect(sx, y, segment_width, height,
                          active ? color : DISPLAY_RGB565(53, 62, 78));
        if (active && height >= 6) {
            display_fill_rect(sx + 1, y + 1, segment_width - 2, 1,
                              DISPLAY_WHITE);
        }
    }
}

static void draw_defense_icon(int x, int y, uint16_t color)
{
    display_fill_rect(x + 2, y, 8, 2, color);
    display_fill_rect(x, y + 2, 2, 5, color);
    display_fill_rect(x + 10, y + 2, 2, 5, color);
    display_fill_rect(x + 2, y + 7, 8, 2, color);
    display_fill_rect(x + 4, y + 9, 4, 1, color);
    display_fill_rect(x + 5, y + 10, 2, 1, color);
    display_fill_rect(x + 5, y + 3, 2, 5, DISPLAY_WHITE);
    display_fill_rect(x + 3, y + 5, 6, 1, DISPLAY_WHITE);
}

static void draw_defense_hud(const survivor_game_t *game, uint32_t now_ms)
{
    uint16_t hp_color =
        game->defense_hp <= 20 ? DISPLAY_CORAL :
        game->defense_hp <= 50 ? DISPLAY_ORANGE : DISPLAY_GREEN;
    bool low_pulse =
        game->defense_hp <= 20 && (now_ms / 140u) % 2u == 0u;
    uint16_t frame_color = low_pulse ? DISPLAY_CORAL : DISPLAY_SKY;
    uint16_t panel_color =
        low_pulse ? DISPLAY_RGB565(82, 24, 35) : DISPLAY_BLACK;
    uint8_t defense_segments =
        game->defense_max_hp > 0
            ? (uint8_t)((game->defense_hp * 16u +
                         game->defense_max_hp - 1u) /
                        game->defense_max_hp)
            : 0;
    unsigned defense_percent =
        game->defense_max_hp > 0
            ? (unsigned)((game->defense_hp * 100u +
                          game->defense_max_hp / 2u) /
                         game->defense_max_hp)
            : 0;

    display_fill_rect(1, 30, 238, 24, panel_color);
    display_rect(1, 30, 238, 24, frame_color);
    display_rect(2, 31, 236, 22, frame_color);
    draw_defense_icon(7, 34, hp_color);

    display_fill_rect(25, 33, 166, 16, DISPLAY_BLACK);
    display_rect(25, 33, 166, 16, frame_color);
    draw_segmented_gauge(27, 36, 162, 10, 16,
                         defense_segments, hp_color);

    char line[12];
    snprintf(line, sizeof(line), "%u%%", defense_percent);
    display_text_right(231, 35, line, hp_color, 1);
}

static void draw_radar_scope(const survivor_game_t *game, uint32_t now_ms)
{
    const int center_x = 211;
    const int center_y = 72;
    const int radius = 14;
    display_fill_circle(center_x, center_y, radius, DISPLAY_BLACK);
    display_circle(center_x, center_y, radius, DISPLAY_SKY);
    display_line(center_x - radius + 3, center_y,
                 center_x + radius - 3, center_y, DISPLAY_RGB565(43, 89, 110));
    display_line(center_x, center_y - radius + 3,
                 center_x, center_y + radius - 3, DISPLAY_RGB565(43, 89, 110));
    float sweep = (float)(now_ms % 2400u) * 6.2831853f / 2400.0f;
    display_line(center_x, center_y,
                 center_x + (int)(cosf(sweep) * (radius - 2)),
                 center_y + (int)(sinf(sweep) * (radius - 2)),
                 DISPLAY_MINT);

    float player_x = game->players[game->local_player].x;
    uint8_t plotted = 0;
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES && plotted < 10; ++i) {
        const survivor_enemy_t *enemy = &game->enemies[i];
        if (!enemy->active) {
            continue;
        }
        float dx = (enemy->x - player_x) / 115.0f * (radius - 4);
        float dy = (enemy->y - SURVIVOR_PLAYER_Y) / 150.0f * (radius - 4);
        dx = clamp_float(dx, -(radius - 4), radius - 4);
        dy = clamp_float(dy, -(radius - 4), radius - 4);
        uint16_t color = enemy->boss ? DISPLAY_CORAL :
                         enemy->turret_hunter ? DISPLAY_PURPLE :
                                                DISPLAY_GREEN;
        display_fill_circle(center_x + (int)dx, center_y + (int)dy,
                            enemy->boss ? 2 : 1, color);
        ++plotted;
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        const survivor_turret_t *turret = &game->turrets[i];
        if (!turret->active) {
            continue;
        }
        float dx = (turret->x - player_x) / 115.0f * (radius - 4);
        float dy = (turret->y - SURVIVOR_PLAYER_Y) / 150.0f * (radius - 4);
        display_fill_circle(center_x + (int)clamp_float(
                                dx, -(radius - 4), radius - 4),
                            center_y + (int)clamp_float(
                                dy, -(radius - 4), radius - 4),
                            2, DISPLAY_SKY);
    }
    display_fill_rect(center_x - 1, center_y - 1, 3, 3, DISPLAY_YELLOW);
    display_text(center_x - 9, center_y + radius + 2, "RDR",
                 DISPLAY_SKY, 1);
}

static void draw_tactical_frame(uint32_t now_ms)
{
    uint16_t color =
        (now_ms / 400u) % 2u == 0u ? DISPLAY_SKY : DISPLAY_MINT;
    display_line(0, 31, 14, 31, color);
    display_line(0, 31, 0, 45, color);
    display_line(225, 31, 239, 31, color);
    display_line(239, 31, 239, 45, color);
    display_line(0, 218, 14, 218, color);
    display_line(0, 204, 0, 218, color);
    display_line(225, 218, 239, 218, color);
    display_line(239, 204, 239, 218, color);
}

static void draw_turret_cooldown_dial(const survivor_game_t *game,
                                      const survivor_player_t *player)
{
    const int center_x = 222;
    const int center_y = 210;
    const int radius = 7;
    if (game->wave < SURVIVOR_TURRET_UNLOCK_WAVE) {
        display_circle(center_x, center_y, radius, DISPLAY_GRAY);
        display_rect(center_x - 3, center_y - 2, 7, 7, DISPLAY_GRAY);
        display_fill_rect(center_x - 2, center_y, 5, 4, DISPLAY_GRAY);
        display_line(center_x - 2, center_y - 2,
                     center_x - 2, center_y - 5, DISPLAY_GRAY);
        display_line(center_x + 3, center_y - 2,
                     center_x + 3, center_y - 5, DISPLAY_GRAY);
        display_line(center_x - 2, center_y - 5,
                     center_x + 3, center_y - 5, DISPLAY_GRAY);
        return;
    }
    float cooldown_max =
        game->player_count > 1
            ? SURVIVOR_COOP_TURRET_DEPLOY_COOLDOWN_MS
            : SURVIVOR_TURRET_DEPLOY_COOLDOWN_MS;
    float ready = 1.0f - clamp_float(
        player->deploy_cooldown_ms / cooldown_max, 0.0f, 1.0f);
    uint16_t color = ready >= 1.0f ? DISPLAY_MINT : DISPLAY_ORANGE;
    display_circle(center_x, center_y, radius, DISPLAY_GRAY);
    float angle = -1.5707963f + ready * 6.2831853f;
    display_line(center_x, center_y,
                 center_x + (int)(cosf(angle) * radius),
                 center_y + (int)(sinf(angle) * radius), color);
    display_fill_circle(center_x, center_y, 1, color);
}

void survivor_game_draw(const survivor_game_t *game, uint32_t now_ms)
{
    if (game == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(35, 52, 45));
    for (int lane = 18; lane < 240; lane += 34) {
        for (int y = 34; y < 214; y += 9) {
            display_fill_rect(lane, y, 1, 3, DISPLAY_RGB565(57, 82, 65));
        }
    }
    uint16_t defense_color = (now_ms / 180u) % 2u
                                 ? DISPLAY_CORAL : DISPLAY_ORANGE;
    display_fill_rect(0, (int)SURVIVOR_DEFENSE_LINE_Y, 240, 1,
                      defense_color);
    for (int x = 4; x < 240; x += 16) {
        display_fill_rect(x, (int)SURVIVOR_DEFENSE_LINE_Y - 2,
                          8, 2, defense_color);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, 29, DISPLAY_NAVY);
    char line[48];
    snprintf(line, sizeof(line), "WAVE %u/%u", game->wave,
             SURVIVOR_WAVE_COUNT);
    display_text(7, 5, line, DISPLAY_YELLOW, 1);
    snprintf(line, sizeof(line), "%lu", (unsigned long)game->score);
    display_text_right(232, 5, line, DISPLAY_WHITE, 1);
    int progress = game->phase == SURVIVOR_PHASE_RUNNING
                       ? (int)(game->phase_ms * 222u /
                               survivor_wave_duration_ms(game->wave))
                       : 222;
    display_fill_rect(9, 22, 222, 4, DISPLAY_BLACK);
    display_fill_rect(9, 22, progress, 4,
                      game->phase == SURVIVOR_PHASE_RUNNING
                          ? DISPLAY_ORANGE : DISPLAY_MINT);
    draw_defense_hud(game, now_ms);

    for (uint8_t i = 0; i < SURVIVOR_MAX_PICKUPS; ++i) {
        if (game->pickups[i].active) {
            draw_weapon_pickup(&game->pickups[i], now_ms);
        }
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        if (game->enemies[i].active) {
            draw_zombie(&game->enemies[i], now_ms);
        }
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_TURRETS; ++i) {
        if (game->turrets[i].active) {
            draw_turret(&game->turrets[i], now_ms);
        }
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_BULLETS; ++i) {
        const survivor_bullet_t *bullet = &game->bullets[i];
        if (!bullet->active) {
            continue;
        }
        uint16_t color =
            bullet->effect == SURVIVOR_PROJECTILE_LIGHTNING
                ? DISPLAY_MINT :
            bullet->effect == SURVIVOR_PROJECTILE_MISSILE
                ? DISPLAY_ORANGE :
            bullet->turret
                ? (bullet->turret_kind == SURVIVOR_TURRET_LASER
                       ? DISPLAY_SKY :
                   bullet->turret_kind == SURVIVOR_TURRET_MORTAR
                       ? DISPLAY_ORANGE : DISPLAY_YELLOW)
                : (bullet->owner == 0 ? DISPLAY_YELLOW : DISPLAY_SKY);
        float trail_seconds = bullet->turret ? 0.09f :
                              bullet->pierce > 1 ? 0.075f : 0.06f;
        int x = (int)bullet->x;
        int y = (int)bullet->y;
        if (bullet->effect == SURVIVOR_PROJECTILE_LIGHTNING) {
            int wiggles = (int)((now_ms / 45u + i) % 2u) == 0 ? 4 : -4;
            display_line(x, y, x + wiggles, y + 7,
                         DISPLAY_WHITE);
            display_line(x + wiggles, y + 7, x - wiggles, y + 14,
                         color);
            display_line(x - wiggles, y + 14, x, y + 22,
                         DISPLAY_WHITE);
            display_fill_circle(x, y, 2, DISPLAY_WHITE);
            continue;
        }
        if (bullet->effect == SURVIVOR_PROJECTILE_MISSILE) {
            display_fill_rect(x - 2, y - 4, 5, 9, color);
            display_fill_rect(x, y + 5, 1, 4, DISPLAY_YELLOW);
            display_fill_rect(x - 2, y + 5, 5, 2, DISPLAY_WHITE);
            continue;
        }
        display_line(x, y,
                     (int)(bullet->x - bullet->vx * trail_seconds),
                     (int)(bullet->y - bullet->vy * trail_seconds), color);
        int radius = bullet->splash > 0 ? 4 :
                     bullet->effect == SURVIVOR_PROJECTILE_PLASMA ? 4 :
                     bullet->damage >= 5 ? 3 : 2;
        display_fill_circle(x, y, radius, DISPLAY_WHITE);
        if (bullet->effect == SURVIVOR_PROJECTILE_PLASMA) {
            display_circle(x, y, radius + 2, color);
        }
    }
    for (uint8_t i = 0; i < SURVIVOR_MAX_PARTICLES; ++i) {
        const survivor_particle_t *particle = &game->particles[i];
        if (particle->active) {
            display_fill_rect((int)particle->x, (int)particle->y,
                              2, 2, particle->color);
        }
    }
    for (uint8_t i = 0; i < game->player_count; ++i) {
        draw_player(game, i, now_ms);
    }
    draw_radar_scope(game, now_ms);
    for (uint8_t i = 0; i < SURVIVOR_MAX_DAMAGE_TEXT; ++i) {
        const survivor_damage_text_t *text = &game->damage_text[i];
        if (!text->active) {
            continue;
        }
        snprintf(line, sizeof(line), "%u", text->value);
        uint16_t color = text->value >= 100 ? DISPLAY_YELLOW :
                         text->value >= 30 ? DISPLAY_WHITE : DISPLAY_CORAL;
        display_text_center((int)text->x, (int)text->y, line, color, 1);
    }
    draw_screen_weapon_fx(game);

    const survivor_player_t *local = &game->players[game->local_player];
    uint8_t breach_count = 0;
    for (uint8_t i = 0; i < SURVIVOR_MAX_ENEMIES; ++i) {
        if (game->enemies[i].active && game->enemies[i].breached) {
            ++breach_count;
        }
    }
    if (breach_count > 0) {
        snprintf(line, sizeof(line), "BREACH %u", breach_count);
        display_text_center(120, 14, line, DISPLAY_CORAL, 1);
    }
    if (game->breach_flash_ms > 0.0f) {
        display_fill_rect(0, 29, 240, 3, DISPLAY_CORAL);
        display_fill_rect(0, 237, 240, 3, DISPLAY_CORAL);
        display_fill_rect(0, 29, 3, 211, DISPLAY_CORAL);
        display_fill_rect(237, 29, 3, 211, DISPLAY_CORAL);
    }
    snprintf(line, sizeof(line), "%s L%u",
             weapon_name(local->weapon), local->weapon_level);
    display_fill_rect(3, 219, 84, 19, DISPLAY_NAVY);
    display_text(7, 224, line, DISPLAY_YELLOW, 1);
    for (uint8_t i = 0; i < SURVIVOR_MAX_WEAPON_LEVEL; ++i) {
        display_fill_rect(7 + i * 7, 233, 5, 2,
                          i < local->weapon_level
                              ? DISPLAY_YELLOW : DISPLAY_GRAY);
    }
    if (local->weapon_level >= SURVIVOR_MAX_WEAPON_LEVEL &&
        local->weapon_max_timer_ms > 0.0f) {
        snprintf(line, sizeof(line), "MAX %.1fs",
                 local->weapon_max_timer_ms / 1000.0f);
        display_text(91, 224, line, DISPLAY_ORANGE, 1);
    }
    draw_turret_cooldown_dial(game, local);
    if (game->combo > 1) {
        snprintf(line, sizeof(line), "x%u COMBO",
                 game->combo > 99 ? 99u : game->combo);
        display_text_center(120, 207, line, DISPLAY_ORANGE, 1);
    }
    draw_tactical_frame(now_ms);

    bool local_overlay = survivor_game_local_waiting_for_partner(game);
    bool boss_overlay =
        game->boss_warning_ms > 0.0f && !game->boss_spawned;
    if (!game->complete) {
        if (boss_overlay) {
            draw_boss_warning(game, now_ms);
        } else if (local_overlay) {
            const survivor_player_t *waiting_player =
                &game->players[game->local_player];
            uint16_t pulse =
                (now_ms / 260u) % 2u == 0u
                    ? DISPLAY_CORAL : DISPLAY_ORANGE;
            display_fill_rect(38, 82, 164, 57, DISPLAY_NAVY);
            display_rect(40, 84, 160, 53, pulse);
            display_text_center(
                120, 92,
                waiting_player->waiting ? "PET ASLEEP" : "PLAYER DOWN",
                waiting_player->waiting ? DISPLAY_SKY : pulse, 2);
            if (waiting_player->waiting) {
#if APP_COMPACT_INPUT
                const char *sleep_hint =
                    survivor_game_all_players_waiting(game)
                        ? "BOTH ASLEEP HOLD OK" : "WAITING TO WAKE";
#else
                const char *sleep_hint =
                    survivor_game_all_players_waiting(game)
                        ? "BOTH ASLEEP  B EXIT" : "WAITING TO WAKE";
#endif
                display_text_center(
                    120, 118, sleep_hint, DISPLAY_WHITE, 1);
            } else {
                snprintf(line, sizeof(line), "REVIVE %u/%u MEDKITS",
                         waiting_player->revive_medkits,
                         SURVIVOR_REVIVE_MEDKIT_COST);
                display_text_center(120, 118, line, DISPLAY_WHITE, 1);
            }
        } else {
            if (game->upgrade_banner_ms > 0 &&
                game->phase == SURVIVOR_PHASE_RUNNING) {
                display_round_rect(45, 56, 150, 27, 6, DISPLAY_NAVY);
                if (game->upgrade_banner_kind ==
                    SURVIVOR_BANNER_MEDKIT) {
                    snprintf(line, sizeof(line), "MEDKIT +12 DEF");
                } else if (game->upgrade_banner_kind ==
                           SURVIVOR_BANNER_REVIVE) {
                    snprintf(line, sizeof(line), "PARTNER REVIVED");
                } else if (game->upgrade_banner_kind ==
                           SURVIVOR_BANNER_KNOCKBACK) {
                    snprintf(line, sizeof(line), "KNOCKBACK READY");
                } else if (game->upgrade_banner_kind ==
                           SURVIVOR_BANNER_LEVEL_RESET) {
                    snprintf(line, sizeof(line), "WEAPON RESET L%u",
                             SURVIVOR_MAX_LEVEL_RESET);
                } else {
                    snprintf(line, sizeof(line), "%s POWER UP",
                             weapon_name(local->weapon));
                }
                display_text_center(120, 64, line, DISPLAY_YELLOW, 1);
            }
            if (game->player_count > 1) {
                uint8_t remote_index =
                    game->local_player == 0 ? 1u : 0u;
                const survivor_player_t *remote =
                    &game->players[remote_index];
                int status_y =
                    game->upgrade_banner_ms > 0 &&
                    game->phase == SURVIVOR_PHASE_RUNNING ? 88 : 62;
                if (!remote->alive) {
                    uint16_t pulse =
                        (now_ms / 260u) % 2u == 0u
                            ? DISPLAY_CORAL : DISPLAY_ORANGE;
                    snprintf(line, sizeof(line), "PARTNER DOWN %u/%u",
                             remote->revive_medkits,
                             SURVIVOR_REVIVE_MEDKIT_COST);
                    display_text_center(120, status_y, line, pulse, 1);
                } else if (remote->waiting) {
                    display_text_center(120, status_y, "PARTNER SLEEPING",
                                        DISPLAY_SKY, 1);
                }
            }
            if (game->phase == SURVIVOR_PHASE_INTERMISSION) {
                uint32_t remaining_ms =
                    game->phase_ms < SURVIVOR_INTERMISSION_MS
                        ? SURVIVOR_INTERMISSION_MS - game->phase_ms : 0;
                uint32_t remaining_seconds =
                    (remaining_ms + 999u) / 1000u;
                bool urgent = remaining_seconds <= 1u;
                uint16_t panel_color =
                    urgent && (now_ms / 140u) % 2u == 0u
                        ? DISPLAY_CORAL : DISPLAY_MINT;
                display_fill_rect(42, 76, 156, 64, DISPLAY_NAVY);
                display_rect(44, 78, 152, 60, panel_color);
                display_text_center(120, 88, "NEXT WAVE",
                                    DISPLAY_YELLOW, 2);
                if (remaining_seconds > 0) {
                    snprintf(line, sizeof(line), "IN %u SECONDS",
                             (unsigned)remaining_seconds);
                } else {
                    snprintf(line, sizeof(line), "ARRIVING");
                }
                display_text_center(120, 115, line, DISPLAY_WHITE, 1);
            }
        }
    }
    if (game->complete) {
        display_fill_rect(20, 60, 200, 112, DISPLAY_NAVY);
        display_rect(22, 62, 196, 108,
                     game->victory ? DISPLAY_GREEN : DISPLAY_CORAL);
        display_text_center(120, 74,
                            game->victory ? "VICTORY" : "DEFEAT",
                            game->victory ? DISPLAY_YELLOW : DISPLAY_CORAL,
                            2);
        display_text_center(120, 101,
                            game->victory ? "HORDE CLEARED"
                                          : "DEFENSE BROKEN",
                            DISPLAY_WHITE, 1);
        snprintf(line, sizeof(line), "SCORE %lu  KILLS %lu",
                 (unsigned long)game->score,
                 (unsigned long)game->kills);
        display_text_center(120, 120, line, DISPLAY_WHITE, 1);
#if APP_COMPACT_INPUT
        const char *complete_hint =
            game->player_count > 1 ? "HOLD OK EXIT" :
                                     "A RESTART HOLD OK";
#else
        const char *complete_hint =
            game->player_count > 1 ? "B / MENU EXIT" :
                                     "A RESTART  B EXIT";
#endif
        display_text_center(120, 140, complete_hint, DISPLAY_MINT, 1);
    }
}

game_result_t survivor_game_result(const survivor_game_t *game)
{
    game_result_t result = {0};
    if (game == NULL) {
        return result;
    }
    result.score = (int)(game->score / 10u);
    result.coins = (int)(game->score / 1200u);
    result.happiness = game->victory ? 150 : 45;
    result.energy = -100;
    result.strength = game->victory ? 40 : 15;
    result.victory = game->victory;
    return result;
}
