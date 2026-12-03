#include "world_event.h"

#include <stddef.h>

#include "app_config.h"
#include "esp_random.h"
#include "i18n.h"
#include "pet_ai.h"

static const char *const s_titles_en[WORLD_EVENT_COUNT] = {
    "SNACK RAIN",
    "LOST MOCHI",
    "RIVAL CALL",
    "LOST CARDS",
    "MUSIC FEST",
    "TREASURE MAP",
    "CLOUD TRIAL",
    "STAR FISHING",
    "BURIED MAP",
    "HIDDEN GROVE",
    "STORM",
    "MERCHANT",
    "ANCIENT WARDEN",
    "SPRING PICNIC",
    "FIREFLY NIGHT",
    "HARVEST RACE",
    "SNOW SPIRIT",
};

static const char *const s_titles_zh[WORLD_EVENT_COUNT] = {
    "零食雨",
    "迷路小团子",
    "宿敌挑战",
    "遗失卡片",
    "音乐节",
    "藏宝路线",
    "云端试炼",
    "星愿鱼群",
    "古旧藏宝图",
    "森之秘境",
    "暴风雨",
    "旅行商人",
    "远古守卫",
    "春日野餐",
    "萤火夜",
    "丰收大赛",
    "雪精灵",
};

static const char *const s_desc_en[WORLD_EVENT_COUNT] = {
    "Food is falling from the sky!\nCatch the tasty treats?",
    "A tiny mochi child lost its way.\nHelp it return home?",
    "An old rival sends a challenge.\nWill you answer the call?",
    "Memory cards are scattered.\nFind every matching pair?",
    "A beat fills the air.\nJoin the rhythm festival?",
    "A map promises hidden treasure.\nFollow the trail?",
    "Cloud platforms shimmer above.\nTake the sky trial?",
    "Glowing fish gather on the lake.\nCast a line with them?",
    "An old treasure map surfaces.\nStart digging for it?",
    "Tiny spirits hide across five lands.\nExplore and find them all?",
    "A storm is coming fast.\nBring your pet safely home?",
    "A traveler offers a rare tonic.\nSpend 30 coins on it?",
    "An ancient guardian awakens.\nJoin the allies in battle?",
    "Petals drift over a sunny meadow.\nJoin the spring picnic?",
    "Fireflies are gathering tonight.\nFollow their glowing rhythm?",
    "The autumn fields are ready.\nRace through the harvest?",
    "A little snow spirit is hiding.\nFind its matching pairs?",
};

static const char *const s_desc_zh[WORLD_EVENT_COUNT] = {
    "天上掉下好多美食！\n要接住这些零食吗？",
    "一个小团子迷路了。\n要带它回家吗？",
    "老朋友发来对战邀请。\n要接受这场挑战吗？",
    "记忆卡片散落一地。\n要找出所有配对吗？",
    "节拍已经响起来了！\n要加入音乐节吗？",
    "藏宝图指向未知地点。\n要踏上寻宝路线吗？",
    "云端平台闪闪发光。\n要挑战天空跳跳乐吗？",
    "发光的鱼群聚集在湖面。\n要和它们比试钓技吗？",
    "一张古旧藏宝图浮出水面。\n要开始挖掘吗？",
    "五片秘境里藏着小小精灵。\n要去寻找它们吗？",
    "暴风雨正在靠近。\n要带宝宝回家躲避吗？",
    "商人带来了稀有营养品。\n要花30金币购买吗？",
    "远古守卫苏醒了。\n要加入盟友的队伍讨伐它吗？",
    "春风吹过开满花的草地。\n要参加春日野餐吗？",
    "萤火虫在夜色中聚成星河。\n要跟上它们的光之节奏吗？",
    "秋天的田野已经成熟。\n要在丰收赛里奔跑吗？",
    "雪地里藏着一只小雪精灵。\n要找出所有配对的精灵吗？",
};

