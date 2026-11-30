#include "game_rpg.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "audio.h"
#include "battle_ai.h"
#include "display.h"
#include "esp_random.h"
#include "i18n.h"
#include "pet_audio.h"
#include "rpg_actor.h"
#include "rpg_combat.h"
#include "sprites.h"

#define RPG_TILE_SIZE 24
#define RPG_PLAYER_SPEED 72.0f
#define RPG_INTERACT_DISTANCE 30
#define RPG_HEADER_HEIGHT 28
#define RPG_ACTION_MAX 1000
#define RPG_SKILL_COUNT 3
#define RPG_SKILL_EXP_MAX 30
#define RPG_SKILL_EXP_GAIN 6
#define RPG_FX_ATTACK_MS 460
#define RPG_FX_SKILL_MS 680
#define RPG_FX_HEAL_MS 620
#define RPG_FX_GUARD_MS 480
#define RPG_FX_ENEMY_MS 430
#define RPG_FX_RESULT_MS 1800

typedef enum {
    RPG_SKILL_WIND = 0,
    RPG_SKILL_ICE,
    RPG_SKILL_THUNDER,
} rpg_skill_t;

typedef enum {
    RPG_INTERACT_NONE = 0,
    RPG_INTERACT_CAMP,
    RPG_INTERACT_CHEST,
    RPG_INTERACT_RESOURCE,
    RPG_INTERACT_BOSS,
} rpg_interact_kind_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    rpg_interact_kind_t kind;
    uint8_t index;
} rpg_interaction_t;

static const char *rpg_text(const char *zh, const char *en)
{
    return i18n_language() == APP_LANGUAGE_ZH ? zh : en;
}

static uint32_t rpg_hash(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16);
}

static uint8_t skill_exp_get(const pet_rpg_state_t *save, uint8_t skill)
{
    return skill < RPG_SKILL_COUNT
               ? (uint8_t)((save->skill_progress >> (skill * 5u)) & 0x1Fu)
               : 0;
}

static void skill_exp_set(pet_rpg_state_t *save, uint8_t skill, uint8_t value)
{
    if (skill >= RPG_SKILL_COUNT) {
        return;
    }
    uint16_t shift = (uint16_t)(skill * 5u);
    uint16_t mask = (uint16_t)(0x1Fu << shift);
    save->skill_progress =
        (uint16_t)((save->skill_progress & (uint16_t)~mask) |
                   ((value > RPG_SKILL_EXP_MAX ? RPG_SKILL_EXP_MAX : value)
                    << shift));
}

static uint8_t skill_level(const pet_rpg_state_t *save, uint8_t skill)
{
    if (skill >= RPG_SKILL_COUNT) {
        return 1;
    }
    uint8_t level = save->skill_levels[skill];
    return level < 1 ? 1 : level > 5 ? 5 : level;
}

static bool add_skill_exp(pet_rpg_state_t *save, uint8_t skill, uint8_t amount)
{
    uint8_t level = skill_level(save, skill);
    if (level >= 5) {
        skill_exp_set(save, skill, RPG_SKILL_EXP_MAX);
        return false;
    }
    uint16_t progress = (uint16_t)(skill_exp_get(save, skill) + amount);
    if (progress < RPG_SKILL_EXP_MAX) {
        skill_exp_set(save, skill, (uint8_t)progress);
        return false;
    }
    save->skill_levels[skill] = (uint8_t)(level + 1u);
    skill_exp_set(save, skill, 0);
    return true;
}

static uint16_t map_width(uint8_t map)
{
    return (uint16_t)(1280u + map * 140u);
}

static uint16_t map_height(uint8_t map)
{
    return (uint16_t)(640u + map * 25u);
}

static int path_y(uint8_t map, uint16_t x)
{
    return (int)(map_height(map) / 2u) +
           (int)(sinf((float)x * 0.012f + map * 1.3f) * 62.0f) +
           (int)(sinf((float)x * 0.031f) * 18.0f);
}

static const char *map_name(uint8_t map)
{
    static const char *const zh[RPG_MAP_COUNT] = {
        "雾隐长林", "幽晶洞窟", "云海古道",
        "熔火山脊", "星陨荒漠", "深渊遗迹",
        "苍苔沼泽", "雷鸣高原", "霜月雪岭",
        "珊瑚浅湾", "荆棘王庭", "机巧遗城",
        "风铃花海", "黄昏墓园", "天空鲸港",
        "终焉星门",
    };
    static const char *const en[RPG_MAP_COUNT] = {
        "MISTWOOD", "CRYSTAL CAVE", "CLOUD ROAD",
        "EMBER RIDGE", "STARFALL DESERT", "ABYSSAL RUINS",
        "MOSS MARSH", "THUNDER PLATEAU", "FROSTMOON PEAKS",
        "CORAL BAY", "THORN COURT", "MACHINE RUINS",
        "BELLFLOWER SEA", "TWILIGHT GRAVE", "SKYWHALE PORT",
        "FINAL STAR GATE",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[map < RPG_MAP_COUNT ? map : 0]
               : en[map < RPG_MAP_COUNT ? map : 0];
}

static const char *map_summary(uint8_t map)
{
    static const char *const zh[RPG_MAP_COUNT] = {
        "翠林与狼群出没\n清理营地解除封印",
        "失控晶脉深埋地下\n沿湖寻找守门者",
        "风暴汇聚云上古道\n穿越漂浮遗迹",
        "熔岩奔流火山山脊\n终止炎狱仪式",
        "星陨荒漠掩埋旧国\n寻找沙海王座",
        "潮汐侵蚀深海遗迹\n封印深渊海皇",
        "毒雾弥漫苍苔沼泽\n追踪九头蛇巢穴",
        "雷暴永不停歇高原\n登上石柱祭坛",
        "月光冻结霜雪山岭\n跟随白鹿足迹",
        "歌声回荡珊瑚浅湾\n寻找海底歌姬",
        "荆棘包围古老王庭\n斩开藤墙见女王",
        "齿轮运转机巧遗城\n关闭失控核心",
        "风铃花海覆盖秘境\n跟随蝶群寻后",
        "黄昏永驻静默墓园\n点燃石碑引魂",
        "云鲸停泊天空港口\n登船追击舰长",
        "群星尽头的终焉门\n直面最后守望",
    };
    static const char *const en[RPG_MAP_COUNT] = {
        "Ancient wolf forest\nClear camps, break the seal",
        "Crystal veins unstable\nFind the underground keeper",
        "Storm over cloud road\nCross the floating ruins",
        "Lava rivers cross the ridge\nEnd the cinder ritual",
        "A starfall desert\nFind the buried throne",
        "Tides haunt the ruins\nSeal the abyssal king",
        "Poison mist covers the marsh\nFind the hydra lair",
        "Lightning rules the plateau\nClimb the storm pillars",
        "Moonlight freezes the peaks\nTrack the white stag",
        "Song echoes through coral\nReach the sunken stage",
        "Thorns guard the old court\nEnter the queen's maze",
        "Ancient gears still turn\nStop the iron warden",
        "Flowers ring in the wind\nWake the blossom queen",
        "Dusk lasts forever here\nOpen the silent crypt",
        "Skywhales dock above clouds\nBoard the final harbor",
        "Stars end at the gate\nFace the last watcher",
    };
    uint8_t index = map < RPG_MAP_COUNT ? map : 0;
    return rpg_text(zh[index], en[index]);
}

static const char *boss_name(uint8_t map)
{
    static const char *const zh[RPG_MAP_COUNT] = {
        "蚀月狼王", "镜晶龙", "风暴天将",
        "炎狱麒麟", "沙海蝎皇", "深渊海皇",
        "泥沼九头蛇", "雷霆巨像", "霜月白鹿",
        "珊瑚歌姬", "荆棘女王", "机巧战神",
        "花海蝶后", "黄昏死神", "天鲸舰长",
        "星门守望者",
    };
    static const char *const en[RPG_MAP_COUNT] = {
        "MOON WOLF", "MIRROR WYRM", "STORM GENERAL",
        "CINDER QILIN", "DUNE EMPEROR", "ABYSSAL KING",
        "MARSH HYDRA", "THUNDER COLOSSUS", "FROSTMOON STAG",
        "CORAL SIREN", "THORN QUEEN", "IRON WARLORD",
        "BLOSSOM QUEEN", "TWILIGHT REAPER", "SKYWHALE CAPTAIN",
        "STAR GATEKEEPER",
    };
    return i18n_language() == APP_LANGUAGE_ZH
               ? zh[map < RPG_MAP_COUNT ? map : 0]
               : en[map < RPG_MAP_COUNT ? map : 0];
}

static const char *map_intro(uint8_t map)
{
    static const char *const zh[RPG_MAP_COUNT] = {
        "长林深处传来狼嚎。\n先清理营地，再前往东侧封印。",
        "洞窟里的晶脉正在失控。\n沿地下湖寻找守门者。",
        "云海尽头风暴汇聚。\n穿过古迹，阻止天将苏醒。",
        "熔岩照亮了古老山脊。\n击破营地，终止炎狱仪式。",
        "星陨荒漠掩埋了旧文明。\n循着残骸寻找沙海王座。",
        "深海遗迹传来潮汐低语。\n穿过沉没回廊，封印海皇。",
        "毒雾吞没了苍苔沼泽。\n沿枯木栈道追踪九头蛇。",
        "雷暴击打着高原石柱。\n登上祭坛唤醒巨像。",
        "霜月照亮的雪岭没有归路。\n跟随鹿迹穿过冰谷。",
        "珊瑚浅湾回荡着歌声。\n循声寻找海底歌姬。",
        "荆棘封住了古老王庭。\n斩开藤墙，面见女王。",
        "机巧遗城仍在自行运转。\n关闭核心，阻止战神。",
        "风铃花海在夜里齐鸣。\n跟随蝶群寻找蝶后。",
        "黄昏永远停在墓园上空。\n点燃石碑引出死神。",
        "云鲸停泊在最后的港口。\n登船追击天鲸舰长。",
        "群星在终焉之门熄灭。\n完成远征，直面守望者。",
    };
    static const char *const en[RPG_MAP_COUNT] = {
        "A wolf howls beyond the woods.\nClear camps before the seal.",
        "The crystal veins are unstable.\nSearch along the underground lake.",
        "A storm gathers above the clouds.\nCross the ruins to stop it.",
        "Lava lights the ancient ridge.\nBreak the cinder ritual.",
        "A starfall buries an old empire.\nFind the desert throne.",
        "Tides whisper through sunken halls.\nSeal the abyssal king.",
        "Poison mist covers the marsh.\nTrack the hydra along deadwood.",
        "Lightning strikes the plateau.\nClimb the altar and wake the giant.",
        "Frostmoon snow has no way home.\nFollow the stag through ice.",
        "A song echoes through Coral Bay.\nFind the siren beneath the stage.",
        "Thorns seal the ancient court.\nCut through and face the queen.",
        "The machine city still turns.\nStop its core and the warlord.",
        "Bellflowers ring in the night.\nFollow the butterflies to their queen.",
        "Dusk never leaves the graveyard.\nLight the stones and call death.",
        "Skywhales dock at the last harbor.\nBoard the flagship and pursue.",
        "The stars die at the final gate.\nFinish the expedition and face its keeper.",
    };
    uint8_t index = map < RPG_MAP_COUNT ? map : 0;
    return rpg_text(zh[index], en[index]);
}

static const char *enemy_name(uint8_t kind)
{
    static const char *const zh[32] = {
        "雾团", "竹刺虫", "晶甲兽", "幽光蝠", "风灵", "雷羽",
        "火岩兽", "烬爪兽", "沙甲虫", "沙魂", "潮汐兽", "深渊眼",
        "沼泽蛙", "泥甲蟹", "雷角兽", "电羽",
        "雪原狼", "冰晶灵", "珊瑚蟹", "潮歌鱼",
        "棘刺兽", "藤蔓妖", "齿轮虫", "铁卫士",
        "花蜜虫", "风铃蝶", "幽魂犬", "墓火",
        "云鲸幼崽", "天帆鸟", "星屑兽", "虚空眼",
    };
    static const char *const en[32] = {
        "MISTLING", "THORNBUG", "CRYSTAL BEAST", "GLOW BAT",
        "WIND SPIRIT", "THUNDER BIRD",
        "MAGMA BEAST", "CINDER CLAW", "DUNE BUG", "SAND WRAITH",
        "TIDE BEAST", "ABYSS EYE",
        "MARSH TOAD", "MUD CRAB", "STORM HORN", "VOLT WING",
        "SNOW WOLF", "ICE WISP", "CORAL CRAB", "SONG FISH",
        "THORN BEAST", "VINE WRAITH", "GEAR BUG", "IRON GUARD",
        "NECTAR BUG", "BELLFLY", "PHANTOM HOUND", "GRAVE FLAME",
        "SKYWHALE CALF", "SKYSAIL BIRD", "STARLING", "VOID EYE",
    };
    uint8_t index = kind < 32 ? kind : 0;
    return i18n_language() == APP_LANGUAGE_ZH ? zh[index] : en[index];
}

static const char *skill_name(uint8_t skill)
{
    static const char *const zh[RPG_SKILL_COUNT] = {
        "风刃诀", "冰心诀", "雷动诀",
    };
    static const char *const en[RPG_SKILL_COUNT] = {
        "WIND BLADE", "FROST HEART", "THUNDER ART",
    };
    uint8_t index = skill < RPG_SKILL_COUNT ? skill : 0;
    return rpg_text(zh[index], en[index]);
}

static const char *skill_description(uint8_t skill)
{
    static const char *const zh[RPG_SKILL_COUNT] = {
        "多段风刃伤害\n等级越高段数越多",
        "回复生命\n低生命额外回复灵力",
        "高额雷击伤害\n削减敌方行动进度",
    };
    static const char *const en[RPG_SKILL_COUNT] = {
        "Multi-hit wind damage\nMore hits each level",
        "Restore HP\nExtra mana at low health",
        "Heavy thunder damage\nDelays enemy action",
    };
    uint8_t index = skill < RPG_SKILL_COUNT ? skill : 0;
    return rpg_text(zh[index], en[index]);
}

static uint8_t skill_mana_cost(uint8_t skill)
{
    static const uint8_t costs[RPG_SKILL_COUNT] = {16, 24, 32};
    return costs[skill < RPG_SKILL_COUNT ? skill : 0];
}

static void camp_position(const rpg_game_t *game, uint8_t index,
                          uint16_t *x, uint16_t *y)
{
    uint16_t width = map_width(game->save->current_map);
    uint16_t span = (uint16_t)((width - 420u) / (RPG_CAMP_COUNT - 1u));
    uint32_t seed = game->save->expedition_seed + game->save->current_map * 97u +
                    index * 0x45D9F3Bu;
    uint16_t px = (uint16_t)(170u + index * span + rpg_hash(seed) % 70u);
    int route = path_y(game->save->current_map, px);
    int offset = (int)(rpg_hash(seed + 17u) % 121u) - 60;
    int py = route + offset;
    if (py < 55) {
        py = 55;
    } else if (py > map_height(game->save->current_map) - 40) {
        py = map_height(game->save->current_map) - 40;
    }
    *x = px;
    *y = (uint16_t)py;
}

static void chest_position(const rpg_game_t *game, uint8_t index,
                           uint16_t *x, uint16_t *y)
{
    uint16_t width = map_width(game->save->current_map);
    uint32_t seed = game->save->expedition_seed ^ (0xC0FFEEu + index * 7919u);
    uint16_t px = (uint16_t)(240u + (uint32_t)index * (width - 520u) /
                                    (RPG_CHEST_COUNT - 1u) +
                             rpg_hash(seed) % 90u);
    int py = path_y(game->save->current_map, px) +
             ((index & 1u) ? 78 : -78) +
             (int)(rpg_hash(seed + 7u) % 31u) - 15;
    if (py < 50) {
        py = 50;
    } else if (py > map_height(game->save->current_map) - 35) {
        py = map_height(game->save->current_map) - 35;
    }
    *x = px;
    *y = (uint16_t)py;
}

static void resource_position(const rpg_game_t *game, uint8_t index,
                              uint16_t *x, uint16_t *y)
{
    uint16_t width = map_width(game->save->current_map);
    uint32_t seed = game->save->expedition_seed + 0xA53C9E1u +
                    index * 0x9E3779B9u;
    uint16_t px = (uint16_t)(120u + (uint32_t)index * (width - 280u) /
                                    (RPG_RESOURCE_COUNT - 1u) +
                             rpg_hash(seed) % 70u);
    int py = path_y(game->save->current_map, px) +
             ((index % 3u) - 1u) * 44 +
             (int)(rpg_hash(seed + 3u) % 25u) - 12;
    if (py < 45) {
        py = 45;
    } else if (py > map_height(game->save->current_map) - 30) {
        py = map_height(game->save->current_map) - 30;
    }
    *x = px;
    *y = (uint16_t)py;
}

static void boss_position(const rpg_game_t *game, uint16_t *x, uint16_t *y)
{
    uint16_t px = (uint16_t)(map_width(game->save->current_map) - 72u);
    *x = px;
    *y = (uint16_t)path_y(game->save->current_map, px);
}

static uint8_t cleared_camp_count(const pet_rpg_state_t *save)
{
    return (uint8_t)__builtin_popcount(save->camp_mask);
}

static void set_message(rpg_game_t *game, uint8_t phase,
                        const char *zh, const char *en)
{
    snprintf(game->message, sizeof(game->message), "%s", rpg_text(zh, en));
    game->phase = phase;
}

static void start_expedition(rpg_game_t *game, uint32_t seed)
{
    pet_rpg_state_t *save = game->save;
    if (!save->run_active) {
        save->current_map =
            game->map_select_index < RPG_MAP_COUNT
                ? game->map_select_index : 0;
        rpg_unlock_map(save, save->current_map);
        save->expedition_seed = seed == 0 ? esp_random() : seed;
        save->camp_mask = 0;
        save->chest_mask = 0;
        save->resource_mask = 0;
        game->world_move_remainder_x = 0.0f;
        game->world_move_remainder_y = 0.0f;
        save->player_x = 64;
        save->player_y = (uint16_t)path_y(save->current_map, save->player_x);
        save->run_active = 1;
        game->intro_pending = 1;
    }
    game->rng = save->expedition_seed ^ 0x91E10DA5u;
    game->player_max_hp = rpg_combat_player_max_hp(game->pet);
    game->player_max_mana = rpg_combat_player_max_mana(game->pet);
    game->player_hp = game->player_max_hp;
    game->player_mana = game->player_max_mana;
    game->phase = RPG_PHASE_WORLD;
    if (game->intro_pending) {
        snprintf(game->message, sizeof(game->message), "%s",
                 map_intro(save->current_map));
        game->phase = RPG_PHASE_MESSAGE;
        game->intro_pending = 0;
    }
}

void rpg_game_start(rpg_game_t *game, pet_rpg_state_t *save, pet_state_t *pet,
                    weapon_state_t *weapon, uint32_t seed)
{
    if (game == NULL || save == NULL || pet == NULL) {
        return;
    }
    *game = (rpg_game_t){
        .save = save,
        .pet = pet,
        .weapon = weapon,
        .rng = seed ^ 0xA511E9B3u,
        .world_facing_x = 1,
        .map_select_index = save->current_map < RPG_MAP_COUNT
                                ? save->current_map : 0,
    };
    game->phase = RPG_PHASE_MAP_SELECT;
}

static void camera_for_game(const rpg_game_t *game, int *camera_x, int *camera_y)
{
    int width = map_width(game->save->current_map);
    int height = map_height(game->save->current_map);
    int cx = (int)game->save->player_x - DISPLAY_WIDTH / 2;
    int cy = (int)game->save->player_y - DISPLAY_HEIGHT / 2;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx > width - DISPLAY_WIDTH) cx = width - DISPLAY_WIDTH;
    if (cy > height - DISPLAY_HEIGHT) cy = height - DISPLAY_HEIGHT;
    *camera_x = cx;
    *camera_y = cy;
}

