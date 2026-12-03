#include "ai_diary.h"

#include <stdio.h>

#include "i18n.h"
#include "pet_ai.h"

static const char *diary_opening(pet_ai_tone_t tone, bool chinese)
{
    static const char *const zh[PET_AI_TONE_COUNT] = {
        "今天心里亮晶晶的。",
        "今天过得很安静。",
        "今天一直想找你玩。",
        "今天有点累，但想和你说说话。",
    };
    static const char *const en[PET_AI_TONE_COUNT] = {
        "Bright and warm today.",
        "Quiet and cozy today.",
        "Play with me all day!",
        "Tired... let's talk.",
    };
    return tone < PET_AI_TONE_COUNT
               ? (chinese ? zh[tone] : en[tone])
               : (chinese ? zh[0] : en[0]);
}

void ai_diary_generate(const pet_state_t *pet,
                       const travel_state_t *travel,
                       const work_state_t *work,
                       const farm_state_t *farm,
                       const weather_state_t *weather,
                       uint32_t now_ms,
                       char *output, size_t output_size)
{
    if (pet == NULL || output == NULL || output_size == 0) {
        return;
    }
    bool chinese = i18n_language() == APP_LANGUAGE_ZH;
    pet_ai_decision_t ai = pet_ai_decide(pet, weather, now_ms);
    const pet_profile_t *profile = &pet->profile;
    uint8_t ready = farm != NULL ? farm_ready_count(farm) : 0;
    char activity[96];
    char special[96];
    char relationship[96];
    const char *closing;

    if (chinese) {
        snprintf(activity, sizeof(activity),
                 "吃饭%u 清洁%u 游戏%u",
                 profile->daily_feed, profile->daily_clean,
                 profile->daily_play);
        if (pet->sick || pet->frailty_seconds > 0) {
            snprintf(special, sizeof(special),
                     "不舒服，但我有乖乖休息。");
        } else if (travel != NULL && travel->active) {
            snprintf(special, sizeof(special),
                     "旅行中，看到了新风景。");
        } else if (work != NULL && work->status != WORK_STATUS_IDLE) {
            snprintf(special, sizeof(special),
                     "工作很顺利，还认识朋友。");
        } else if (ready > 0) {
            snprintf(special, sizeof(special),
                     "农场里有%u块地成熟了。", ready);
        } else {
            snprintf(special, sizeof(special),
                     "今天安静地陪着你。");
        }
        snprintf(relationship, sizeof(relationship),
                 "羁绊%u  金币%u", profile->bond, pet->coins);
        closing = profile->bond >= 500 ? "最喜欢和你待在一起。"
                                       : "明天也请多关照。";
    } else {
        snprintf(activity, sizeof(activity),
                 "Eat %u Clean %u Play %u",
                 profile->daily_feed, profile->daily_clean,
                 profile->daily_play);
        if (pet->sick || pet->frailty_seconds > 0) {
            snprintf(special, sizeof(special),
                     "I rested and feel better.");
        } else if (travel != NULL && travel->active) {
            snprintf(special, sizeof(special),
                     "New places on my trip.");
        } else if (work != NULL && work->status != WORK_STATUS_IDLE) {
            snprintf(special, sizeof(special),
                     "Work brought new friends.");
        } else if (ready > 0) {
            snprintf(special, sizeof(special),
                     "%u farm plots are ready.", ready);
        } else {
            snprintf(special, sizeof(special),
                     "I stayed quietly by you.");
        }
        snprintf(relationship, sizeof(relationship),
                 "Bond %u  Coins %u", profile->bond, pet->coins);
        closing = profile->bond >= 500 ? "I love staying with you."
                                       : "Tomorrow: stay together.";
    }
    snprintf(output, output_size, "%s\n%s\n%s\n%s\n%s",
             diary_opening(ai.tone, chinese), activity, special,
             relationship, closing);
}