static const char *const s_result_en[WORLD_EVENT_COUNT] = {
    "The snack shower becomes a catching challenge.\nCatch as many treats as you can.",
    "Tiny footprints lead into a memory trail.\nFind the matching cards.",
    "The rival accepts your challenge.\nWin the battle to earn rewards.",
    "The scattered cards hold a clue.\nMatch every pair.",
    "The festival stage is ready.\nFollow the beat and build a combo.",
    "The treasure trail begins now.\nRun, jump, and collect.",
    "The sky trial is open.\nCross the moving clouds.",
    "A glowing school appears.\nTime your casts carefully.",
    "The buried map reveals its marks.\nFind every treasure.",
    "The hidden spirits are waiting.\nExplore the secret groves.",
    "The ancient warden rises.\nFight with your simulated allies.",
    "A storm blocks the path home.\nRun through the danger.",
    "The merchant offers a fishing challenge.\nWin to earn a special reward.",
    "The picnic turns into a snack-catching game.\nCatch every spring treat.",
    "The fireflies set the beat.\nKeep the rhythm and build a combo.",
    "The harvest race is starting.\nDig up every golden crop.",
    "The snow spirit begins a memory test.\nMatch every pair to earn its gift.",
};

static const char *const s_result_zh[WORLD_EVENT_COUNT] = {
    "零食雨变成了接接乐挑战。\n尽可能多接住一些吧。",
    "小小的脚印通向记忆挑战。\n找出所有配对的卡片。",
    "对手接受了你的挑战。\n赢得对战即可获得奖励。",
    "散落的卡片藏着线索。\n把每一对都找出来。",
    "音乐节舞台已经准备好了。\n跟上节拍打出连击。",
    "寻宝路线已经开启。\n奔跑、跳跃并收集宝物。",
    "云端试炼已经开启。\n越过移动的云台。",
    "发光的鱼群出现了。\n看准时机抛竿。",
    "藏宝图的标记显现了。\n找出全部宝藏。",
    "隐藏的森林精灵正在等待。\n开始秘境探索吧。",
    "远古守卫苏醒了。\n与模拟盟友一起战斗。",
    "暴风雨封住了回家的路。\n穿过危险区域。",
    "商人发起了一场钓鱼挑战。\n获胜可得到特别奖励。",
    "野餐变成了接零食挑战。\n接住每一份春日点心吧。",
    "萤火虫点亮了节拍。\n保持节奏并打出连击吧。",
    "丰收大赛开始了。\n把所有金色作物挖出来吧。",
    "雪精灵开始了记忆考验。\n找出全部配对来获得礼物吧。",
};

static uint32_t clamp_stat(int value)
{
    if (value < 0) {
        return 0;
    }
    return value > (int)PET_STAT_MAX ? PET_STAT_MAX : (uint32_t)value;
}

static uint32_t next_delay(uint32_t *seed, bool first)
{
    *seed = *seed * 1664525u + 1013904223u;
    uint32_t value = *seed % 1000u;
    if (first) {
        return 35000u + value * 45u;
    }
    return 150000u + value * 210u;
}

world_event_outcome_t world_event_outcome_for_type(world_event_type_t type)
{
    switch (type) {
    case WORLD_EVENT_SNACK_RAIN:
        return WORLD_EVENT_OUTCOME_SNACK;
    case WORLD_EVENT_RIVAL:
        return WORLD_EVENT_OUTCOME_BATTLE;
    case WORLD_EVENT_TREASURE_MAP:
    case WORLD_EVENT_STORM:
        return WORLD_EVENT_OUTCOME_DINO;
    case WORLD_EVENT_CLOUD_TRIAL:
        return WORLD_EVENT_OUTCOME_JUMP;
    case WORLD_EVENT_STAR_FISHING:
    case WORLD_EVENT_MERCHANT:
        return WORLD_EVENT_OUTCOME_FISH;
    case WORLD_EVENT_ANCIENT_BOSS:
        return WORLD_EVENT_OUTCOME_BOSS;
#if APP_BOARD_DANGO_BOY
    case WORLD_EVENT_STRAY_EGG:
    case WORLD_EVENT_SPRING_PICNIC:
    case WORLD_EVENT_SNOW_SPIRIT:
        return WORLD_EVENT_OUTCOME_SNACK;
    case WORLD_EVENT_LOST_CARDS:
    case WORLD_EVENT_MUSIC_FESTIVAL:
    case WORLD_EVENT_FIREFLY_NIGHT:
        return WORLD_EVENT_OUTCOME_RHYTHM;
    case WORLD_EVENT_BURIED_MAP:
    case WORLD_EVENT_HARVEST_RACE:
        return WORLD_EVENT_OUTCOME_PARKOUR;
    case WORLD_EVENT_HIDDEN_GROVE:
        return WORLD_EVENT_OUTCOME_FISH;
#else
    case WORLD_EVENT_STRAY_EGG:
    case WORLD_EVENT_LOST_CARDS:
        return WORLD_EVENT_OUTCOME_MEMORY;
    case WORLD_EVENT_MUSIC_FESTIVAL:
        return WORLD_EVENT_OUTCOME_RHYTHM;
    case WORLD_EVENT_BURIED_MAP:
        return WORLD_EVENT_OUTCOME_DIG;
    case WORLD_EVENT_HIDDEN_GROVE:
        return WORLD_EVENT_OUTCOME_EXPLORE;
    case WORLD_EVENT_SPRING_PICNIC:
        return WORLD_EVENT_OUTCOME_SNACK;
    case WORLD_EVENT_FIREFLY_NIGHT:
        return WORLD_EVENT_OUTCOME_RHYTHM;
    case WORLD_EVENT_HARVEST_RACE:
        return WORLD_EVENT_OUTCOME_DIG;
    case WORLD_EVENT_SNOW_SPIRIT:
        return WORLD_EVENT_OUTCOME_MEMORY;
#endif
    default:
        return WORLD_EVENT_OUTCOME_NONE;
    }
}