static rpg_interaction_t nearest_interaction(const rpg_game_t *game)
{
    rpg_interaction_t result = {0};
    int best = RPG_INTERACT_DISTANCE + 1;
    uint16_t x;
    uint16_t y;
    for (uint8_t i = 0; i < RPG_CAMP_COUNT; ++i) {
        if (game->save->camp_mask & (1u << i)) {
            continue;
        }
        camp_position(game, i, &x, &y);
        int dx = (int)game->save->player_x - x;
        int dy = (int)game->save->player_y - y;
        int distance = (int)sqrtf((float)(dx * dx + dy * dy));
        if (distance < best) {
            best = distance;
            result = (rpg_interaction_t){
                .x = x, .y = y, .kind = RPG_INTERACT_CAMP, .index = i,
            };
        }
    }
    for (uint8_t i = 0; i < RPG_CHEST_COUNT; ++i) {
        if (game->save->chest_mask & (1u << i)) {
            continue;
        }
        chest_position(game, i, &x, &y);
        int dx = (int)game->save->player_x - x;
        int dy = (int)game->save->player_y - y;
        int distance = (int)sqrtf((float)(dx * dx + dy * dy));
        if (distance < best) {
            best = distance;
            result = (rpg_interaction_t){
                .x = x, .y = y, .kind = RPG_INTERACT_CHEST, .index = i,
            };
        }
    }
    for (uint8_t i = 0; i < RPG_RESOURCE_COUNT; ++i) {
        if (game->save->resource_mask & (1u << i)) {
            continue;
        }
        resource_position(game, i, &x, &y);
        int dx = (int)game->save->player_x - x;
        int dy = (int)game->save->player_y - y;
        int distance = (int)sqrtf((float)(dx * dx + dy * dy));
        if (distance < best) {
            best = distance;
            result = (rpg_interaction_t){
                .x = x, .y = y, .kind = RPG_INTERACT_RESOURCE, .index = i,
            };
        }
    }
    boss_position(game, &x, &y);
    int dx = (int)game->save->player_x - x;
    int dy = (int)game->save->player_y - y;
    int distance = (int)sqrtf((float)(dx * dx + dy * dy));
    if (distance < best) {
        result = (rpg_interaction_t){
            .x = x, .y = y, .kind = RPG_INTERACT_BOSS, .index = 0,
        };
    }
    return result;
}

static audio_bgm_t battle_music(uint8_t map, bool boss)
{
    if (boss) {
        return AUDIO_BGM_RPG_BOSS;
    }
    static const audio_bgm_t tracks[RPG_MAP_COUNT] = {
        AUDIO_BGM_RPG_MISTWOOD, AUDIO_BGM_RPG_CRYSTAL,
        AUDIO_BGM_RPG_CLOUD, AUDIO_BGM_RPG_EMBER,
        AUDIO_BGM_RPG_DESERT, AUDIO_BGM_RPG_ABYSS,
        AUDIO_BGM_RPG_MISTWOOD, AUDIO_BGM_RPG_CLOUD,
        AUDIO_BGM_RPG_CRYSTAL, AUDIO_BGM_RPG_ABYSS,
        AUDIO_BGM_RPG_MISTWOOD, AUDIO_BGM_RPG_CRYSTAL,
        AUDIO_BGM_RPG_CLOUD, AUDIO_BGM_RPG_ABYSS,
        AUDIO_BGM_RPG_CLOUD, AUDIO_BGM_RPG_ABYSS,
    };
    return tracks[map < RPG_MAP_COUNT ? map : 0];
}

static void start_battle(rpg_game_t *game, uint8_t camp_index, bool boss)
{
    game->battle_target = camp_index;
    game->battle_is_boss = boss;
    game->battle_victory = 0;
    game->battle_escape = 0;
    game->battle_guarding = 0;
    game->enemy_pending_attack = 0;
    game->boss_phase = 1;
    game->boss_charge = 0;
    game->command_index = 0;
    game->skill_index = 0;
    game->turn = 0;
    game->player_hp = game->player_max_hp;
    game->player_mana = game->player_max_mana;
    uint8_t cleared_camps = boss ? 0 : cleared_camp_count(game->save);
    game->enemy_max_hp =
        rpg_combat_enemy_max_hp(game->save->current_map,
                                game->pet->stage, boss, cleared_camps);
    game->enemy_hp = game->enemy_max_hp;
    game->enemy_attack =
        rpg_combat_enemy_attack(game->save->current_map,
                                game->pet->stage, boss, cleared_camps);
    game->enemy_defense =
        rpg_combat_enemy_defense(game->save->current_map, boss,
                                 cleared_camps);
    game->player_atb = (uint16_t)(260u + game->pet->stage * 45u);
    game->enemy_atb = 0;
    game->player_atb_remainder = 0;
    game->enemy_atb_remainder = 0;
    game->player_atb_rate = rpg_combat_player_atb_rate(game->pet);
    game->enemy_atb_rate =
        rpg_combat_enemy_atb_rate(game->save->current_map, boss);
    game->battle_wait_ms = 600;
    game->battle_fx = RPG_BATTLE_FX_START;
    game->battle_fx_ms = 600;
    game->battle_fx_value = 0;
    snprintf(game->message, sizeof(game->message), "%s",
             boss ? boss_name(game->save->current_map) :
                    enemy_name((uint8_t)(game->save->current_map * 2u +
                                         (camp_index & 1u))));
    game->phase = RPG_PHASE_BATTLE;
    audio_play(AUDIO_FX_BATTLE_START);
    audio_set_bgm(battle_music(game->save->current_map, boss));
}

static void collect_interaction(rpg_game_t *game,
                                const rpg_interaction_t *interaction)
{
    pet_rpg_state_t *save = game->save;
    if (interaction->kind == RPG_INTERACT_CAMP) {
        start_battle(game, interaction->index, false);
        return;
    }
    if (interaction->kind == RPG_INTERACT_RESOURCE) {
        save->resource_mask |= (uint8_t)(1u << interaction->index);
        if ((interaction->index & 3u) == 3u) {
            save->crystals = (uint16_t)(save->crystals + 1u);
            set_message(game, RPG_PHASE_MESSAGE, "获得月光晶 x1", "Moon crystal +1");
        } else {
            save->herbs = (uint16_t)(save->herbs + 1u);
            save->potions = (uint16_t)(save->potions + 1u);
            set_message(game, RPG_PHASE_MESSAGE, "获得灵草 x1", "Spirit herb +1");
        }
        return;
    }
    if (interaction->kind == RPG_INTERACT_CHEST) {
        save->chest_mask |= (uint8_t)(1u << interaction->index);
        save->potions = (uint16_t)(save->potions + 2u);
        if (interaction->index == 0) {
            save->armor_mask |= 0x02u;
            save->equipped_armor = 1;
            set_message(game, RPG_PHASE_MESSAGE,
                        "宝箱：旅者护甲与回春露", "Chest: Traveler armor + potions");
        } else if (interaction->index == 1) {
            save->charm_mask |= 0x02u;
            save->equipped_charm = 1;
            set_message(game, RPG_PHASE_MESSAGE,
                        "宝箱：寻宝铃与回春露", "Chest: Treasure bell + potions");
        } else if (interaction->index == 2) {
            save->ethers = (uint16_t)(save->ethers + 2u);
            set_message(game, RPG_PHASE_MESSAGE,
                        "宝箱：灵息散 x2", "Chest: Spirit tonic x2");
        } else {
            uint8_t skill = (uint8_t)(save->current_map % RPG_SKILL_COUNT);
            bool leveled =
                add_skill_exp(save, skill, 20);
            snprintf(game->message, sizeof(game->message),
                     leveled ? rpg_text("古卷：%s升至 Lv%u",
                                        "Scroll: %s reached Lv%u")
                             : rpg_text("古卷：%s熟练度 +20",
                                        "Scroll: %s mastery +20"),
                     skill_name(skill),
                     skill_level(save, skill));
            game->phase = RPG_PHASE_MESSAGE;
        }
        return;
    }
    if (interaction->kind == RPG_INTERACT_BOSS) {
        if (cleared_camp_count(save) < RPG_BOSS_CAMP_REQUIRED) {
            snprintf(game->message, sizeof(game->message),
                     rpg_text("封印未解除：\n先清理 %u 个怪物营地",
                              "Seal locked:\nclear %u monster camps"),
                     RPG_BOSS_CAMP_REQUIRED);
            game->phase = RPG_PHASE_MESSAGE;
            return;
        }
        start_battle(game, 0, true);
    }
}

static void cycle_equipment(uint8_t mask, uint8_t *equipped)
{
    for (uint8_t step = 1; step <= 3; ++step) {
        uint8_t candidate = (uint8_t)((*equipped + step) % 4u);
        if (candidate == 0 || (mask & (1u << candidate)) != 0) {
            *equipped = candidate;
            return;
        }
    }
}

static void handle_pack(rpg_game_t *game, input_key_t key)
{
    if (key == INPUT_KEY_UP) {
        game->pack_index = game->pack_index == 0 ? 4 : game->pack_index - 1;
    } else if (key == INPUT_KEY_DOWN) {
        game->pack_index = (uint8_t)((game->pack_index + 1u) % 5u);
    } else if (key == INPUT_KEY_B || key == INPUT_KEY_MENU) {
        game->phase = RPG_PHASE_WORLD;
    } else if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
        if (game->pack_index == 0 && game->save->potions > 0 &&
            game->pet->health < PET_STAT_MAX) {
            --game->save->potions;
            game->pet->health =
                game->pet->health > PET_STAT_MAX - 120u
                    ? PET_STAT_MAX : (uint16_t)(game->pet->health + 120u);
            set_message(game, RPG_PHASE_MESSAGE,
                        "使用回春露", "Used healing potion");
        } else if (game->pack_index == 1 && game->save->ethers > 0 &&
                   game->pet->energy < PET_STAT_MAX) {
            --game->save->ethers;
            game->pet->energy =
                game->pet->energy > PET_STAT_MAX - 160u
                    ? PET_STAT_MAX : (uint16_t)(game->pet->energy + 160u);
            set_message(game, RPG_PHASE_MESSAGE,
                        "使用灵息散", "Used spirit tonic");
        } else if (game->pack_index == 2) {
            cycle_equipment(game->save->armor_mask,
                            &game->save->equipped_armor);
        } else if (game->pack_index == 3) {
            cycle_equipment(game->save->charm_mask,
                            &game->save->equipped_charm);
        } else if (game->pack_index == 4) {
            game->exit_requested = 1;
        }
    }
}

static void begin_player_action(rpg_game_t *game, uint8_t effect,
                                uint32_t duration_ms, uint16_t value)
{
    game->player_atb = 0;
    game->player_atb_remainder = 0;
    game->battle_wait_ms = duration_ms;
    game->battle_fx = effect;
    game->battle_fx_ms = duration_ms;
    game->battle_fx_value = value;
}

static uint16_t consume_battle_hunger(rpg_game_t *game)
{
    uint16_t cost = game->battle_is_boss ? 28u : 12u;
    uint16_t consumed = game->pet->hunger < cost
                            ? game->pet->hunger : cost;
    game->pet->hunger = (uint16_t)(game->pet->hunger - consumed);
    return consumed;
}

static bool update_boss_phase(rpg_game_t *game)
{
    if (!game->battle_is_boss || game->enemy_hp == 0) {
        return false;
    }
    uint32_t scaled = (uint32_t)game->enemy_hp * 3u;
    uint8_t phase = scaled <= game->enemy_max_hp ? 3 :
                    scaled <= (uint32_t)game->enemy_max_hp * 2u ? 2 : 1;
    if (phase <= game->boss_phase) {
        return false;
    }
    game->enemy_defense =
        game->enemy_defense > UINT16_MAX - 2u
            ? UINT16_MAX : (uint16_t)(game->enemy_defense + 2u);
    if (phase >= 3) {
        uint32_t enraged_rate =
            (uint32_t)game->enemy_atb_rate * 120u / 100u;
        game->enemy_atb_rate =
            enraged_rate > UINT16_MAX
                ? UINT16_MAX : (uint16_t)enraged_rate;
    }
    game->boss_phase = phase;
    game->boss_charge = 0;
    game->enemy_atb = 0;
    game->enemy_atb_remainder = 0;
    return true;
}

static bool win_battle(rpg_game_t *game)
{
    if (game->enemy_hp != 0) {
        return false;
    }
    game->phase = RPG_PHASE_RESULT;
    game->battle_victory = 1;
    game->battle_fx = RPG_BATTLE_FX_VICTORY;
    game->battle_fx_ms = RPG_FX_RESULT_MS;
    game->battle_fx_value = 0;
    game->enemy_pending_attack = 0;
    uint16_t hunger_used = consume_battle_hunger(game);
    pet_game_reward_t reward = {
        .coins = (uint16_t)((game->battle_is_boss ? 25 : 4) +
                            (game->save->equipped_charm == 1 ? 1 : 0)),
        .happiness = game->battle_is_boss ? 80 : 12,
        .strength = game->battle_is_boss ? 28 : 6,
        .health = 8,
        .victory = true,
    };
    pet_apply_game_reward(game->pet, &reward);
    game->save->herbs = (uint16_t)(game->save->herbs + 1u);
    if (game->battle_is_boss) {
        rpg_mark_boss_cleared(game->save, game->save->current_map);
        game->save->armor_mask |= 0x0Eu;
        game->save->charm_mask |= 0x0Eu;
        add_skill_exp(game->save,
                      (uint8_t)(game->save->current_map % RPG_SKILL_COUNT),
                      20);
        if (game->save->current_map + 1u < RPG_MAP_COUNT) {
            rpg_unlock_map(game->save, game->save->current_map + 1u);
        }
        game->save->run_active = 0;
        snprintf(game->message, sizeof(game->message),
                 rpg_text("Boss 已被击败，饥饿 -%u\n新地区已解锁",
                          "Boss defeated, hunger -%u\nA new region is unlocked."),
                 hunger_used);
    } else {
        game->save->camp_mask |=
            (uint8_t)(1u << game->battle_target);
        snprintf(game->message, sizeof(game->message),
                 rpg_text("怪物营地已清理\n饥饿 -%u",
                          "Monster camp cleared\nHunger -%u"),
                 hunger_used);
    }
    audio_stop_bgm();
    audio_play(AUDIO_FX_WIN);
    pet_audio_play(PET_VOICE_HAPPY);
    return true;
}

static void damage_enemy(rpg_game_t *game, int damage)
{
    if (damage <= 0) {
        return;
    }
    game->enemy_hp =
        damage >= game->enemy_hp
            ? 0 : (uint16_t)(game->enemy_hp - (uint16_t)damage);
}

static void append_skill_levelup(rpg_game_t *game, uint8_t skill,
                                 bool leveled)
{
    if (!leveled) {
        size_t used = strlen(game->message);
        snprintf(game->message + used, sizeof(game->message) - used,
                 rpg_text(" 熟练+%u", " EXP+%u"), RPG_SKILL_EXP_GAIN);
        return;
    }
    snprintf(game->message, sizeof(game->message),
             rpg_text("%s升至 Lv%u！", "%s reached Lv%u!"),
             skill_name(skill), skill_level(game->save, skill));
}

static bool cast_player_skill(rpg_game_t *game)
{
    uint8_t skill = game->skill_index;
    if (skill >= RPG_SKILL_COUNT) {
        return false;
    }
    uint8_t cost = skill_mana_cost(skill);
    if (game->player_mana < cost) {
        snprintf(game->message, sizeof(game->message), "%s",
                 rpg_text("灵力不足，无法施放", "Not enough mana"));
        audio_play(AUDIO_FX_CANCEL);
        return false;
    }

    game->player_mana = (uint16_t)(game->player_mana - cost);
    uint8_t level = skill_level(game->save, skill);
    int damage = 0;
    uint16_t value = 0;
    uint8_t effect = RPG_BATTLE_FX_WIND;
    uint32_t duration_ms = RPG_FX_SKILL_MS;
    pet_weapon_t weapon =
        game->weapon != NULL ? (pet_weapon_t)game->weapon->equipped
                             : PET_WEAPON_NONE;

    if (skill == RPG_SKILL_WIND) {
        damage = rpg_combat_wind_damage(
            game->pet, weapon, level, game->save->equipped_charm == 2,
            game->enemy_defense);
        snprintf(game->message, sizeof(game->message),
                 rpg_text("风刃诀 Lv%u 造成 %d", "Wind Lv%u dealt %d"),
                 level, damage);
        value = (uint16_t)damage;
        effect = RPG_BATTLE_FX_WIND;
        audio_play(AUDIO_FX_SKILL);
    } else if (skill == RPG_SKILL_ICE) {
        int missing = game->player_max_hp - game->player_hp;
        int healed = 52 + level * 22;
        if (game->player_hp * 3u < game->player_max_hp) {
            healed += 24 + level * 6;
        }
        if (healed > missing) {
            healed = missing;
        }
        game->player_hp = (uint16_t)(game->player_hp + healed);
        uint16_t mana_gain = (uint16_t)(6 + level * 2);
        game->player_mana =
            game->player_mana > game->player_max_mana - mana_gain
                ? game->player_max_mana
                : (uint16_t)(game->player_mana + mana_gain);
        value = (uint16_t)healed;
        snprintf(game->message, sizeof(game->message),
                 rpg_text("冰心诀回复 %d 生命", "Frost healed %d HP"),
                 healed);
        effect = RPG_BATTLE_FX_ICE;
        duration_ms = RPG_FX_HEAL_MS;
        audio_play(AUDIO_FX_HEAL);
    } else {
        damage = rpg_combat_thunder_damage(
            game->pet, weapon, level, game->save->equipped_charm == 2,
            game->enemy_defense);
        uint16_t delay = (uint16_t)(80u + level * 35u);
        if (game->battle_is_boss) {
            delay /= 2u;
        }
        game->enemy_atb =
            game->enemy_atb > delay
                ? (uint16_t)(game->enemy_atb - delay) : 0;
        snprintf(game->message, sizeof(game->message),
                 rpg_text("雷动诀 Lv%u 造成 %d", "Thunder Lv%u dealt %d"),
                 level, damage);
        value = (uint16_t)damage;
        effect = RPG_BATTLE_FX_THUNDER;
        audio_play(AUDIO_FX_SKILL);
    }

    damage_enemy(game, damage);
    bool boss_phase_up = update_boss_phase(game);
    bool leveled =
        add_skill_exp(game->save, skill, RPG_SKILL_EXP_GAIN);
    append_skill_levelup(game, skill, leveled);
    if (boss_phase_up) {
        snprintf(game->message, sizeof(game->message),
                 rpg_text("Boss 进入第 %u 阶段！",
                          "Boss entered phase %u!"),
                 game->boss_phase);
    }
    begin_player_action(game, effect, duration_ms, value);
    game->phase = RPG_PHASE_BATTLE;
    win_battle(game);
    return true;
}

static bool use_battle_item(rpg_game_t *game)
{
    if (game->item_index == 2) {
        game->phase = RPG_PHASE_BATTLE;
        audio_play(AUDIO_FX_CANCEL);
        return false;
    }
    if (game->item_index == 0) {
        if (game->save->potions == 0 ||
            game->player_hp >= game->player_max_hp) {
            snprintf(game->message, sizeof(game->message), "%s",
                     rpg_text("无法使用回春露", "Cannot use potion"));
            audio_play(AUDIO_FX_CANCEL);
            return false;
        }
        --game->save->potions;
        uint16_t healed = game->player_hp > game->player_max_hp - 90u
                              ? (uint16_t)(game->player_max_hp -
                                           game->player_hp)
                              : 90u;
        game->player_hp = (uint16_t)(game->player_hp + healed);
        snprintf(game->message, sizeof(game->message), "%s %u",
                 rpg_text("回春露回复", "Potion healed"), healed);
        begin_player_action(game, RPG_BATTLE_FX_HEAL,
                            RPG_FX_HEAL_MS, healed);
        audio_play(AUDIO_FX_HEAL);
    } else {
        if (game->save->ethers == 0 ||
            game->player_mana >= game->player_max_mana) {
            snprintf(game->message, sizeof(game->message), "%s",
                     rpg_text("无法使用灵息散", "Cannot use tonic"));
            audio_play(AUDIO_FX_CANCEL);
            return false;
        }
        --game->save->ethers;
        uint16_t restored =
            game->player_mana > game->player_max_mana - 60u
                ? (uint16_t)(game->player_max_mana - game->player_mana)
                : 60u;
        game->player_mana = (uint16_t)(game->player_mana + restored);
        snprintf(game->message, sizeof(game->message), "%s %u",
                 rpg_text("灵息散回复灵力", "Tonic restored MP"),
                 restored);
        begin_player_action(game, RPG_BATTLE_FX_HEAL,
                            RPG_FX_HEAL_MS, restored);
        audio_play(AUDIO_FX_HEAL);
    }
    game->phase = RPG_PHASE_BATTLE;
    return true;
}