pet_stage_t world_event_min_stage(world_event_type_t type)
{
    switch (type) {
    case WORLD_EVENT_RIVAL:
    case WORLD_EVENT_CLOUD_TRIAL:
    case WORLD_EVENT_ANCIENT_BOSS:
        return PET_STAGE_TEEN;
    case WORLD_EVENT_MUSIC_FESTIVAL:
    case WORLD_EVENT_BURIED_MAP:
    case WORLD_EVENT_HIDDEN_GROVE:
    case WORLD_EVENT_STORM:
    case WORLD_EVENT_HARVEST_RACE:
        return PET_STAGE_CHILD;
    default:
        return PET_STAGE_BABY;
    }
}

void world_event_manager_init(world_event_manager_t *manager, uint32_t now_ms)
{
    if (manager == NULL) {
        return;
    }
    manager->seed = esp_random();
    manager->type = WORLD_EVENT_SNACK_RAIN;
    manager->next_event_ms = now_ms + next_delay(&manager->seed, true);
    manager->active = false;
}

void world_event_manager_delay(world_event_manager_t *manager, uint32_t now_ms,
                               uint32_t delay_ms)
{
    if (manager == NULL || manager->active) {
        return;
    }
    manager->next_event_ms = now_ms + delay_ms;
}

static bool event_allowed(world_event_type_t type, const pet_state_t *pet,
                          const weather_state_t *weather)
{
    if (pet->stage < world_event_min_stage(type)) {
        return false;
    }
    switch (type) {
    case WORLD_EVENT_SNACK_RAIN:
        return pet->hunger < 900;
    case WORLD_EVENT_RIVAL:
        return pet->strength >= 90;
    case WORLD_EVENT_MUSIC_FESTIVAL:
        return pet->happiness >= 160;
    case WORLD_EVENT_CLOUD_TRIAL:
        return pet->energy >= 120;
    case WORLD_EVENT_BURIED_MAP:
        return pet->strength >= 45;
    case WORLD_EVENT_HIDDEN_GROVE:
        return pet->discipline >= 45 || pet->care_score >= 180;
    case WORLD_EVENT_MERCHANT:
        return pet->coins >= 30;
    case WORLD_EVENT_ANCIENT_BOSS:
        return pet->strength >= 180 && pet->battle_wins >= 1;
    case WORLD_EVENT_STORM:
        return weather != NULL &&
               (weather->condition == WEATHER_RAIN ||
                weather->condition == WEATHER_STORM);
    case WORLD_EVENT_SPRING_PICNIC:
        return weather != NULL &&
               weather->season == WEATHER_SEASON_SPRING &&
               weather->condition != WEATHER_STORM;
    case WORLD_EVENT_FIREFLY_NIGHT:
        return weather != NULL &&
               weather->season == WEATHER_SEASON_SUMMER &&
               (weather->condition == WEATHER_CLEAR ||
                weather->condition == WEATHER_CLOUDY);
    case WORLD_EVENT_HARVEST_RACE:
        return weather != NULL &&
               weather->season == WEATHER_SEASON_AUTUMN &&
               weather->condition != WEATHER_STORM;
    case WORLD_EVENT_SNOW_SPIRIT:
        return weather != NULL &&
               weather->season == WEATHER_SEASON_WINTER &&
               (weather->condition == WEATHER_SNOW ||
                weather->condition == WEATHER_CLOUDY);
    default:
        return true;
    }
}

static pet_ai_event_category_t ai_category_for_event(world_event_type_t type)
{
    switch (type) {
    case WORLD_EVENT_STRAY_EGG:
    case WORLD_EVENT_RIVAL:
    case WORLD_EVENT_MUSIC_FESTIVAL:
    case WORLD_EVENT_MERCHANT:
    case WORLD_EVENT_FIREFLY_NIGHT:
        return PET_AI_EVENT_SOCIAL;
    case WORLD_EVENT_TREASURE_MAP:
    case WORLD_EVENT_CLOUD_TRIAL:
    case WORLD_EVENT_BURIED_MAP:
    case WORLD_EVENT_HIDDEN_GROVE:
        return PET_AI_EVENT_DISCOVERY;
    case WORLD_EVENT_STORM:
    case WORLD_EVENT_SNOW_SPIRIT:
        return PET_AI_EVENT_WEATHER;
    case WORLD_EVENT_SNACK_RAIN:
    case WORLD_EVENT_SPRING_PICNIC:
    case WORLD_EVENT_HARVEST_RACE:
        return PET_AI_EVENT_FOOD;
    case WORLD_EVENT_LOST_CARDS:
        return PET_AI_EVENT_GAME;
    case WORLD_EVENT_STAR_FISHING:
        return PET_AI_EVENT_CARE;
    case WORLD_EVENT_ANCIENT_BOSS:
    default:
        return PET_AI_EVENT_MYSTERY;
    }
}

static uint16_t event_weight(world_event_type_t type, const pet_state_t *pet,
                             const weather_state_t *weather,
                             pet_ai_event_category_t ai_category)
{
    uint16_t weight = 100;
    if (pet->path == PET_PATH_CARING &&
        (type == WORLD_EVENT_STRAY_EGG || type == WORLD_EVENT_LOST_CARDS ||
         type == WORLD_EVENT_STAR_FISHING || type == WORLD_EVENT_HIDDEN_GROVE)) {
        weight += 170;
    } else if (pet->path == PET_PATH_BATTLE &&
               (type == WORLD_EVENT_RIVAL || type == WORLD_EVENT_CLOUD_TRIAL ||
                type == WORLD_EVENT_BURIED_MAP ||
                type == WORLD_EVENT_ANCIENT_BOSS)) {
        weight += 170;
    } else if (pet->path == PET_PATH_BALANCED) {
        weight += 30;
    }

    int energy = pet->profile.personality.energy;
    int perception = pet->profile.personality.perception;
    int decision = pet->profile.personality.decision;
    int lifestyle = pet->profile.personality.lifestyle;
    bool social = type == WORLD_EVENT_STRAY_EGG ||
                  type == WORLD_EVENT_LOST_CARDS ||
                  type == WORLD_EVENT_MUSIC_FESTIVAL;
    bool adventurous = type == WORLD_EVENT_CLOUD_TRIAL ||
                       type == WORLD_EVENT_HIDDEN_GROVE ||
                       type == WORLD_EVENT_BURIED_MAP;
    bool tactical = type == WORLD_EVENT_RIVAL ||
                    type == WORLD_EVENT_BURIED_MAP ||
                    type == WORLD_EVENT_ANCIENT_BOSS;
    if (social && energy > 0) {
        weight += (uint16_t)(energy / 4);
    }
    if (social && decision > 0) {
        weight += (uint16_t)(decision / 5);
    }
    if (adventurous && perception > 0) {
        weight += (uint16_t)(perception / 4);
    }
    if (tactical && decision < 0) {
        weight += (uint16_t)(-decision / 4);
    }
    if (tactical && lifestyle < 0) {
        weight += (uint16_t)(-lifestyle / 6);
    }

    if (pet->hunger < 350 && type == WORLD_EVENT_SNACK_RAIN) {
        weight += 220;
    }
    if (pet->happiness > 700 && type == WORLD_EVENT_MUSIC_FESTIVAL) {
        weight += 120;
    }
    if (pet->strength > 500 &&
        (type == WORLD_EVENT_RIVAL || type == WORLD_EVENT_ANCIENT_BOSS)) {
        weight += 140;
    }
    if (pet->energy > 750 && type == WORLD_EVENT_CLOUD_TRIAL) {
        weight += 100;
    }
    if (pet->discipline > 550 && type == WORLD_EVENT_HIDDEN_GROVE) {
        weight += 130;
    }
    if (weather != NULL) {
        if (weather->condition == WEATHER_RAIN &&
            (type == WORLD_EVENT_STAR_FISHING ||
             type == WORLD_EVENT_STORM)) {
            weight += 180;
        } else if (weather->condition == WEATHER_STORM &&
                   type == WORLD_EVENT_STORM) {
            weight += 320;
        } else if (weather->condition == WEATHER_SNOW &&
                   (type == WORLD_EVENT_SNOW_SPIRIT ||
                    type == WORLD_EVENT_STRAY_EGG)) {
            weight += 180;
        } else if (weather->condition == WEATHER_CLEAR &&
                   (type == WORLD_EVENT_SPRING_PICNIC ||
                    type == WORLD_EVENT_FIREFLY_NIGHT)) {
            weight += 190;
        }
    }
    if (ai_category_for_event(type) == ai_category) {
        weight = (uint16_t)(weight + weight / 2u + 50u);
    }
    return weight;
}