static void resolve_player_command(rpg_game_t *game)
{
    int damage = 0;
    if (game->command_index == RPG_COMMAND_ATTACK) {
        uint8_t equipped =
            game->weapon != NULL ? game->weapon->equipped : PET_WEAPON_NONE;
        pet_weapon_t broken_weapon = PET_WEAPON_NONE;
        if (equipped > PET_WEAPON_NONE) {
            broken_weapon = weapon_use_durability(game->weapon, 1);
        }
        damage = rpg_combat_basic_damage(
            game->pet, (pet_weapon_t)equipped, game->enemy_defense,
            (uint8_t)(rpg_hash(game->rng++) % 7u));
        if (broken_weapon == PET_WEAPON_ANCIENT_FANG) {
            snprintf(game->message, sizeof(game->message), "%s %d，%s",
                     rpg_text("攻击造成", "Attack dealt"), damage,
                     rpg_text("专属武器损坏", "special weapon broken"));
        } else {
            snprintf(game->message, sizeof(game->message), "%s %d",
                     rpg_text("攻击造成", "Attack dealt"), damage);
        }
        damage_enemy(game, damage);
        if (update_boss_phase(game)) {
            snprintf(game->message, sizeof(game->message),
                     rpg_text("攻击造成 %d\nBoss 进入第 %u 阶段！",
                              "Attack dealt %d\nBoss entered phase %u!"),
                     damage, game->boss_phase);
        }
        begin_player_action(game, RPG_BATTLE_FX_ATTACK,
                            RPG_FX_ATTACK_MS, (uint16_t)damage);
        audio_play(AUDIO_FX_HIT);
    } else if (game->command_index == RPG_COMMAND_ITEM) {
        if (game->save->potions == 0 ||
            game->player_hp >= game->player_max_hp) {
            snprintf(game->message, sizeof(game->message), "%s",
                     rpg_text("当前无法使用回春露",
                              "Cannot use potion now"));
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        --game->save->potions;
        uint16_t healed = game->player_hp > game->player_max_hp - 90u
                              ? (uint16_t)(game->player_max_hp -
                                           game->player_hp)
                              : 90u;
        game->player_hp = (uint16_t)(game->player_hp + healed);
        snprintf(game->message, sizeof(game->message), "%s %u",
                 rpg_text("回春露回复", "Potion healed"), healed);
        begin_player_action(game, RPG_BATTLE_FX_HEAL,
                            RPG_FX_HEAL_MS, healed);
        audio_play(AUDIO_FX_HEAL);
    } else if (game->command_index == RPG_COMMAND_GUARD) {
        game->battle_guarding = 1;
        uint16_t before = game->player_mana;
        game->player_mana =
            game->player_mana > game->player_max_mana - 12u
                ? game->player_max_mana : (uint16_t)(game->player_mana + 12u);
        snprintf(game->message, sizeof(game->message), "%s",
                 rpg_text("防御架势：下次受伤减半",
                          "Guarding: next hit halved"));
        begin_player_action(game, RPG_BATTLE_FX_GUARD,
                            RPG_FX_GUARD_MS,
                            (uint16_t)(game->player_mana - before));
        audio_play(AUDIO_FX_GUARD);
    } else {
        if (game->battle_is_boss) {
            snprintf(game->message, sizeof(game->message), "%s",
                     rpg_text("Boss 战无法逃跑", "Cannot escape a boss"));
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        if ((rpg_hash(game->rng++) % 100u) < 55u) {
            game->phase = RPG_PHASE_WORLD;
            game->battle_escape = 1;
            uint16_t hunger_used = game->pet->hunger < 6u
                                       ? game->pet->hunger : 6u;
            game->pet->hunger =
                (uint16_t)(game->pet->hunger - hunger_used);
            snprintf(game->message, sizeof(game->message),
                     rpg_text("成功脱离战斗，饥饿 -%u",
                              "Escaped battle, hunger -%u"),
                     hunger_used);
            audio_stop_bgm();
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        snprintf(game->message, sizeof(game->message), "%s",
                 rpg_text("逃跑失败", "Escape failed"));
        game->player_atb = 0;
        game->player_atb_remainder = 0;
        game->battle_wait_ms = RPG_FX_ATTACK_MS;
        audio_play(AUDIO_FX_CANCEL);
    }
    win_battle(game);
}

static void enemy_attack(rpg_game_t *game)
{
    ++game->turn;
    bool charged_attack = false;
    if (game->battle_is_boss) {
        if (game->boss_charge) {
            charged_attack = true;
            game->boss_charge = 0;
        } else {
            uint8_t interval = game->boss_phase >= 3 ? 2u :
                               game->boss_phase == 2 ? 3u : 4u;
            if (game->turn % interval == 0) {
                game->boss_charge = 1;
                game->enemy_atb = 0;
                game->enemy_atb_remainder = 0;
                game->battle_wait_ms = 620;
                game->battle_fx = RPG_BATTLE_FX_BOSS_CHARGE;
                game->battle_fx_ms = 620;
                snprintf(game->message, sizeof(game->message), "%s",
                         rpg_text("Boss 正在蓄力！\n防御或削减行动槽",
                                  "Boss is charging!\nGuard or delay it"));
                audio_play(AUDIO_FX_ALERT);
                return;
            }
        }
    }
    uint16_t damage = rpg_combat_enemy_damage(
        game->enemy_attack, game->battle_is_boss, game->boss_phase,
        charged_attack, game->save->equipped_armor,
        game->battle_guarding != 0);
    if (game->battle_guarding) {
        game->battle_guarding = 0;
    }
    game->enemy_atb = 0;
    game->enemy_atb_remainder = 0;
    game->battle_fx = RPG_BATTLE_FX_ENEMY_ATTACK;
    game->battle_fx_ms = RPG_FX_ENEMY_MS;
    game->battle_fx_value = damage;
    if (damage >= game->player_hp) {
        game->player_hp = 0;
        game->phase = RPG_PHASE_RESULT;
        game->battle_victory = 0;
        game->battle_fx = RPG_BATTLE_FX_DEFEAT;
        game->battle_fx_ms = RPG_FX_RESULT_MS;
        game->pet->health = game->pet->health > 120u
                                ? (uint16_t)(game->pet->health - 120u) : 1u;
        uint16_t retreat_cost =
            (uint16_t)((60u * GAME_SETTLEMENT_ENERGY_PERCENT + 50u) / 100u);
        game->pet->energy = game->pet->energy > retreat_cost
                                ? (uint16_t)(game->pet->energy - retreat_cost)
                                : 0u;
        snprintf(game->message, sizeof(game->message), "%s",
                 rpg_text("撤退回入口，\n休整后再来",
                          "Retreated.\nRest and try again."));
        game->save->player_x = 64;
        game->world_move_remainder_x = 0.0f;
        game->world_move_remainder_y = 0.0f;
        game->save->player_y =
            (uint16_t)path_y(game->save->current_map, game->save->player_x);
        uint16_t hunger_used = consume_battle_hunger(game);
        snprintf(game->message, sizeof(game->message),
                 rpg_text("撤退回入口，饥饿 -%u\n休整后再来",
                          "Retreated, hunger -%u\nRest and try again."),
                 hunger_used);
        audio_stop_bgm();
        audio_play(AUDIO_FX_LOSE);
        pet_audio_play(PET_VOICE_TIRED);
        return;
    }
    game->player_hp = (uint16_t)(game->player_hp - damage);
    if (game->save->equipped_charm == 3) {
        game->player_mana =
            game->player_mana > game->player_max_mana - 4u
                ? game->player_max_mana : (uint16_t)(game->player_mana + 4u);
    }
    game->battle_wait_ms = RPG_FX_ENEMY_MS;
    if (charged_attack) {
        snprintf(game->message, sizeof(game->message), "%s %u",
                 rpg_text("Boss 重击，损失", "Boss heavy hit for"),
                 damage);
    } else {
        snprintf(game->message, sizeof(game->message), "%s %u",
                 rpg_text("敌人反击，损失", "Enemy hit for"), damage);
    }
    audio_play(AUDIO_FX_HIT);
}

void rpg_game_update(rpg_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->exit_requested) {
        return;
    }
    game->anim_ms += elapsed_ms;
    if (game->battle_fx_ms > 0) {
        game->battle_fx_ms =
            game->battle_fx_ms > elapsed_ms
                ? game->battle_fx_ms - elapsed_ms : 0;
    }
    if (game->phase == RPG_PHASE_WORLD) {
        float dt = (float)elapsed_ms / 1000.0f;
        float dx = 0.0f;
        float dy = 0.0f;
        if (input_is_down(INPUT_KEY_LEFT)) dx -= RPG_PLAYER_SPEED * dt;
        if (input_is_down(INPUT_KEY_RIGHT)) dx += RPG_PLAYER_SPEED * dt;
        if (input_is_down(INPUT_KEY_UP)) dy -= RPG_PLAYER_SPEED * dt;
        if (input_is_down(INPUT_KEY_DOWN)) dy += RPG_PLAYER_SPEED * dt;
        uint16_t old_x = game->save->player_x;
        uint16_t old_y = game->save->player_y;
        game->world_move_remainder_x =
            dx == 0.0f ? 0.0f : game->world_move_remainder_x + dx;
        game->world_move_remainder_y =
            dy == 0.0f ? 0.0f : game->world_move_remainder_y + dy;
        float x_position =
            (float)old_x + game->world_move_remainder_x;
        float y_position =
            (float)old_y + game->world_move_remainder_y;
        int x = (int)x_position;
        int y = (int)y_position;
        game->world_move_remainder_x = x_position - (float)x;
        game->world_move_remainder_y = y_position - (float)y;
        int max_x = map_width(game->save->current_map) - 20;
        int max_y = map_height(game->save->current_map) - 20;
        int clamped_x = x < 20 ? 20 : x > max_x ? max_x : x;
        int clamped_y = y < 36 ? 36 : y > max_y ? max_y : y;
        if (clamped_x != x) {
            game->world_move_remainder_x = 0.0f;
        }
        if (clamped_y != y) {
            game->world_move_remainder_y = 0.0f;
        }
        game->save->player_x = (uint16_t)clamped_x;
        game->save->player_y = (uint16_t)clamped_y;
        bool moved = game->save->player_x != old_x ||
                     game->save->player_y != old_y;
        game->world_moving = moved ? 1u : 0u;
        if (moved) {
            game->world_facing_x = (int8_t)(dx > 0.0f ? 1 :
                                             dx < 0.0f ? -1 :
                                             game->world_facing_x);
            game->world_facing_y = (int8_t)(dy > 0.0f ? 1 :
                                             dy < 0.0f ? -1 : 0);
            uint32_t motion = game->world_motion_ms +
                              (elapsed_ms > 250u ? 250u : elapsed_ms);
            game->world_motion_ms = (uint16_t)motion;
        } else {
            game->world_motion_ms = 0;
        }
        return;
    }
    if (game->phase != RPG_PHASE_BATTLE) {
        return;
    }
    if (game->battle_wait_ms > 0) {
        if (game->battle_wait_ms > elapsed_ms) {
            game->battle_wait_ms -= elapsed_ms;
        } else {
            game->battle_wait_ms = 0;
            if (game->enemy_pending_attack) {
                game->enemy_pending_attack = 0;
                enemy_attack(game);
            }
        }
        return;
    }
    if (game->player_atb >= RPG_ACTION_MAX ||
        game->enemy_pending_attack) {
        return;
    }

    uint32_t player_scaled =
        (uint32_t)game->player_atb_rate * elapsed_ms +
        game->player_atb_remainder;
    uint32_t enemy_scaled =
        (uint32_t)game->enemy_atb_rate * elapsed_ms +
        game->enemy_atb_remainder;
    uint32_t player_gain = player_scaled / 1000u;
    uint32_t enemy_gain = enemy_scaled / 1000u;
    game->player_atb_remainder = (uint16_t)(player_scaled % 1000u);
    game->enemy_atb_remainder = (uint16_t)(enemy_scaled % 1000u);
    uint32_t player_next = game->player_atb + player_gain;
    uint32_t enemy_next = game->enemy_atb + enemy_gain;
    if (player_next >= RPG_ACTION_MAX && enemy_next >= RPG_ACTION_MAX) {
        if (game->player_atb >= game->enemy_atb) {
            game->player_atb = RPG_ACTION_MAX;
        } else {
            game->enemy_atb = RPG_ACTION_MAX;
            game->enemy_pending_attack = 1;
            game->battle_wait_ms = 420;
            snprintf(game->message, sizeof(game->message), "%s",
                     rpg_text("敌方正在蓄势", "Enemy is charging"));
        }
    } else if (player_next >= RPG_ACTION_MAX) {
        game->player_atb = RPG_ACTION_MAX;
    } else if (enemy_next >= RPG_ACTION_MAX) {
        game->enemy_atb = RPG_ACTION_MAX;
        game->enemy_pending_attack = 1;
        game->battle_wait_ms = 420;
        snprintf(game->message, sizeof(game->message), "%s",
                 rpg_text("敌方正在蓄势", "Enemy is charging"));
    } else {
        game->player_atb = (uint16_t)player_next;
        game->enemy_atb = (uint16_t)enemy_next;
    }
}

bool rpg_game_handle_key(rpg_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_MENU) {
        audio_stop_bgm();
        game->exit_requested = 1;
        return true;
    }
    if (game->phase == RPG_PHASE_MAP_SELECT) {
        if (key == INPUT_KEY_UP || key == INPUT_KEY_LEFT) {
            game->map_select_index =
                game->map_select_index == 0
                    ? RPG_MAP_COUNT - 1 : game->map_select_index - 1;
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_DOWN || key == INPUT_KEY_RIGHT) {
            game->map_select_index =
                (uint8_t)((game->map_select_index + 1u) % RPG_MAP_COUNT);
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_B) {
            game->exit_requested = 1;
            audio_play(AUDIO_FX_CANCEL);
        } else if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            uint8_t selected = game->map_select_index;
            if (!rpg_map_unlocked(game->save, selected)) {
                audio_play(AUDIO_FX_CANCEL);
                return true;
            }
            if (game->save->run_active &&
                selected == game->save->current_map) {
                game->intro_pending = 0;
                start_expedition(game, game->save->expedition_seed);
            } else {
                game->save->run_active = 0;
                game->save->current_map = selected;
                game->intro_pending = 1;
                start_expedition(game, esp_random());
            }
            audio_play(AUDIO_FX_CONFIRM);
        }
        return true;
    }
    if (game->phase == RPG_PHASE_MESSAGE) {
        if (key == INPUT_KEY_A || key == INPUT_KEY_START ||
            key == INPUT_KEY_B) {
            game->phase = RPG_PHASE_WORLD;
        }
        return true;
    }
    if (game->phase == RPG_PHASE_ITEMS) {
        if (key == INPUT_KEY_UP || key == INPUT_KEY_LEFT) {
            game->item_index =
                game->item_index == 0 ? 2 : game->item_index - 1;
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_DOWN || key == INPUT_KEY_RIGHT) {
            game->item_index = (uint8_t)((game->item_index + 1u) % 3u);
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_B) {
            game->phase = RPG_PHASE_BATTLE;
            audio_play(AUDIO_FX_CANCEL);
        } else if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            use_battle_item(game);
        }
        return true;
    }
    if (game->phase == RPG_PHASE_PACK) {
        handle_pack(game, key);
        return true;
    }
    if (game->phase == RPG_PHASE_RESULT) {
        if (key == INPUT_KEY_A || key == INPUT_KEY_START ||
            key == INPUT_KEY_B) {
            if (!game->battle_victory &&
                game->save->player_x == 64) {
                game->phase = RPG_PHASE_WORLD;
            } else if (game->battle_is_boss && game->battle_victory) {
                audio_stop_bgm();
                game->exit_requested = 1;
            } else {
                game->phase = RPG_PHASE_WORLD;
            }
        }
        return true;
    }
    if (game->phase == RPG_PHASE_SKILLS) {
        if (key == INPUT_KEY_UP || key == INPUT_KEY_LEFT) {
            game->skill_index =
                game->skill_index == 0
                    ? RPG_SKILL_COUNT - 1 : game->skill_index - 1;
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_DOWN || key == INPUT_KEY_RIGHT) {
            game->skill_index =
                (uint8_t)((game->skill_index + 1u) % RPG_SKILL_COUNT);
            audio_play(AUDIO_FX_CLICK);
        } else if (key == INPUT_KEY_B) {
            game->phase = RPG_PHASE_BATTLE;
            audio_play(AUDIO_FX_CANCEL);
        } else if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            cast_player_skill(game);
        }
        return true;
    }
    if (game->phase == RPG_PHASE_BATTLE) {
        if (game->battle_wait_ms > 0 ||
            game->player_atb < RPG_ACTION_MAX) {
            return true;
        }
        if (key == INPUT_KEY_UP) {
            game->command_index =
                game->command_index == 0
                    ? RPG_COMMAND_COUNT - 1 : game->command_index - 1;
            audio_play(AUDIO_FX_CLICK);
            return true;
        }
        if (key == INPUT_KEY_DOWN) {
            game->command_index =
                (uint8_t)((game->command_index + 1u) % RPG_COMMAND_COUNT);
            audio_play(AUDIO_FX_CLICK);
            return true;
        }
        if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
            if (game->command_index == RPG_COMMAND_SKILL) {
                game->skill_index = 0;
                game->message[0] = '\0';
                game->phase = RPG_PHASE_SKILLS;
                audio_play(AUDIO_FX_CONFIRM);
            } else if (game->command_index == RPG_COMMAND_ITEM) {
                game->item_index = 0;
                game->message[0] = '\0';
                game->phase = RPG_PHASE_ITEMS;
                audio_play(AUDIO_FX_CONFIRM);
            } else {
                resolve_player_command(game);
            }
            return true;
        }
        return false;
    }
    if (key == INPUT_KEY_B) {
        game->phase = RPG_PHASE_PACK;
        game->pack_index = 0;
        return true;
    }
    if (key == INPUT_KEY_A || key == INPUT_KEY_START) {
        rpg_interaction_t interaction = nearest_interaction(game);
        if (interaction.kind != RPG_INTERACT_NONE) {
            collect_interaction(game, &interaction);
        }
        return true;
    }
    return key == INPUT_KEY_LEFT || key == INPUT_KEY_RIGHT ||
           key == INPUT_KEY_UP || key == INPUT_KEY_DOWN;
}