static world_event_type_t choose_event(world_event_manager_t *manager,
                                       const pet_state_t *pet,
                                       const weather_state_t *weather,
                                       uint32_t now_ms)
{
    pet_ai_decision_t ai = pet_ai_decide(pet, weather, now_ms);
    manager->seed = manager->seed * 1664525u + 1013904223u;
    uint32_t total_weight = 0;
    for (uint8_t type = 0; type < WORLD_EVENT_COUNT; ++type) {
        if (event_allowed((world_event_type_t)type, pet, weather)) {
            total_weight +=
                event_weight((world_event_type_t)type, pet, weather,
                             ai.event_category);
        }
    }
    if (total_weight == 0) {
        return WORLD_EVENT_LOST_CARDS;
    }

    uint32_t roll = (manager->seed >> 8) % total_weight;
    for (uint8_t type = 0; type < WORLD_EVENT_COUNT; ++type) {
        if (!event_allowed((world_event_type_t)type, pet, weather)) {
            continue;
        }
        uint16_t weight =
            event_weight((world_event_type_t)type, pet, weather,
                         ai.event_category);
        if (roll < weight) {
            return (world_event_type_t)type;
        }
        roll -= weight;
    }
    return WORLD_EVENT_LOST_CARDS;
}

bool world_event_update(world_event_manager_t *manager, uint32_t now_ms,
                        const pet_state_t *pet,
                        const weather_state_t *weather, bool allowed)
{
    if (manager == NULL || manager->active || !allowed ||
        (int32_t)(now_ms - manager->next_event_ms) < 0) {
        return false;
    }
    manager->type = choose_event(manager, pet, weather, now_ms);
    manager->offer_started_ms = now_ms;
    manager->offer_deadline_ms = now_ms + 25000u;
    manager->active = true;
    return true;
}

static void schedule_next(world_event_manager_t *manager, uint32_t now_ms)
{
    manager->active = false;
    manager->next_event_ms = now_ms + next_delay(&manager->seed, false);
}

world_event_outcome_t world_event_accept(world_event_manager_t *manager,
                                         pet_state_t *pet, uint32_t now_ms,
                                         const char **toast)
{
    if (manager == NULL || pet == NULL || !manager->active) {
        return WORLD_EVENT_OUTCOME_NONE;
    }
    world_event_type_t type = manager->type;
    schedule_next(manager, now_ms);
    *toast = i18n_text(I18N_ACCEPT);
    return world_event_outcome_for_type(type);
}

const char *world_event_reject(world_event_manager_t *manager, pet_state_t *pet,
                               uint32_t now_ms)
{
    if (manager == NULL || pet == NULL || !manager->active) {
        return "";
    }
    world_event_type_t type = manager->type;
    schedule_next(manager, now_ms);
    if (type == WORLD_EVENT_STORM) {
        pet->hygiene = clamp_stat((int)pet->hygiene - 180);
        pet->happiness = clamp_stat((int)pet->happiness - 100);
        pet->health = clamp_stat((int)pet->health - 35);
        return i18n_text(I18N_SICK);
    }
    return i18n_text(I18N_REJECT);
}