static const uint16_t s_ground_palettes[RPG_MAP_COUNT][3] = {
    {DISPLAY_RGB565(64, 142, 77), DISPLAY_RGB565(76, 157, 84), DISPLAY_RGB565(55, 126, 70)},
    {DISPLAY_RGB565(55, 59, 83), DISPLAY_RGB565(67, 68, 96), DISPLAY_RGB565(46, 51, 74)},
    {DISPLAY_RGB565(103, 169, 217), DISPLAY_RGB565(120, 188, 229), DISPLAY_RGB565(92, 150, 207)},
    {DISPLAY_RGB565(93, 52, 45), DISPLAY_RGB565(121, 61, 43), DISPLAY_RGB565(74, 46, 47)},
    {DISPLAY_RGB565(185, 143, 74), DISPLAY_RGB565(204, 163, 89), DISPLAY_RGB565(157, 119, 66)},
    {DISPLAY_RGB565(35, 67, 92), DISPLAY_RGB565(43, 83, 111), DISPLAY_RGB565(29, 56, 82)},
    {DISPLAY_RGB565(48, 93, 66), DISPLAY_RGB565(61, 108, 73), DISPLAY_RGB565(39, 79, 58)},
    {DISPLAY_RGB565(82, 86, 109), DISPLAY_RGB565(102, 105, 132), DISPLAY_RGB565(65, 70, 94)},
    {DISPLAY_RGB565(190, 210, 226), DISPLAY_RGB565(214, 230, 240), DISPLAY_RGB565(164, 190, 216)},
    {DISPLAY_RGB565(50, 145, 177), DISPLAY_RGB565(68, 171, 196), DISPLAY_RGB565(38, 118, 154)},
    {DISPLAY_RGB565(91, 67, 90), DISPLAY_RGB565(112, 81, 105), DISPLAY_RGB565(72, 54, 78)},
    {DISPLAY_RGB565(85, 89, 97), DISPLAY_RGB565(105, 106, 111), DISPLAY_RGB565(69, 73, 83)},
    {DISPLAY_RGB565(118, 154, 104), DISPLAY_RGB565(141, 176, 116), DISPLAY_RGB565(100, 134, 96)},
    {DISPLAY_RGB565(65, 58, 75), DISPLAY_RGB565(82, 70, 91), DISPLAY_RGB565(52, 48, 64)},
    {DISPLAY_RGB565(103, 142, 190), DISPLAY_RGB565(126, 165, 209), DISPLAY_RGB565(86, 121, 172)},
    {DISPLAY_RGB565(42, 41, 76), DISPLAY_RGB565(60, 53, 102), DISPLAY_RGB565(31, 30, 61)},
};

static const uint16_t s_road_colors[RPG_MAP_COUNT] = {
    DISPLAY_RGB565(194, 153, 92), DISPLAY_RGB565(116, 109, 135),
    DISPLAY_RGB565(221, 211, 162), DISPLAY_RGB565(111, 62, 48),
    DISPLAY_RGB565(224, 184, 105), DISPLAY_RGB565(72, 112, 137),
    DISPLAY_RGB565(126, 112, 74), DISPLAY_RGB565(142, 133, 166),
    DISPLAY_RGB565(224, 232, 242), DISPLAY_RGB565(222, 190, 146),
    DISPLAY_RGB565(106, 80, 91), DISPLAY_RGB565(143, 143, 147),
    DISPLAY_RGB565(191, 158, 122), DISPLAY_RGB565(111, 91, 115),
    DISPLAY_RGB565(196, 206, 224), DISPLAY_RGB565(105, 94, 159),
};

static const uint16_t s_particle_colors[RPG_MAP_COUNT] = {
    DISPLAY_MINT, DISPLAY_SKY, DISPLAY_WHITE, DISPLAY_ORANGE,
    DISPLAY_YELLOW, DISPLAY_MINT, DISPLAY_GREEN, DISPLAY_YELLOW,
    DISPLAY_WHITE, DISPLAY_SKY, DISPLAY_PURPLE, DISPLAY_YELLOW,
    DISPLAY_PINK, DISPLAY_PURPLE, DISPLAY_SKY, DISPLAY_PURPLE,
};

static const uint16_t s_battle_sky_colors[RPG_MAP_COUNT] = {
    DISPLAY_RGB565(74, 134, 78), DISPLAY_RGB565(50, 53, 82),
    DISPLAY_RGB565(102, 176, 222), DISPLAY_RGB565(95, 46, 42),
    DISPLAY_RGB565(217, 179, 98), DISPLAY_RGB565(34, 69, 102),
    DISPLAY_RGB565(65, 105, 75), DISPLAY_RGB565(76, 82, 118),
    DISPLAY_RGB565(185, 215, 235), DISPLAY_RGB565(72, 160, 190),
    DISPLAY_RGB565(105, 74, 104), DISPLAY_RGB565(90, 95, 105),
    DISPLAY_RGB565(153, 177, 132), DISPLAY_RGB565(82, 68, 91),
    DISPLAY_RGB565(112, 151, 196), DISPLAY_RGB565(45, 40, 84),
};

static uint8_t map_style(uint8_t map)
{
    static const uint8_t styles[RPG_MAP_COUNT] = {
        0, 1, 2, 3, 4, 5, 6, 7,
        8, 9, 10, 11, 12, 13, 14, 15,
    };
    return styles[map < RPG_MAP_COUNT ? map : 0];
}

static uint16_t ground_color(uint8_t map, int tx, int ty, uint32_t seed)
{
    uint8_t index = map < RPG_MAP_COUNT ? map : 0;
    uint32_t hash = rpg_hash(seed + tx * 92821u + ty * 68917u + map * 313u);
    return s_ground_palettes[index][hash % 3u];
}

static uint16_t road_color(uint8_t map)
{
    return s_road_colors[map < RPG_MAP_COUNT ? map : 0];
}

static void draw_world(const rpg_game_t *game, uint32_t now_ms)
{
    int camera_x;
    int camera_y;
    camera_for_game(game, &camera_x, &camera_y);
    uint8_t map = game->save->current_map;
    uint16_t width = map_width(map);
    for (int y = -RPG_TILE_SIZE; y < DISPLAY_HEIGHT + RPG_TILE_SIZE;
         y += RPG_TILE_SIZE) {
        for (int x = -RPG_TILE_SIZE; x < DISPLAY_WIDTH + RPG_TILE_SIZE;
             x += RPG_TILE_SIZE) {
            int tx = (camera_x + x) / RPG_TILE_SIZE;
            int ty = (camera_y + y) / RPG_TILE_SIZE;
            int wx = tx * RPG_TILE_SIZE;
            int wy = ty * RPG_TILE_SIZE;
            bool road = abs(wy + RPG_TILE_SIZE / 2 - path_y(map, wx)) < 34;
            uint16_t color = road
                ? road_color(map)
                : ground_color(map, tx, ty, game->save->expedition_seed);
            display_fill_rect(x, y, RPG_TILE_SIZE, RPG_TILE_SIZE, color);
            uint32_t detail = rpg_hash(game->save->expedition_seed +
                                       tx * 541u + ty * 977u + map * 41u);
            if (!road && detail % 17u == 0) {
                uint8_t style = map_style(map);
                uint16_t accent = s_particle_colors[map];
                if (style == 0 || style == 6) {
                    display_fill_rect(x + 10, y + 9, 4, 12, DISPLAY_BROWN);
                    display_fill_circle(x + 12, y + 7, 7, DISPLAY_DARK_GREEN);
                } else if (style == 1 || style == 11) {
                    display_line(x + 12, y + 3, x + 6, y + 20, accent);
                    display_line(x + 12, y + 3, x + 18, y + 20, DISPLAY_PURPLE);
                } else if (style == 2 || style == 7 || style == 14) {
                    display_fill_circle(x + 7, y + 13, 7, DISPLAY_WHITE);
                    display_fill_circle(x + 16, y + 11, 9, DISPLAY_WHITE);
                } else if (style == 3 || style == 10) {
                    display_line(x + 4, y + 20, x + 12, y + 5, DISPLAY_CORAL);
                    display_fill_circle(x + 12, y + 5, 3, accent);
                } else if (style == 4 || style == 9) {
                    display_fill_rect(x + 11, y + 6, 3, 12, DISPLAY_BROWN);
                    display_fill_rect(x + 5, y + 10, 4, 3, DISPLAY_GREEN);
                    display_fill_rect(x + 16, y + 13, 4, 3, DISPLAY_GREEN);
                } else if (style == 8) {
                    display_line(x + 5, y + 12, x + 19, y + 12, DISPLAY_WHITE);
                    display_line(x + 12, y + 5, x + 12, y + 19, DISPLAY_WHITE);
                } else if (style == 12) {
                    display_fill_circle(x + 8, y + 9, 4, DISPLAY_PINK);
                    display_fill_circle(x + 17, y + 15, 4, DISPLAY_YELLOW);
                } else if (style == 13) {
                    display_circle(x + 12, y + 11, 7, DISPLAY_PURPLE);
                    display_fill_circle(x + 9, y + 9, 1, DISPLAY_MINT);
                    display_fill_circle(x + 15, y + 9, 1, DISPLAY_MINT);
                } else {
                    display_circle(x + 12, y + 12, 7, accent);
                    display_fill_circle(x + 12, y + 12, 2, DISPLAY_WHITE);
                }
            }
        }
    }
    for (int i = 0; i < 18; ++i) {
        int px = (int)((rpg_hash(game->save->expedition_seed + i * 31u) +
                        now_ms / ((map_style(map) == 2 ||
                                   map_style(map) == 7) ? 35u : 70u)) %
                       DISPLAY_WIDTH);
        int py = 35 + (int)((rpg_hash(game->save->expedition_seed + i * 73u) +
                            now_ms / (map_style(map) == 1 ? 90u : 55u)) %
                           (DISPLAY_HEIGHT - 55));
        display_fill_circle(px, py, (i % 3u) == 0 ? 2 : 1,
                            s_particle_colors[map]);
    }
    for (uint8_t i = 0; i < RPG_RESOURCE_COUNT; ++i) {
        if (game->save->resource_mask & (1u << i)) {
            continue;
        }
        uint16_t wx, wy;
        resource_position(game, i, &wx, &wy);
        int x = wx - camera_x;
        int y = wy - camera_y;
        if (x < 0 || y < 0 || x >= DISPLAY_WIDTH || y >= DISPLAY_HEIGHT) {
            continue;
        }
        display_line(x, y + 8, x, y - 8, DISPLAY_GREEN);
        display_fill_circle(x - 3, y - 5, 4, DISPLAY_MINT);
        display_fill_circle(x + 4, y - 2, 4, DISPLAY_GREEN);
    }
    for (uint8_t i = 0; i < RPG_CHEST_COUNT; ++i) {
        if (game->save->chest_mask & (1u << i)) {
            continue;
        }
        uint16_t wx, wy;
        chest_position(game, i, &wx, &wy);
        int x = wx - camera_x;
        int y = wy - camera_y;
        if (x < 0 || y < 0 || x >= DISPLAY_WIDTH || y >= DISPLAY_HEIGHT) {
            continue;
        }
        display_fill_rect(x - 9, y - 3, 18, 12, DISPLAY_BROWN);
        display_fill_rect(x - 9, y - 7, 18, 5, DISPLAY_YELLOW);
        display_fill_rect(x - 2, y - 1, 4, 6, DISPLAY_ORANGE);
    }
    for (uint8_t i = 0; i < RPG_CAMP_COUNT; ++i) {
        if (game->save->camp_mask & (1u << i)) {
            continue;
        }
        uint16_t wx, wy;
        camp_position(game, i, &wx, &wy);
        int x = wx - camera_x;
        int y = wy - camera_y;
        if (x < -20 || y < -20 || x >= DISPLAY_WIDTH + 20 ||
            y >= DISPLAY_HEIGHT + 20) {
            continue;
        }
        int bob = (int)(sinf(now_ms / 240.0f + i) * 2.0f);
        display_fill_circle(x, y + bob, 11,
                            i & 1u ? DISPLAY_PURPLE : DISPLAY_CORAL);
        display_fill_circle(x - 4, y - 2 + bob, 2, DISPLAY_WHITE);
        display_fill_circle(x + 4, y - 2 + bob, 2, DISPLAY_WHITE);
    }
    uint16_t boss_x;
    uint16_t boss_y;
    boss_position(game, &boss_x, &boss_y);
    int bx = boss_x - camera_x;
    int by = boss_y - camera_y;
    if (bx > -40 && by > -40 && bx < DISPLAY_WIDTH + 40 &&
        by < DISPLAY_HEIGHT + 40) {
        bool unlocked = cleared_camp_count(game->save) >= RPG_BOSS_CAMP_REQUIRED;
        if (unlocked) {
            display_fill_circle(bx, by, 22, DISPLAY_CORAL);
            display_fill_circle(bx - 7, by - 6, 3, DISPLAY_YELLOW);
            display_fill_circle(bx + 7, by - 6, 3, DISPLAY_YELLOW);
            display_fill_rect(bx - 14, by + 11, 28, 5, DISPLAY_NAVY);
        } else {
            display_circle(bx, by, 25, DISPLAY_PURPLE);
            display_circle(bx, by, 18, DISPLAY_SKY);
            display_text_center(bx, by - 7, rpg_text("封印", "LOCK"),
                                DISPLAY_WHITE, 1);
        }
    }
    int px = (int)game->save->player_x - camera_x;
    int py = (int)game->save->player_y - camera_y;
    rpg_actor_view_t actor = {
        .pet = game->pet,
        .x = px,
        .baseline = py + 7,
        .now_ms = now_ms,
        .motion_ms = game->world_motion_ms,
        .facing_x = game->world_facing_x,
        .facing_y = game->world_facing_y,
        .map = map,
        .moving = game->world_moving != 0,
    };
    rpg_actor_draw(&actor);
    (void)width;
}

static void draw_world_hud(const rpg_game_t *game)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, RPG_HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(7, 6, map_name(game->save->current_map), DISPLAY_YELLOW, 1);
    char line[48];
    snprintf(line, sizeof(line), "%s %u/%u", rpg_text("营地", "CAMP"),
             cleared_camp_count(game->save),
             RPG_BOSS_CAMP_REQUIRED);
    display_text_right(232, 6, line, DISPLAY_WHITE, 1);
    display_fill_rect(0, DISPLAY_HEIGHT - 22, DISPLAY_WIDTH, 22, DISPLAY_NAVY);
    rpg_interaction_t interaction = nearest_interaction(game);
    if (interaction.kind != RPG_INTERACT_NONE) {
        const char *action =
            interaction.kind == RPG_INTERACT_CAMP ? rpg_text("A挑战营地", "A FIGHT CAMP") :
            interaction.kind == RPG_INTERACT_CHEST ? rpg_text("A打开宝箱", "A OPEN CHEST") :
            interaction.kind == RPG_INTERACT_RESOURCE ? rpg_text("A采集", "A GATHER") :
            rpg_text("A挑战Boss", "A FIGHT BOSS");
        display_text(8, 223, action, DISPLAY_YELLOW, 1);
    } else {
        display_text(8, 223, rpg_text("方向移动 B行囊", "MOVE  B PACK"),
                     DISPLAY_WHITE, 1);
    }
    snprintf(line, sizeof(line), "%s%d", rpg_text("探索", "MAP "),
             game->save->current_map + 1);
    display_text_right(232, 223, line, DISPLAY_MINT, 1);
}

static void draw_message(const rpg_game_t *game)
{
    display_fill_rect(10, 75, 220, 92, DISPLAY_WHITE);
    display_rect(12, 77, 216, 88, DISPLAY_NAVY);
    display_text_center(120, 92, game->message, DISPLAY_NAVY, 1);
    display_text_center(120, 143, rpg_text("A继续", "A CONTINUE"),
                        DISPLAY_CORAL, 1);
}

static void draw_map_thumbnail(uint8_t map, int x, int y)
{
    uint8_t index = map < RPG_MAP_COUNT ? map : 0;
    uint8_t style = map_style(index);
    uint16_t accent = s_particle_colors[index];
    display_fill_rect(x, y, 42, 34, s_ground_palettes[index][0]);
    if (style == 0 || style == 6) {
        display_fill_circle(x + 10, y + 11, 7, DISPLAY_DARK_GREEN);
        display_fill_circle(x + 30, y + 24, 9,
                            style == 10 ? DISPLAY_PURPLE : DISPLAY_GREEN);
        display_line(x + 21, y + 12, x + 21, y + 31, DISPLAY_BROWN);
    } else if (style == 1 || style == 11) {
        display_line(x + 8, y + 30, x + 17, y + 4, accent);
        display_line(x + 17, y + 30, x + 27, y + 8, DISPLAY_PURPLE);
        display_line(x + 28, y + 30, x + 37, y + 3, DISPLAY_WHITE);
    } else if (style == 2 || style == 7 || style == 14) {
        display_fill_circle(x + 12, y + 12, 8, DISPLAY_WHITE);
        display_fill_circle(x + 28, y + 24, 10, DISPLAY_LIGHT_GRAY);
        display_line(x + 3, y + 30, x + 39, y + 30, accent);
    } else if (style == 3 || style == 10) {
        display_line(x + 2, y + 31, x + 19, y + 8, DISPLAY_ORANGE);
        display_line(x + 30, y + 32, x + 17, y + 5, DISPLAY_CORAL);
    } else if (style == 4) {
        display_fill_circle(x + 10, y + 27, 6, DISPLAY_RGB565(172, 124, 60));
        display_fill_circle(x + 29, y + 28, 8, DISPLAY_RGB565(172, 124, 60));
    } else if (style == 8) {
        display_line(x + 7, y + 17, x + 35, y + 17, DISPLAY_WHITE);
        display_line(x + 21, y + 4, x + 21, y + 30, DISPLAY_WHITE);
    } else if (style == 13) {
        display_fill_rect(x + 14, y + 12, 14, 19, DISPLAY_GRAY);
        display_fill_rect(x + 18, y + 7, 6, 22, DISPLAY_PURPLE);
    } else if (style == 15) {
        display_line(x + 21, y + 3, x + 21, y + 31, accent);
        display_line(x + 6, y + 17, x + 36, y + 17, DISPLAY_WHITE);
    } else {
        display_circle(x + 14, y + 16, 7, DISPLAY_SKY);
        display_circle(x + 30, y + 24, 5, DISPLAY_MINT);
    }
}

static void draw_map_select(const rpg_game_t *game, uint32_t now_ms)
{
    enum { VISIBLE_MAP_ROWS = 3 };
    display_clear(DISPLAY_RGB565(111, 199, 238));
    for (int i = 0; i < 14; ++i) {
        int x = (i * 47 + (int)(now_ms / 90u)) % 250 - 5;
        int y = 20 + (i * 31) % 150;
        display_fill_circle(x, y, i & 1 ? 2 : 1, DISPLAY_WHITE);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 6, rpg_text("选择探索区域", "CHOOSE REGION"),
                 DISPLAY_YELLOW, 1);
    uint8_t selected = game->map_select_index;
    char line[64];
    snprintf(line, sizeof(line), "%u/%u", selected + 1u, RPG_MAP_COUNT);
    display_text_right(232, 6, line, DISPLAY_WHITE, 1);

    int first = selected < 2u ? 0 : selected - 1;
    if (first > RPG_MAP_COUNT - VISIBLE_MAP_ROWS) {
        first = RPG_MAP_COUNT - VISIBLE_MAP_ROWS;
    }
    for (uint8_t row = 0; row < VISIBLE_MAP_ROWS; ++row) {
        uint8_t i = (uint8_t)(first + row);
        int y = 32 + row * 46;
        bool selected = i == game->map_select_index;
        bool unlocked = rpg_map_unlocked(game->save, i);
        bool cleared = rpg_map_boss_cleared(game->save, i);
        bool active = game->save->run_active &&
                      i == game->save->current_map;
        uint16_t card = selected ? DISPLAY_YELLOW : DISPLAY_WHITE;
        display_round_rect(8, y, 224, 42, 6, card);
        if (selected) {
            display_rect(5 + (int)(sinf(now_ms / 150.0f) * 1.5f),
                         y - 3, 230, 48, DISPLAY_CORAL);
        }
        draw_map_thumbnail(i, 15, y + 4);
        display_text(63, y + 4, map_name(i),
                     unlocked ? DISPLAY_NAVY : DISPLAY_GRAY, 1);
        const char *status = active ? rpg_text("远征中", "ACTIVE") :
                             cleared ? rpg_text("通关", "CLEAR") :
                             unlocked ? rpg_text("可进", "OPEN") :
                                        rpg_text("锁定", "LOCK");
        display_text_right(222, y + 4, status,
                           active ? DISPLAY_CORAL :
                           cleared ? DISPLAY_DARK_GREEN :
                           unlocked ? DISPLAY_BLUE : DISPLAY_GRAY, 1);
        snprintf(line, sizeof(line), "%s %s",
                 rpg_text("守关", "BOSS"), boss_name(i));
        display_text(63, y + 22, line,
                     unlocked ? DISPLAY_PURPLE : DISPLAY_GRAY, 1);
    }

    bool unlocked = rpg_map_unlocked(game->save, selected);
    bool active = game->save->run_active &&
                  selected == game->save->current_map;
    display_round_rect(10, 174, 220, 55, 5, DISPLAY_CREAM);
    const char *detail =
        !unlocked ? rpg_text("先击败上一地区 Boss 解锁",
                             "Defeat the previous boss to unlock") :
        active ? rpg_text("当前远征进行中\nA继续探索",
                          "Active expedition\nA CONTINUE") :
        game->save->run_active
            ? rpg_text("切换区域会放弃当前远征\nA开始新远征",
                       "Leaving abandons the active run\nA START NEW") :
              map_summary(selected);
    display_text_center(
        120, 179, detail,
        unlocked ? DISPLAY_NAVY : DISPLAY_CORAL, 1);
    display_text_center(120, 216, rpg_text("A进入 B返回", "A GO  B BACK"),
                        DISPLAY_PURPLE, 1);
}