const char *world_event_title(world_event_type_t type)
{
    if (type >= WORLD_EVENT_COUNT) {
        return "";
    }
    return i18n_language() == APP_LANGUAGE_ZH ? s_titles_zh[type] : s_titles_en[type];
}

const char *world_event_description(world_event_type_t type)
{
    if (type >= WORLD_EVENT_COUNT) {
        return "";
    }
    return i18n_language() == APP_LANGUAGE_ZH ? s_desc_zh[type] : s_desc_en[type];
}

const char *world_event_result_text(world_event_type_t type, bool accepted)
{
    if (!accepted) {
        return i18n_language() == APP_LANGUAGE_ZH
                   ? "机会已经错过了。\n继续照顾宝宝吧。"
                   : "The opportunity has passed.\nReturn to caring for your pet.";
    }
    if (type >= WORLD_EVENT_COUNT) {
        return "";
    }
    return i18n_language() == APP_LANGUAGE_ZH ? s_result_zh[type] : s_result_en[type];
}

int world_event_add_completion_reward(world_event_type_t type,
                                      const game_result_t *result,
                                      pet_game_reward_t *reward)
{
    if (type >= WORLD_EVENT_COUNT || result == NULL || reward == NULL ||
        (result->score <= 0 && !result->victory)) {
        return 0;
    }

    int coin_bonus = 5;
    if (result->victory) {
        coin_bonus += 5;
    }
    if (result->score > 0) {
        int performance_bonus = result->score / 120;
        coin_bonus += performance_bonus > 10 ? 10 : performance_bonus;
    }

    switch (type) {
    case WORLD_EVENT_SNACK_RAIN:
        reward->happiness += 35;
        reward->health += 8;
        break;
    case WORLD_EVENT_STRAY_EGG:
    case WORLD_EVENT_LOST_CARDS:
        reward->happiness += 45;
        break;
    case WORLD_EVENT_RIVAL:
        reward->strength += 35;
        coin_bonus += 8;
        break;
    case WORLD_EVENT_MUSIC_FESTIVAL:
        reward->happiness += 65;
        coin_bonus += 6;
        break;
    case WORLD_EVENT_TREASURE_MAP:
        coin_bonus += 12;
        break;
    case WORLD_EVENT_CLOUD_TRIAL:
        reward->strength += 25;
        reward->health += 10;
        break;
    case WORLD_EVENT_STAR_FISHING:
        reward->happiness += 35;
        coin_bonus += 8;
        break;
    case WORLD_EVENT_BURIED_MAP:
        coin_bonus += 18;
        break;
    case WORLD_EVENT_HIDDEN_GROVE:
        reward->happiness += 50;
        coin_bonus += 6;
        break;
    case WORLD_EVENT_STORM:
        reward->health += 15;
        reward->happiness += 25;
        break;
    case WORLD_EVENT_MERCHANT:
        coin_bonus += 18;
        reward->health += 20;
        break;
    case WORLD_EVENT_ANCIENT_BOSS:
        reward->strength += 70;
        reward->happiness += 80;
        coin_bonus += 35;
        break;
    case WORLD_EVENT_SPRING_PICNIC:
        reward->happiness += 55;
        reward->health += 15;
        coin_bonus += 8;
        break;
    case WORLD_EVENT_FIREFLY_NIGHT:
        reward->happiness += 60;
        reward->energy += 20;
        coin_bonus += 10;
        break;
    case WORLD_EVENT_HARVEST_RACE:
        reward->strength += 30;
        reward->coins += 12;
        break;
    case WORLD_EVENT_SNOW_SPIRIT:
        reward->happiness += 45;
        reward->strength += 20;
        coin_bonus += 12;
        break;
    default:
        break;
    }

    reward->coins += coin_bonus;
    reward->score += result->victory ? 500 : 150;
    return coin_bonus;
}

uint32_t world_event_remaining_ms(const world_event_manager_t *manager, uint32_t now_ms)
{
    if (manager == NULL || !manager->active ||
        (int32_t)(manager->offer_deadline_ms - now_ms) <= 0) {
        return 0;
    }
    return manager->offer_deadline_ms - now_ms;
}