static void draw_pack(const rpg_game_t *game)
{
    display_fill_rect(12, 34, 216, 180, DISPLAY_WHITE);
    display_rect(14, 36, 212, 176, DISPLAY_NAVY);
    display_text_center(120, 43, rpg_text("旅者行囊", "TRAVELER PACK"),
                        DISPLAY_NAVY, 1);
    char line[56];
    static const char *const zh[5] = {
        "使用回春露", "使用灵息散", "切换护甲", "切换护符", "关闭",
    };
    static const char *const en[5] = {
        "USE POTION", "USE TONIC", "CYCLE ARMOR", "CYCLE CHARM", "CLOSE",
    };
    for (uint8_t i = 0; i < 5; ++i) {
        int y = 58 + i * 21;
        if (i == game->pack_index) {
            display_round_rect(24, y - 2, 192, 19, 5, DISPLAY_YELLOW);
        }
        display_text(34, y, rpg_text(zh[i], en[i]), DISPLAY_NAVY, 1);
        if (i == 0) {
            snprintf(line, sizeof(line), "x%u", game->save->potions);
        } else if (i == 1) {
            snprintf(line, sizeof(line), "x%u", game->save->ethers);
        } else if (i == 2) {
            snprintf(line, sizeof(line), "%s %u", rpg_text("等级", "LV"),
                     game->save->equipped_armor);
        } else if (i == 3) {
            snprintf(line, sizeof(line), "%s %u", rpg_text("等级", "LV"),
                     game->save->equipped_charm);
        } else {
            snprintf(line, sizeof(line), "%s", "");
        }
        display_text_right(204, y, line, DISPLAY_PURPLE, 1);
    }
    display_text_center(120, 194, rpg_text("A选择 B返回", "A OK  B BACK"),
                        DISPLAY_CORAL, 1);
    const char *description = "";
    if (game->pack_index == 0) {
        description = rpg_text("回春露\n战斗回复 90 点生命",
                                "Healing dew\nRestore 90 battle HP");
    } else if (game->pack_index == 1) {
        description = rpg_text("灵息散\n行囊中回复 160 点精力",
                                "Spirit tonic\nRestore 160 energy");
    } else if (game->pack_index == 2) {
        static const char *const zh_armor[4] = {
            "护甲未装备", "旅者护甲：受伤 -20%",
            "晶岩护甲：受伤 -33%", "云纹护甲：受伤 -50%",
        };
        static const char *const en_armor[4] = {
            "No armor", "Traveler armor\nDamage -20%",
            "Crystal armor\nDamage -33%", "Cloud armor\nDamage -50%",
        };
        uint8_t level = game->save->equipped_armor <= 3
                            ? game->save->equipped_armor : 0;
        description = rpg_text(zh_armor[level], en_armor[level]);
    } else if (game->pack_index == 3) {
        static const char *const zh_charm[4] = {
            "护符未装备", "寻宝铃：营地战金币 +4",
            "灵法符：灵术伤害 +6", "云纹符：敌方回合回灵 4",
        };
        static const char *const en_charm[4] = {
            "No charm", "Treasure bell\nCamp coins +4",
            "Spell charm\nSkill damage +6", "Cloud charm\nEnemy turn: +4 MP",
        };
        uint8_t level = game->save->equipped_charm <= 3
                            ? game->save->equipped_charm : 0;
        description = rpg_text(zh_charm[level], en_charm[level]);
    } else {
        description = rpg_text("关闭行囊，返回地图", "Close the pack");
    }
    display_round_rect(20, 165, 200, 46, 5, DISPLAY_CREAM);
    display_text_center(120, 169, description, DISPLAY_NAVY, 1);
    display_text_center(120, 214, rpg_text("A选择 B返回", "A OK  B BACK"),
                        DISPLAY_CORAL, 1);
}

static void draw_battle_background(uint8_t map, uint32_t now_ms)
{
    uint8_t index = map < RPG_MAP_COUNT ? map : 0;
    uint8_t style = map_style(index);
    uint16_t accent = s_particle_colors[index];
    display_clear(s_battle_sky_colors[index]);
    if (style == 0 || style == 6) {
        display_fill_circle(42, 58, 27, s_ground_palettes[index][2]);
        display_fill_circle(204, 45, 35, s_ground_palettes[index][2]);
        display_line(25, 128, 55, 52, DISPLAY_BROWN);
        display_line(210, 127, 176, 45, DISPLAY_BROWN);
    } else if (style == 1 || style == 11) {
        display_line(42, 117, 25, 42, accent);
        display_line(198, 118, 218, 37, DISPLAY_SKY);
        display_line(93, 126, 119, 62, DISPLAY_PURPLE);
    } else if (style == 2 || style == 7 || style == 14) {
        for (int i = 0; i < 5; ++i) {
            int x = (int)((now_ms / (28u + i * 3u) + i * 67u) % 280u) - 20;
            display_fill_circle(x, 55 + i * 23, 12 + i * 2, DISPLAY_WHITE);
        }
    } else if (style == 3) {
        display_line(20, 122, 92, 40, DISPLAY_ORANGE);
        display_line(148, 12, 220, 116, DISPLAY_CORAL);
        display_fill_circle(214, 44, 18, DISPLAY_YELLOW);
    } else if (style == 4) {
        display_fill_circle(45, 55, 26, DISPLAY_RGB565(186, 143, 74));
        display_fill_circle(210, 48, 32, DISPLAY_RGB565(196, 153, 78));
    } else if (style == 8) {
        for (int i = 0; i < 12; ++i) {
            int x = 12 + (i * 43 + (int)(now_ms / 120u)) % 216;
            int y = 35 + (i * 29) % 105;
            display_fill_circle(x, y, 2, DISPLAY_WHITE);
        }
    } else if (style == 12) {
        for (int i = 0; i < 9; ++i) {
            int x = 18 + i * 25;
            int y = 48 + (i % 3) * 28;
            display_fill_circle(x, y, 4, i & 1 ? DISPLAY_PINK : DISPLAY_YELLOW);
            display_line(x, y + 4, x, y + 12, DISPLAY_GREEN);
        }
    } else if (style == 13) {
        display_overlay_blend(DISPLAY_PURPLE, 28);
        for (int i = 0; i < 5; ++i) {
            display_fill_rect(22 + i * 45, 86, 20, 42, DISPLAY_RGB565(57, 50, 67));
        }
    } else if (style == 15) {
        for (int i = 0; i < 10; ++i) {
            display_fill_circle(20 + i * 23, 35 + (i * 17) % 90,
                                i & 1 ? 2 : 1, accent);
        }
    } else {
        for (int i = 0; i < 6; ++i) {
            display_circle(30 + i * 38, 55 + (i % 3) * 22,
                           5 + i % 4, accent);
        }
    }
    display_fill_rect(0, 148, DISPLAY_WIDTH, 92,
                      s_ground_palettes[index][2]);
}

static void draw_action_bar(int x, int y, const char *label,
                            uint16_t value, bool ready, uint16_t color)
{
    display_text(x, y - 1, label, ready ? DISPLAY_YELLOW : DISPLAY_WHITE, 1);
    display_round_rect(x + 27, y, 71, 9, 4, DISPLAY_NAVY);
    int width = (int)((uint32_t)(value > RPG_ACTION_MAX
                                    ? RPG_ACTION_MAX : value) * 67u /
                      RPG_ACTION_MAX);
    if (width > 0) {
        display_fill_rect(x + 29, y + 2, width, 5,
                          ready ? DISPLAY_YELLOW : color);
    }
}

static void draw_action_bars(const rpg_game_t *game)
{
    bool player_ready = game->player_atb >= RPG_ACTION_MAX &&
                        game->battle_wait_ms == 0 &&
                        !game->enemy_pending_attack;
    draw_action_bar(136, 31, rpg_text("我", "ACT"),
                    game->player_atb, player_ready, DISPLAY_SKY);
    draw_action_bar(136, 44, rpg_text("敌", "FOE"),
                    game->enemy_atb, game->enemy_atb >= RPG_ACTION_MAX,
                    DISPLAY_CORAL);
}

static void draw_skill_menu(const rpg_game_t *game)
{
    display_fill_rect(8, 30, 224, 202, DISPLAY_WHITE);
    display_rect(10, 32, 220, 198, DISPLAY_NAVY);
    display_text_center(120, 38, rpg_text("灵术招式", "SPIRIT ARTS"),
                        DISPLAY_PURPLE, 1);
    char line[48];
    for (uint8_t i = 0; i < RPG_SKILL_COUNT; ++i) {
        int y = 55 + i * 30;
        bool selected = i == game->skill_index;
        bool usable = game->player_mana >= skill_mana_cost(i);
        if (selected) {
            display_round_rect(18, y - 2, 204, 27, 5, DISPLAY_YELLOW);
        }
        display_text(27, y + 1, skill_name(i),
                     usable ? DISPLAY_NAVY : DISPLAY_GRAY, 1);
        snprintf(line, sizeof(line), "%s %u", rpg_text("等级", "LV"),
                 skill_level(game->save, i));
        display_text_right(211, y + 1,
                           line, usable ? DISPLAY_BLUE : DISPLAY_GRAY, 1);
        if (skill_level(game->save, i) >= 5) {
            snprintf(line, sizeof(line), "%s %u  MAX",
                     rpg_text("灵力", "MP"), skill_mana_cost(i));
        } else {
            snprintf(line, sizeof(line), "%s %u  %s %u/%u",
                     rpg_text("灵力", "MP"), skill_mana_cost(i),
                     rpg_text("熟练", "EXP"), skill_exp_get(game->save, i),
                     RPG_SKILL_EXP_MAX);
        }
        display_text(27, y + 16, line,
                     usable ? DISPLAY_DARK_GREEN : DISPLAY_GRAY, 1);
    }
    display_round_rect(18, 151, 204, 43, 5, DISPLAY_CREAM);
    display_text_center(120, 156, skill_description(game->skill_index),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 201, rpg_text("A施放 B返回", "A CAST  B BACK"),
                        DISPLAY_CORAL, 1);
    if (game->message[0] != '\0') {
        display_text_center(120, 220, game->message, DISPLAY_PURPLE, 1);
    }
}

static void draw_item_menu(const rpg_game_t *game)
{
    display_fill_rect(12, 38, 216, 182, DISPLAY_WHITE);
    display_rect(14, 40, 212, 178, DISPLAY_NAVY);
    display_text_center(120, 47, rpg_text("战斗药品", "BATTLE ITEMS"),
                        DISPLAY_PURPLE, 1);
    static const char *const zh[3] = {
        "回春露", "灵息散", "返回",
    };
    static const char *const en[3] = {
        "HEALING DEW", "SPIRIT TONIC", "BACK",
    };
    char line[40];
    for (uint8_t i = 0; i < 3; ++i) {
        int y = 70 + i * 36;
        bool selected = i == game->item_index;
        bool usable = i == 0 ? game->save->potions > 0 :
                      i == 1 ? game->save->ethers > 0 : true;
        if (selected) {
            display_round_rect(24, y - 3, 192, 30, 5, DISPLAY_YELLOW);
        }
        display_text(34, y, rpg_text(zh[i], en[i]),
                     usable ? DISPLAY_NAVY : DISPLAY_GRAY, 1);
        if (i < 2) {
            snprintf(line, sizeof(line), "x%u",
                     i == 0 ? game->save->potions : game->save->ethers);
            display_text_right(204, y, line, DISPLAY_PURPLE, 1);
        }
    }
    display_round_rect(22, 161, 196, 37, 5, DISPLAY_CREAM);
    display_text_center(120, 166,
                        game->item_index == 0
                            ? rpg_text("回复 90 点生命",
                                       "Restore 90 HP")
                        : game->item_index == 1
                            ? rpg_text("回复 60 点灵力",
                                       "Restore 60 MP")
                            : rpg_text("返回战斗指令",
                                       "Return to commands"),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 204, rpg_text("A使用 B返回", "A USE  B BACK"),
                        DISPLAY_CORAL, 1);
    if (game->message[0] != '\0') {
        display_text_center(120, 220, game->message, DISPLAY_PURPLE, 1);
    }
}

static void draw_battle_effect(const rpg_game_t *game)
{
    if (game->battle_fx_ms == 0) {
        return;
    }
    int enemy_x = game->battle_is_boss ? 184 : 184;
    int enemy_y = game->battle_is_boss ? 94 : 102;
    int player_x = 55;
    int player_y = 110;
    uint32_t phase = game->anim_ms / 34u;
    char value[16];

    if (game->battle_fx == RPG_BATTLE_FX_START) {
        if ((game->battle_fx_ms / 100u) & 1u) {
            display_overlay_blend(DISPLAY_WHITE, 34);
        }
        display_text_center(120, 115,
                            rpg_text("战斗开始", "BATTLE START"),
                            DISPLAY_YELLOW, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_ATTACK) {
        for (int i = 0; i < 4; ++i) {
            int offset = i * 7 + (int)(phase % 4u);
            display_line(145 + offset, 50 + offset, 216, 130,
                         i & 1 ? DISPLAY_YELLOW : DISPLAY_WHITE);
        }
        display_circle(enemy_x, enemy_y, 24 + (int)(phase % 13u),
                       DISPLAY_YELLOW);
        snprintf(value, sizeof(value), "-%u", game->battle_fx_value);
        display_text_center(enemy_x, enemy_y - 38, value,
                            DISPLAY_YELLOW, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_WIND) {
        for (int i = 0; i < 3; ++i) {
            int radius = 16 + i * 9 + (int)(phase % 8u);
            display_circle(player_x + 12, player_y, radius,
                           i == 1 ? DISPLAY_WHITE : DISPLAY_MINT);
        }
        int hits = 2 + skill_level(game->save, RPG_SKILL_WIND);
        for (int i = 0; i < hits; ++i) {
            int x = 74 + i * 23;
            int y = 104 + (int)(sinf((game->anim_ms + i * 90u) / 58.0f) *
                                24.0f);
            display_line(x - 9, y - 10, x + 10, y + 8,
                         i & 1 ? DISPLAY_MINT : DISPLAY_WHITE);
        }
        snprintf(value, sizeof(value), "-%u", game->battle_fx_value);
        display_text_center(enemy_x, enemy_y - 38, value,
                            DISPLAY_MINT, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_ICE ||
               game->battle_fx == RPG_BATTLE_FX_HEAL) {
        uint16_t color = game->battle_fx == RPG_BATTLE_FX_ICE
                             ? DISPLAY_SKY : DISPLAY_GREEN;
        display_overlay_blend(color, 22);
        for (int i = 0; i < 10; ++i) {
            int x = 24 + (int)(rpg_hash(phase + i * 17u) % 62u);
            int y = 69 + (int)(rpg_hash(phase + i * 31u) % 69u);
            display_fill_circle(x, y, i % 3 == 0 ? 3 : 1, color);
        }
        display_circle(player_x, player_y, 24 + (int)(phase % 10u), color);
        snprintf(value, sizeof(value), "+%u", game->battle_fx_value);
        display_text_center(player_x, 66, value, color, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_GUARD) {
        for (int i = 0; i < 3; ++i) {
            display_circle(player_x, player_y, 27 - i * 5,
                           i == 1 ? DISPLAY_WHITE : DISPLAY_SKY);
        }
        if (game->battle_fx_value > 0) {
            snprintf(value, sizeof(value), "+%u MP", game->battle_fx_value);
            display_text_center(player_x, 66, value, DISPLAY_SKY, 1);
        }
    } else if (game->battle_fx == RPG_BATTLE_FX_BOSS_CHARGE) {
        display_overlay_blend(DISPLAY_CORAL, 24);
        for (int i = 0; i < 3; ++i) {
            display_circle(enemy_x, enemy_y,
                           30 + i * 8 + (int)(phase % 6u),
                           i == 0 ? DISPLAY_CORAL : DISPLAY_YELLOW);
        }
        display_text_center(120, 148,
                            rpg_text("Boss蓄力中", "BOSS CHARGING"),
                            DISPLAY_YELLOW, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_ENEMY_ATTACK) {
        if ((game->battle_fx_ms / 80u) & 1u) {
            display_overlay_blend(DISPLAY_CORAL, 50);
        }
        display_line(18, 82, 88, 139, DISPLAY_CORAL);
        display_line(84, 79, 24, 141, DISPLAY_YELLOW);
        display_circle(player_x, player_y, 20 + (int)(phase % 11u),
                       DISPLAY_CORAL);
        snprintf(value, sizeof(value), "-%u", game->battle_fx_value);
        display_text_center(player_x, 65, value, DISPLAY_CORAL, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_THUNDER) {
        display_overlay_blend(DISPLAY_YELLOW, 28);
        int x = 106;
        int y = 48;
        for (int i = 0; i < 7; ++i) {
            int next_x = x + ((i & 1) ? -10 : 13);
            int next_y = y + 13;
            display_line(x, y, next_x, next_y,
                         i & 1 ? DISPLAY_WHITE : DISPLAY_YELLOW);
            x = next_x;
            y = next_y;
        }
        display_fill_circle(enemy_x, enemy_y, 22 + (int)(phase % 9u),
                            DISPLAY_PURPLE);
        snprintf(value, sizeof(value), "-%u", game->battle_fx_value);
        display_text_center(enemy_x, enemy_y - 38, value,
                            DISPLAY_YELLOW, 1);
    } else if (game->battle_fx == RPG_BATTLE_FX_VICTORY) {
        for (int i = 0; i < 12; ++i) {
            float angle = i * 0.523599f + game->anim_ms / 700.0f;
            display_line(enemy_x, enemy_y,
                         enemy_x + (int)(cosf(angle) * 42.0f),
                         enemy_y + (int)(sinf(angle) * 42.0f),
                         i & 1 ? DISPLAY_YELLOW : DISPLAY_WHITE);
        }
    } else if (game->battle_fx == RPG_BATTLE_FX_DEFEAT) {
        display_overlay_blend(DISPLAY_CORAL, 58);
        display_line(66, 58, 174, 137, DISPLAY_NAVY);
        display_line(174, 58, 66, 137, DISPLAY_NAVY);
    }
}

static rpg_command_t ai_battle_recommendation(const rpg_game_t *game)
{
    battle_ai_context_t context = {
        .player_hp = game->player_hp,
        .player_max_hp = game->player_max_hp,
        .player_mana = game->player_mana,
        .player_max_mana = game->player_max_mana,
        .enemy_hp = game->enemy_hp,
        .enemy_max_hp = game->enemy_max_hp,
        .player_atb = game->player_atb,
        .enemy_atb = game->enemy_atb,
        .boss_phase = game->boss_phase,
        .turn = game->turn,
        .potions = game->save->potions,
        .ethers = game->save->ethers,
        .boss_charge = game->boss_charge != 0,
        .boss_battle = game->battle_is_boss != 0,
        .can_skill = game->player_mana >= 16,
    };
    battle_ai_action_t action = battle_ai_advise(&context);
    if (action == BATTLE_AI_ESCAPE && game->battle_is_boss) {
        action = BATTLE_AI_GUARD;
    }
    if (action == BATTLE_AI_ITEM &&
        game->save->potions == 0 && game->save->ethers == 0) {
        action = BATTLE_AI_ATTACK;
    }
    if (action == BATTLE_AI_SKILL && game->player_mana < 16) {
        action = BATTLE_AI_ATTACK;
    }
    return (rpg_command_t)action;
}

static void draw_battle(const rpg_game_t *game, uint32_t now_ms)
{
    draw_battle_background(game->save->current_map, now_ms);
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, game->battle_is_boss
                       ? boss_name(game->save->current_map)
                       : enemy_name((uint8_t)(game->save->current_map * 2u +
                                             (game->battle_target & 1u))),
                 DISPLAY_YELLOW, 1);
    char turn_text[16];
    if (game->battle_is_boss) {
        snprintf(turn_text, sizeof(turn_text), "P%u T%u",
                 game->boss_phase, game->turn);
    } else {
        snprintf(turn_text, sizeof(turn_text), "T%u", game->turn);
    }
    display_text_right(232, 7, turn_text, DISPLAY_WHITE, 1);
    bool enemy_hit = game->battle_fx_ms > 80 &&
                     (game->battle_fx == RPG_BATTLE_FX_ATTACK ||
                      game->battle_fx == RPG_BATTLE_FX_WIND ||
                      game->battle_fx == RPG_BATTLE_FX_THUNDER);
    int enemy_shake =
        enemy_hit || game->enemy_pending_attack
            ? (int)(sinf(game->anim_ms / 26.0f) * 3.0f) : 0;
    if (game->battle_is_boss) {
        display_fill_circle(184 + enemy_shake, 94, 27, DISPLAY_CORAL);
        display_fill_circle(173 + enemy_shake, 82, 5, DISPLAY_YELLOW);
        display_fill_circle(195 + enemy_shake, 82, 5, DISPLAY_YELLOW);
        display_fill_rect(164 + enemy_shake, 108, 40, 11, DISPLAY_NAVY);
    } else {
        display_fill_circle(184 + enemy_shake, 102, 21, DISPLAY_PURPLE);
        display_fill_circle(175 + enemy_shake, 94, 3, DISPLAY_WHITE);
        display_fill_circle(193 + enemy_shake, 94, 3, DISPLAY_WHITE);
    }
    uint8_t stage = game->pet->stage >= PET_STAGE_BABY &&
                            game->pet->stage <= PET_STAGE_ADULT
                        ? game->pet->stage - PET_STAGE_BABY : 0;
    uint8_t path = game->pet->path <= PET_PATH_BATTLE
                       ? game->pet->path : PET_PATH_BALANCED;
    const sprite_image_t *sprite = &g_sprites_dino[path][stage];
    int player_shake =
        game->battle_fx == RPG_BATTLE_FX_ENEMY_ATTACK &&
                game->battle_fx_ms > 80
            ? (int)(sinf(game->anim_ms / 22.0f) * 4.0f) : 0;
    int lunge =
        game->battle_fx == RPG_BATTLE_FX_ATTACK &&
                game->battle_fx_ms > RPG_FX_ATTACK_MS / 2u
            ? 9 : 0;
    int bob = (int)(sinf(now_ms / 230.0f) * 2.0f);
    int player_sprite_x = 55 + player_shake + lunge - sprite->width / 2;
    int player_sprite_y = 145 - sprite->height + bob;
    display_sprite(sprite, player_sprite_x, player_sprite_y, 1);
    rpg_actor_draw_face(game->pet, 55 + player_shake + lunge,
                        player_sprite_y, 1, 0, now_ms);
    draw_battle_effect(game);

    display_round_rect(8, 30, 104, 9, 4, DISPLAY_NAVY);
    display_fill_rect(10, 32, (int)((uint32_t)game->enemy_hp * 100u /
                                    game->enemy_max_hp),
                      5, DISPLAY_CORAL);
    char line[48];
    snprintf(line, sizeof(line), "%s %u/%u", rpg_text("敌方", "ENEMY"),
             game->enemy_hp, game->enemy_max_hp);
    display_text(10, 42, line, DISPLAY_WHITE, 1);
    draw_action_bars(game);
    snprintf(line, sizeof(line), "%s %u/%u  %s %u/%u",
             rpg_text("生命", "HP"), game->player_hp, game->player_max_hp,
             rpg_text("灵力", "MP"), game->player_mana, game->player_max_mana);
    display_text(8, 151, line, DISPLAY_WHITE, 1);

    static const char *const zh[RPG_COMMAND_COUNT] = {
        "攻击", "技能", "药品", "防御", "逃跑",
    };
    static const char *const en[RPG_COMMAND_COUNT] = {
        "ATTACK", "SKILL", "ITEM", "GUARD", "ESCAPE",
    };
    bool input_ready = game->player_atb >= RPG_ACTION_MAX &&
                       game->battle_wait_ms == 0 &&
                       !game->enemy_pending_attack;
    rpg_command_t ai_recommended = ai_battle_recommendation(game);
    for (uint8_t i = 0; i < RPG_COMMAND_COUNT; ++i) {
        int x = 9 + (i % 3u) * 75;
        int y = 169 + (i / 3u) * 24;
        if (input_ready && i == (uint8_t)ai_recommended) {
            display_rect(x - 3, y - 4, 74, 22, DISPLAY_MINT);
            display_fill_circle(x + 67, y + 3, 2, DISPLAY_MINT);
        }
        if (input_ready && i == game->command_index) {
            display_round_rect(x - 2, y - 3, 72, 20, 5, DISPLAY_YELLOW);
        }
        display_text_center(x + 34, y, rpg_text(zh[i], en[i]),
                            input_ready && i == game->command_index
                                ? DISPLAY_NAVY :
                            input_ready ? DISPLAY_WHITE : DISPLAY_GRAY, 1);
    }
    if (game->message[0] != '\0') {
        display_text_center(120, 219, game->message, DISPLAY_YELLOW, 1);
    }
}

void rpg_game_draw(const rpg_game_t *game, uint32_t now_ms)
{
    if (game == NULL || game->save == NULL || game->pet == NULL) {
        return;
    }
    if (game->phase == RPG_PHASE_MAP_SELECT) {
        draw_map_select(game, now_ms);
        return;
    }
    if (game->phase == RPG_PHASE_BATTLE ||
        game->phase == RPG_PHASE_SKILLS ||
        game->phase == RPG_PHASE_ITEMS ||
        game->phase == RPG_PHASE_RESULT) {
        draw_battle(game, now_ms);
        if (game->phase == RPG_PHASE_SKILLS) {
            draw_skill_menu(game);
        } else if (game->phase == RPG_PHASE_ITEMS) {
            draw_item_menu(game);
        } else if (game->phase == RPG_PHASE_RESULT) {
            display_fill_rect(18, 72, 204, 78, DISPLAY_WHITE);
            display_rect(20, 74, 200, 74, DISPLAY_NAVY);
            display_text_center(120, 86,
                                game->battle_victory
                                    ? rpg_text("战斗胜利", "VICTORY")
                                    : rpg_text("战斗失败", "DEFEAT"),
                                game->battle_victory ? DISPLAY_DARK_GREEN :
                                                       DISPLAY_CORAL, 1);
            display_text_center(120, 108, game->message, DISPLAY_NAVY, 1);
            display_text_center(120, 132, rpg_text("A继续", "A CONTINUE"),
                                DISPLAY_PURPLE, 1);
        }
        return;
    }
    draw_world(game, now_ms);
    draw_world_hud(game);
    if (game->phase == RPG_PHASE_MESSAGE) {
        draw_message(game);
    } else if (game->phase == RPG_PHASE_PACK) {
        draw_pack(game);
    }
}

bool rpg_game_exit_requested(const rpg_game_t *game)
{
    return game != NULL && game->exit_requested;
}
