#include "divination.h"

#include <stddef.h>
#include <string.h>
#include <time.h>

#include "i18n.h"

#define DIVINATION_MIN_VALID_EPOCH 1700000000u
#define DIVINATION_CLOCK_TOLERANCE 300u

static uint32_t mix_seed(uint32_t value)
{
    value += 0x9E3779B9u;
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value != 0 ? value : 0x44564931u;
}

static bool clock_rollback(const divination_state_t *state, uint32_t epoch)
{
    return state->clock_high_water > DIVINATION_CLOCK_TOLERANCE &&
           epoch + DIVINATION_CLOCK_TOLERANCE < state->clock_high_water;
}

#if !DIVINATION_UNLIMITED_MODE_ENABLED
static bool next_day_allowed(uint32_t last_day, uint32_t epoch,
                             uint32_t day_key,
                             const divination_state_t *state)
{
    return epoch >= DIVINATION_MIN_VALID_EPOCH &&
           day_key != 0 && day_key != last_day &&
           (last_day == 0 || day_key > last_day) &&
           !clock_rollback(state, epoch);
}
#endif

static void mark_official(divination_state_t *state, uint32_t epoch)
{
    if (epoch > state->clock_high_water) {
        state->clock_high_water = epoch;
    }
}

void divination_state_default(divination_state_t *state)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

bool divination_state_valid(const divination_state_t *state)
{
    if (state == NULL ||
        state->draw_fortune >= DIVINATION_FORTUNE_COUNT ||
        state->draw_focus >= DIVINATION_FOCUS_COUNT ||
        state->hex_focus >= DIVINATION_FOCUS_COUNT ||
        state->hex_number > 64u ||
        state->dice_free_used > DIVINATION_DICE_FREE_ROLLS ||
        (state->draw_day != 0 &&
         (state->draw_lucky_number < 1u ||
          state->draw_lucky_number > 9u))) {
        return false;
    }
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        if (state->hex_values[i] != 0 &&
            (state->hex_values[i] < 6u || state->hex_values[i] > 9u)) {
            return false;
        }
    }
    for (uint8_t i = 0; i < DIVINATION_DICE_COUNT; ++i) {
        if (state->dice_values[i] > 6u) {
            return false;
        }
    }
    return true;
}

uint32_t divination_day_key_from_tm(const struct tm *local_time)
{
    if (local_time == NULL) {
        return 0;
    }
    return (uint32_t)(local_time->tm_year + 1900) * 512u +
           (uint32_t)(local_time->tm_mon + 1) * 32u +
           (uint32_t)local_time->tm_mday;
}

void divination_session_reset(divination_session_t *session)
{
    if (session != NULL) {
        memset(session, 0, sizeof(*session));
    }
}

bool divination_draw_available(const divination_state_t *state,
                               uint32_t epoch, uint32_t day_key)
{
#if DIVINATION_UNLIMITED_MODE_ENABLED
    return state != NULL && epoch >= DIVINATION_MIN_VALID_EPOCH &&
           day_key != 0 && !clock_rollback(state, epoch);
#else
    return state != NULL &&
           next_day_allowed(state->draw_day, epoch, day_key, state);
#endif
}

bool divination_hex_available(const divination_state_t *state,
                              uint32_t epoch, uint32_t day_key)
{
#if DIVINATION_UNLIMITED_MODE_ENABLED
    return state != NULL && epoch >= DIVINATION_MIN_VALID_EPOCH &&
           day_key != 0 && !clock_rollback(state, epoch);
#else
    return state != NULL &&
           next_day_allowed(state->hex_day, epoch, day_key, state);
#endif
}

uint8_t divination_dice_free_remaining(const divination_state_t *state,
                                       uint32_t epoch, uint32_t day_key)
{
    if (state == NULL || epoch < DIVINATION_MIN_VALID_EPOCH ||
        day_key == 0 || clock_rollback(state, epoch)) {
        return 0;
    }
    if (state->dice_day != day_key) {
        return DIVINATION_DICE_FREE_ROLLS;
    }
    return state->dice_free_used >= DIVINATION_DICE_FREE_ROLLS
               ? 0
               : (uint8_t)(DIVINATION_DICE_FREE_ROLLS -
                           state->dice_free_used);
}

bool divination_dice_can_roll(const divination_state_t *state,
                              uint32_t epoch, uint32_t day_key)
{
    return state != NULL && epoch >= DIVINATION_MIN_VALID_EPOCH &&
           day_key != 0 && !clock_rollback(state, epoch) &&
           (state->dice_day == 0 || day_key >= state->dice_day);
}

divination_dice_outcome_t divination_dice_outcome(uint8_t sum)
{
    if (sum >= DIVINATION_DICE_SMALL_MIN && sum < DIVINATION_DICE_BIG_MIN) {
        return DIVINATION_DICE_OUTCOME_SMALL;
    }
    if (sum >= DIVINATION_DICE_BIG_MIN &&
        sum <= DIVINATION_DICE_BIG_MAX) {
        return DIVINATION_DICE_OUTCOME_BIG;
    }
    return DIVINATION_DICE_OUTCOME_REROLL;
}

bool divination_dice_reroll_pending(const divination_state_t *state,
                                    uint32_t day_key)
{
    if (state == NULL || day_key == 0 || state->dice_day != day_key ||
        state->dice_values[0] == 0 || state->dice_values[1] == 0 ||
        state->dice_values[2] == 0) {
        return false;
    }
    uint8_t sum = (uint8_t)(state->dice_values[0] +
                            state->dice_values[1] +
                            state->dice_values[2]);
    return divination_dice_outcome(sum) == DIVINATION_DICE_OUTCOME_REROLL;
}

bool divination_sync_day(divination_state_t *state, uint32_t epoch,
                         uint32_t day_key)
{
    if (!divination_dice_can_roll(state, epoch, day_key) ||
        state->dice_day == day_key) {
        return false;
    }
    state->dice_day = day_key;
    state->dice_free_used = 0;
    state->dice_values[0] = 0;
    state->dice_values[1] = 0;
    state->dice_values[2] = 0;
    return true;
}

uint32_t divination_result_seed(uint32_t pet_seed, uint32_t epoch,
                                uint32_t day_key, uint8_t method)
{
    return mix_seed(pet_seed ^ epoch ^
                    (day_key * 0x9E3779B9u) ^
                    ((uint32_t)method * 0x85EBCA6Bu));
}

bool divination_perform_draw(divination_state_t *state, uint32_t seed,
                             uint32_t epoch, uint32_t day_key)
{
    uint32_t value = mix_seed(seed);
    uint8_t focus =
        (uint8_t)((value >> 8) % DIVINATION_FOCUS_COUNT);
    return divination_perform_draw_focused(
        state, seed, focus, epoch, day_key);
}

bool divination_perform_draw_focused(divination_state_t *state, uint32_t seed,
                                     uint8_t focus, uint32_t epoch,
                                     uint32_t day_key)
{
    if (!divination_draw_available(state, epoch, day_key) ||
        focus >= DIVINATION_FOCUS_COUNT) {
        return false;
    }
    uint32_t value = mix_seed(seed);
    state->draw_day = day_key;
    state->draw_epoch = epoch;
    state->draw_fortune = (uint8_t)(value % DIVINATION_FORTUNE_COUNT);
    state->draw_focus = focus;
    state->draw_lucky_number = (uint8_t)((value >> 16) % 9u + 1u);
    if (state->draw_count < UINT16_MAX) {
        ++state->draw_count;
    }
    mark_official(state, epoch);
    return true;
}

static uint8_t trigram_code(const uint8_t values[DIVINATION_HEX_LINES],
                            uint8_t first)
{
    uint8_t bits = 0;
    for (uint8_t i = 0; i < 3; ++i) {
        if (values[first + i] == 7u || values[first + i] == 9u) {
            bits |= (uint8_t)(1u << i);
        }
    }
    static const uint8_t code_for_bits[8] = {7, 6, 5, 4, 3, 2, 1, 0};
    return code_for_bits[bits & 7u];
}

static uint8_t hexagram_number_for_values(
    const uint8_t values[DIVINATION_HEX_LINES])
{
    static const uint8_t king_wen[8][8] = {
        {1, 10, 13, 25, 44, 6, 33, 12},
        {43, 58, 49, 17, 28, 47, 31, 45},
        {14, 38, 30, 21, 50, 64, 56, 35},
        {34, 54, 55, 51, 32, 40, 62, 16},
        {9, 61, 37, 42, 57, 59, 53, 20},
        {5, 60, 63, 3, 48, 29, 39, 8},
        {26, 41, 22, 27, 18, 4, 52, 23},
        {11, 19, 36, 24, 46, 7, 15, 2},
    };
    uint8_t lower = trigram_code(values, 0);
    uint8_t upper = trigram_code(values, 3);
    return king_wen[upper & 7u][lower & 7u];
}

uint8_t divination_hexagram_changed_number(
    const uint8_t values[DIVINATION_HEX_LINES])
{
    if (values == NULL) {
        return 0;
    }
    uint8_t changed[DIVINATION_HEX_LINES];
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        changed[i] = values[i] == 6u ? 7u :
                     values[i] == 9u ? 8u : values[i];
    }
    return hexagram_number_for_values(changed);
}

uint8_t divination_first_changing_line(
    const uint8_t values[DIVINATION_HEX_LINES])
{
    if (values == NULL) {
        return UINT8_MAX;
    }
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        if (values[i] == 6u || values[i] == 9u) {
            return i;
        }
    }
    return UINT8_MAX;
}

void divination_reading_plan(
    const uint8_t values[DIVINATION_HEX_LINES],
    divination_reading_plan_t *plan)
{
    if (values == NULL || plan == NULL) {
        return;
    }
    memset(plan, 0, sizeof(*plan));
    uint8_t moving_indices[2];
    uint8_t static_indices[2];
    uint8_t moving_count = 0;
    uint8_t static_count = 0;
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        bool moving = values[i] == 6u || values[i] == 9u;
        if (moving && moving_count < 2) {
            moving_indices[moving_count] = i;
        }
        if (!moving && static_count < 2) {
            static_indices[static_count] = i;
        }
        if (moving) {
            ++moving_count;
        } else {
            ++static_count;
        }
    }
    plan->moving_count = moving_count;
    uint8_t primary_number = hexagram_number_for_values(values);
    if (moving_count == 0) {
        plan->reference_count = 1;
        plan->references[0].kind =
            DIVINATION_REFERENCE_PRIMARY_JUDGMENT;
    } else if (moving_count == 1) {
        plan->reference_count = 1;
        plan->references[0] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_PRIMARY_LINE,
            .line_index = moving_indices[0],
        };
    } else if (moving_count == 2) {
        plan->reference_count = 2;
        plan->references[0] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_PRIMARY_LINE,
            .line_index = moving_indices[1],
        };
        plan->references[1] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_PRIMARY_LINE,
            .line_index = moving_indices[0],
        };
    } else if (moving_count == 3) {
        plan->reference_count = 2;
        plan->references[0].kind =
            DIVINATION_REFERENCE_PRIMARY_JUDGMENT;
        plan->references[1].kind =
            DIVINATION_REFERENCE_CHANGED_JUDGMENT;
    } else if (moving_count == 4) {
        plan->reference_count = 2;
        plan->references[0] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_CHANGED_LINE,
            .line_index = static_indices[0],
        };
        plan->references[1] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_CHANGED_LINE,
            .line_index = static_indices[1],
        };
    } else if (moving_count == 5) {
        plan->reference_count = 1;
        plan->references[0] = (divination_reference_t){
            .kind = DIVINATION_REFERENCE_CHANGED_LINE,
            .line_index = static_indices[0],
        };
    } else {
        plan->reference_count = 1;
        plan->references[0].kind =
            primary_number == 1u || primary_number == 2u
                ? DIVINATION_REFERENCE_SPECIAL_USE
                : DIVINATION_REFERENCE_CHANGED_JUDGMENT;
    }
}

static bool reading_reference_is_changed(uint8_t kind)
{
    return kind == DIVINATION_REFERENCE_CHANGED_JUDGMENT ||
           kind == DIVINATION_REFERENCE_CHANGED_LINE;
}

uint8_t divination_reading_side_reference_count(
    const divination_reading_plan_t *plan, bool changed)
{
    if (plan == NULL) {
        return 0;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < plan->reference_count; ++i) {
        if (reading_reference_is_changed(plan->references[i].kind) ==
            changed) {
            ++count;
        }
    }
    return count;
}

const divination_reference_t *divination_reading_side_reference(
    const divination_reading_plan_t *plan, bool changed, uint8_t index)
{
    if (plan == NULL) {
        return NULL;
    }
    uint8_t found = 0;
    for (uint8_t i = 0; i < plan->reference_count; ++i) {
        const divination_reference_t *reference = &plan->references[i];
        if (reading_reference_is_changed(reference->kind) != changed) {
            continue;
        }
        if (found == index) {
            return reference;
        }
        ++found;
    }
    return NULL;
}

const char *divination_hexagram_use_text(uint8_t number)
{
    if (number == 1u) {
        return "用九：见群龙无首，吉。";
    }
    if (number == 2u) {
        return "用六：利永贞。";
    }
    return "";
}

const char *divination_hexagram_use_translation(uint8_t number)
{
    if (number == 1u) {
        return "群龙出现但不争为首，吉祥。";
    }
    if (number == 2u) {
        return "适宜永久坚持正道。";
    }
    return "";
}

bool divination_commit_hexagram(divination_state_t *state,
                                const uint8_t values[DIVINATION_HEX_LINES],
                                uint8_t focus, uint32_t epoch,
                                uint32_t day_key)
{
    if (!divination_hex_available(state, epoch, day_key) ||
        values == NULL || focus >= DIVINATION_FOCUS_COUNT) {
        return false;
    }
    state->hex_day = day_key;
    state->hex_epoch = epoch;
    state->hex_number = hexagram_number_for_values(values);
    state->hex_focus = focus;
    memcpy(state->hex_values, values, sizeof(state->hex_values));
    if (state->hex_count < UINT16_MAX) {
        ++state->hex_count;
    }
    mark_official(state, epoch);
    return true;
}

bool divination_roll_dice(divination_state_t *state, uint32_t seed,
                          uint32_t epoch, uint32_t day_key,
                          bool *paid)
{
    if (!divination_dice_can_roll(state, epoch, day_key)) {
        return false;
    }
    bool free_reroll =
        divination_dice_reroll_pending(state, day_key);
    if (state->dice_day != day_key) {
        state->dice_day = day_key;
        state->dice_free_used = 0;
        memset(state->dice_values, 0, sizeof(state->dice_values));
    }
    bool use_paid = !free_reroll &&
                    state->dice_free_used >= DIVINATION_DICE_FREE_ROLLS;
    uint32_t value = mix_seed(seed);
    state->dice_values[0] = (uint8_t)(value % 6u + 1u);
    state->dice_values[1] = (uint8_t)((value >> 8) % 6u + 1u);
    state->dice_values[2] = (uint8_t)((value >> 16) % 6u + 1u);
    state->dice_epoch = epoch;
    if (!free_reroll && !use_paid &&
        state->dice_free_used < DIVINATION_DICE_FREE_ROLLS) {
        ++state->dice_free_used;
    }
    if (state->dice_count < UINT16_MAX) {
        ++state->dice_count;
    }
    mark_official(state, epoch);
    if (paid != NULL) {
        *paid = use_paid;
    }
    return true;
}

static const char *pick_bilingual(const char *zh, const char *en)
{
    return i18n_language() == APP_LANGUAGE_ZH ? zh : en;
}

const char *divination_fortune_name(uint8_t fortune)
{
    static const char *const zh[DIVINATION_FORTUNE_COUNT] = {
        "大吉", "吉", "中吉", "小吉", "平", "小凶", "凶",
    };
    static const char *const en[DIVINATION_FORTUNE_COUNT] = {
        "GREAT", "FORTUNE", "GOOD", "SMALL LUCK",
        "NEUTRAL", "CAUTION", "MISFORTUNE",
    };
    if (fortune >= DIVINATION_FORTUNE_COUNT) {
        fortune = DIVINATION_FORTUNE_COUNT - 1u;
    }
    return pick_bilingual(zh[fortune], en[fortune]);
}

const char *divination_focus_name(uint8_t focus)
{
    static const char *const zh[DIVINATION_FOCUS_COUNT] = {
        "情绪与关系", "工作与学习", "决策与行动", "沟通表达",
        "金钱与消费", "居家整理", "健康作息", "出行安全",
        "创意与学习", "压力调节", "长期规划", "休闲恢复",
        "姻缘情感",
    };
    static const char *const en[DIVINATION_FOCUS_COUNT] = {
        "RELATIONSHIP", "WORK & STUDY", "DECISION", "COMMUNICATION",
        "MONEY", "HOME", "DAILY ROUTINE", "TRAVEL SAFETY",
        "CREATIVITY", "STRESS", "LONG-TERM PLAN", "RECOVERY",
        "ROMANCE",
    };
    if (focus >= DIVINATION_FOCUS_COUNT) {
        focus = 0;
    }
    return pick_bilingual(zh[focus], en[focus]);
}

const char *divination_fortune_guidance(uint8_t fortune)
{
    static const char *const zh[DIVINATION_FORTUNE_COUNT] = {
        "可以主动一些，把握今天最清楚的机会。",
        "适合稳步推进，优先完成重要事项。",
        "保持节奏，完成一件关键小事即可。",
        "小进展也值得保留，不必追求大跃迁。",
        "按常规安排，先观察反馈再调整。",
        "减少高风险决定，先确认信息和边界。",
        "先守住基本状态，暂停不必要的冒险。",
    };
    static const char *const en[DIVINATION_FORTUNE_COUNT] = {
        "Act a little more; take today's clearest chance.",
        "Advance steadily and prioritize what matters.",
        "Keep rhythm; finish one key small task.",
        "Small progress counts; no need for a leap.",
        "Follow the normal plan and observe feedback.",
        "Reduce risky decisions; check facts and limits.",
        "Protect the basics and pause unnecessary risk.",
    };
    if (fortune >= DIVINATION_FORTUNE_COUNT) {
        fortune = DIVINATION_FORTUNE_COUNT - 1u;
    }
    return pick_bilingual(zh[fortune], en[fortune]);
}

const char *divination_life_advice(uint8_t focus)
{
    static const char *const zh[DIVINATION_FOCUS_COUNT] = {
        "先表达感受，再确认事实；听完对方后再回应。",
        "先完成最费脑的任务，再集中处理消息。",
        "列出两个可执行选项，先试成本较低的那个。",
        "重要沟通先说结论，再补充原因和边界。",
        "先检查预算和必要性，避免情绪化消费。",
        "先清理一个区域，完成后再扩大范围。",
        "优先规律吃饭、喝水、活动和睡眠，不替代医疗建议。",
        "确认路线、时间和天气，并保留备用方案。",
        "先做小样并快速修改，不要一次追求完美。",
        "减少同时进行的任务，先恢复注意力和节奏。",
        "把长期目标拆成本周可以验证的一步。",
        "安排一段不被打扰的休息，不把空闲继续塞满。",
        "先确认彼此的真实需求与边界，真诚表达，不用猜测代替沟通。",
    };
    static const char *const en[DIVINATION_FOCUS_COUNT] = {
        "Name feelings, check facts, and listen before replying.",
        "Do the hardest thinking first; batch messages later.",
        "List two options and test the cheaper one first.",
        "State the conclusion, then reasons and boundaries.",
        "Check budget and necessity; avoid emotional spending.",
        "Clear one small area before expanding the task.",
        "Keep meals, water, movement, and sleep regular.",
        "Check route, time, and weather; keep a backup plan.",
        "Make a rough draft and iterate; don't demand perfection.",
        "Reduce parallel tasks and restore attention first.",
        "Split a long goal into one testable step this week.",
        "Reserve undisturbed recovery time; don't fill every gap.",
        "Clarify needs and boundaries; communicate instead of guessing.",
    };
    if (focus >= DIVINATION_FOCUS_COUNT) {
        focus = 0;
    }
    return pick_bilingual(zh[focus], en[focus]);
}

const char *divination_pet_message(uint8_t focus)
{
    static const char *const zh[DIVINATION_FOCUS_COUNT] = {
        "团子安静听你说完。",
        "团子把小球推到桌边。",
        "团子在两个玩具间认真选择。",
        "团子认真看着你表达。",
        "团子把珍藏的小石头收好。",
        "团子把窝边整理整齐。",
        "团子提醒你先喝水休息。",
        "团子把旅行包推到你脚边。",
        "团子叼来一张空白小卡片。",
        "团子靠着你慢慢呼吸。",
        "团子在地图上踩出小目标。",
        "团子铺好被子等你休息。",
        "团子把两颗小星星轻轻放在一起。",
    };
    static const char *const en[DIVINATION_FOCUS_COUNT] = {
        "Dango listens quietly.",
        "Dango pushes a ball beside your desk.",
        "Dango studies two toys carefully.",
        "Dango watches you speak.",
        "Dango puts a small stone away.",
        "Dango tidies its little nest.",
        "Dango reminds you to drink and rest.",
        "Dango brings your travel bag.",
        "Dango offers a blank little card.",
        "Dango breathes slowly beside you.",
        "Dango marks one tiny goal on a map.",
        "Dango prepares the blanket for rest.",
        "Dango places two little stars together.",
    };
    if (focus >= DIVINATION_FOCUS_COUNT) {
        focus = 0;
    }
    return pick_bilingual(zh[focus], en[focus]);
}

const char *divination_hexagram_name(uint8_t number)
{
    static const char *const zh[64] = {
        "乾为天", "坤为地", "水雷屯", "山水蒙", "水天需", "天水讼",
        "地水师", "水地比", "风天小畜", "天泽履", "地天泰", "天地否",
        "天火同人", "火天大有", "地山谦", "雷地豫",
        "泽雷随", "山风蛊", "地泽临", "风地观", "火雷噬嗑", "山火贲",
        "山地剥", "地雷复", "天雷无妄", "山天大畜", "山雷颐", "泽风大过",
        "坎为水", "离为火", "泽山咸", "雷风恒",
        "天山遁", "雷天大壮", "火地晋", "地火明夷",
        "风火家人", "火泽睽", "水山蹇", "雷水解",
        "山泽损", "风雷益", "泽天夬", "天风姤",
        "泽地萃", "地风升", "泽水困", "水风井",
        "泽火革", "火风鼎", "震为雷", "艮为山",
        "风山渐", "雷泽归妹", "雷火丰", "火山旅",
        "巽为风", "兑为泽", "风水涣", "水泽节",
        "风泽中孚", "雷山小过", "水火既济", "火水未济",
    };
    static const char *const en[64] = {
        "THE CREATIVE", "THE RECEPTIVE", "DIFFICULTY", "YOUTHFUL FOLLY",
        "WAITING", "CONFLICT", "THE ARMY", "HOLDING TOGETHER",
        "SMALL TAMING", "TREADING", "PEACE", "STANDSTILL",
        "FELLOWSHIP", "GREAT POSSESSION", "MODESTY", "ENTHUSIASM",
        "FOLLOWING", "REPAIR", "APPROACH", "CONTEMPLATION",
        "BITING THROUGH", "GRACE", "SPLITTING APART", "RETURN",
        "INNOCENCE", "GREAT TAMING", "NOURISHMENT", "GREAT EXCESS",
        "THE ABYSS", "RADIANCE", "INFLUENCE", "DURATION",
        "RETREAT", "GREAT POWER", "PROGRESS", "DARKENING",
        "THE FAMILY", "OPPOSITION", "OBSTRUCTION", "DELIVERANCE",
        "DECREASE", "INCREASE", "BREAKTHROUGH", "COMING TO MEET",
        "GATHERING", "ASCENDING", "OPPRESSION", "THE WELL",
        "REVOLUTION", "THE CAULDRON", "AROUSING", "KEEPING STILL",
        "DEVELOPMENT", "THE MARRYING MAIDEN", "ABUNDANCE", "THE WANDERER",
        "GENTLE WIND", "JOY", "DISPERSION", "LIMITATION",
        "INNER TRUTH", "SMALL EXCESS", "AFTER COMPLETION", "BEFORE COMPLETION",
    };
    if (number == 0 || number > 64u) {
        return "";
    }
    return pick_bilingual(zh[number - 1u], en[number - 1u]);
}

const char *divination_hexagram_line_name(uint8_t value)
{
    static const char *const zh[4] = {
        "老阴", "少阳", "少阴", "老阳",
    };
    static const char *const en[4] = {
        "OLD YIN", "YOUNG YANG", "YOUNG YIN", "OLD YANG",
    };
    if (value < 6u || value > 9u) {
        return "";
    }
    return pick_bilingual(zh[value - 6u], en[value - 6u]);
}

const char *divination_hexagram_line_title(uint8_t line_index,
                                           uint8_t value)
{
    static const char *const zh_yang[6] = {
        "初九", "九二", "九三", "九四", "九五", "上九",
    };
    static const char *const zh_yin[6] = {
        "初六", "六二", "六三", "六四", "六五", "上六",
    };
    static const char *const en_yang[6] = {
        "1Y", "2Y", "3Y", "4Y", "5Y", "6Y",
    };
    static const char *const en_yin[6] = {
        "1YIN", "2YIN", "3YIN", "4YIN", "5YIN", "6YIN",
    };
    if (line_index >= DIVINATION_HEX_LINES || value < 6u || value > 9u) {
        return "";
    }
    bool yang = value == 7u || value == 9u;
    return i18n_language() == APP_LANGUAGE_ZH
               ? (yang ? zh_yang[line_index] : zh_yin[line_index])
               : (yang ? en_yang[line_index] : en_yin[line_index]);
}

const char *divination_hexagram_advice(uint8_t number)
{
    static const char *const zh[64] = {
        "主动开局，明确目标，但别独断。",
        "先承接环境，耐心积累资源。",
        "起步多阻力，先解决眼前问题。",
        "信息不足，先学习再行动。",
        "时机未熟，准备并耐心等待。",
        "分歧明显，先求共识再推进。",
        "纪律与组织比冲动更重要。",
        "寻找可靠伙伴，彼此支持。",
        "力量尚小，适合积累小成果。",
        "谨慎前行，遵守边界和规则。",
        "上下顺畅，适合推进合作。",
        "沟通受阻，先保存实力。",
        "开放协作，公开目标更有利。",
        "资源充足，分享会带来更多。",
        "保持谦逊，稳中有升。",
        "适合启动计划，但别沉迷安逸。",
        "顺势调整，不必固执原方案。",
        "积弊需处理，先修补旧问题。",
        "机会正在接近，主动照顾关系。",
        "先观察全局，再决定站位。",
        "障碍要清理，明确规则最有效。",
        "重视表达与细节，但别只看外表。",
        "退守自保，停止继续消耗。",
        "适合重新开始，修正旧路线。",
        "保持真实，不做多余冒险。",
        "积累能力与资源，厚积薄发。",
        "先照顾基本状态，再谈进展。",
        "压力过重，必须调整结构。",
        "风险接连出现，谨慎重复检查。",
        "目标清晰，适合专注推进。",
        "真诚互动会产生共鸣。",
        "坚持长期节奏，比短期冲刺有效。",
        "暂时退让，为下次行动留空间。",
        "力量充足，但不可鲁莽。",
        "适合前进与展示成果。",
        "环境不利，保护锋芒与信息。",
        "先安顿内部，再处理外部事务。",
        "差异明显，寻找最小共识。",
        "路有阻碍，先停步重新选路。",
        "压力开始解除，适合收尾和释怀。",
        "适当舍弃，才能集中资源。",
        "适合投入与扩展，收益会增长。",
        "需要明确决断，但避免冲动发言。",
        "意外相遇要观察，不急于承诺。",
        "适合聚拢伙伴和资源。",
        "从小处稳步上升，别求跃迁。",
        "资源受限，先守住底线。",
        "稳定供给与长期维护最重要。",
        "旧办法失效，适合温和改革。",
        "更新工具与结构，孕育新成果。",
        "突发变化先稳住阵脚。",
        "暂停是有效行动，先止住波动。",
        "循序渐进，按阶段完成。",
        "关系和合作要明确边界。",
        "势头强盛，及时完成与收藏。",
        "人在途中，保持低调与机动。",
        "柔和渗透，持续沟通更有效。",
        "交流顺畅，适合表达与分享。",
        "化解隔阂，重建流动与信任。",
        "建立限制，克制会带来稳定。",
        "以真诚建立信任，表里一致。",
        "做小事可成，不宜越级冒进。",
        "事情已成形，重点是收尾与防复乱。",
        "尚未完成，最后一环仍需谨慎。",
    };
    static const char *const en[64] = {
        "Lead clearly, but do not act alone.",
        "Be receptive; gather resources patiently.",
        "Startup is rough; solve the nearest issue.",
        "Ask, learn, then act.",
        "Timing is not ready; prepare and wait.",
        "Seek common ground before pushing.",
        "Organization and discipline matter more.",
        "Find reliable companions and support.",
        "Small gains now; build momentum.",
        "Move carefully and respect boundaries.",
        "Cooperation flows; advance together.",
        "Communication is blocked; preserve energy.",
        "Share goals and work openly.",
        "Wealth is enough to share.",
        "Stay modest; steady progress follows.",
        "Start the plan, avoid complacency.",
        "Adapt to the flow; release fixed plans.",
        "Repair the old problem first.",
        "Care and opportunity are approaching.",
        "Observe the whole picture first.",
        "Clear obstacles with explicit rules.",
        "Mind expression and detail, not appearance.",
        "Withdraw and protect what remains.",
        "Restart, but change the old method.",
        "Stay truthful; avoid unnecessary risk.",
        "Accumulate skill and resources.",
        "Care for basics before progress.",
        "Pressure is too high; change structure.",
        "Danger repeats; check every step.",
        "Stay focused on the clear goal.",
        "Honest contact creates resonance.",
        "Keep a long rhythm, not a sprint.",
        "Step back to make room for later.",
        "Power is high; avoid recklessness.",
        "Advance and show results.",
        "Protect your edge in a dark climate.",
        "Stabilize home before outside work.",
        "Differences exist; find minimal agreement.",
        "Road blocked; pause and reroute.",
        "Pressure lifts; finish and release.",
        "Drop something to focus resources.",
        "Invest and expand; returns grow.",
        "Decide clearly, but avoid harsh words.",
        "Observe an unexpected encounter first.",
        "Gather allies and resources.",
        "Rise step by step.",
        "Limited resources; guard your bottom line.",
        "Maintain steady supply and care.",
        "Old methods fail; reform gently.",
        "Renew tools and structures.",
        "Stabilize after sudden change.",
        "Stopping is useful; settle the wave.",
        "Advance in clear stages.",
        "Define boundaries in partnership.",
        "Strong momentum; finish and preserve.",
        "Keep mobile and modest on the road.",
        "Gentle persistence improves communication.",
        "Share openly; joyful exchange.",
        "Dissolve distance and rebuild trust.",
        "Set limits; restraint brings stability.",
        "Build trust through sincerity.",
        "Small actions succeed; do not overreach.",
        "Finish well and prevent new disorder.",
        "Not complete yet; guard the final step.",
    };
    uint8_t index =
        number >= 1u && number <= 64u ? (uint8_t)(number - 1u) : 0;
    return pick_bilingual(zh[index], en[index]);
}

uint8_t divination_changing_line_count(
    const uint8_t values[DIVINATION_HEX_LINES])
{
    if (values == NULL) {
        return 0;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < DIVINATION_HEX_LINES; ++i) {
        if (values[i] == 6u || values[i] == 9u) {
            ++count;
        }
    }
    return count;
}

const char *divination_changing_line_advice(uint8_t count)
{
    static const char *const zh[7] = {
        "无变爻，按卦象主线稳定执行。",
        "一爻变，优先调整最明确的一处。",
        "二爻变，兼顾两种声音，取中道。",
        "三爻变，局面转折，重新确认目标。",
        "四爻变，减少动作，观察反馈。",
        "五爻变，主线将定，抓住关键一步。",
        "六爻皆变，旧局已尽，适合彻底重开。",
    };
    static const char *const en[7] = {
        "No moving lines; follow the main theme.",
        "One line moves; adjust the clearest issue.",
        "Two lines move; balance both voices.",
        "Three lines move; confirm the new goal.",
        "Four lines move; slow down and observe.",
        "Five lines move; take the decisive step.",
        "All six move; the old cycle is complete.",
    };
    return pick_bilingual(zh[count > 6u ? 6u : count],
                          en[count > 6u ? 6u : count]);
}

const char *divination_dice_advice(uint8_t sum)
{
    static const char *const zh[16] = {
        "先停下来，别急着开始新计划。",
        "整理环境，完成最小的一件事。",
        "照顾基本状态，耐心等待时机。",
        "适合沟通，先解决一个误会。",
        "稳步推进，不要一次做太多。",
        "保持节奏，今天适合收尾。",
        "平衡最重要，别忽略休息。",
        "状态不错，可以完成核心任务。",
        "适合学习与尝试新方法。",
        "行动力上升，推进重要计划。",
        "适合合作，听取伙伴意见。",
        "大胆表达，机会正在靠近。",
        "势头很强，记得留退路。",
        "适合挑战，但不要独断。",
        "收获在望，认真完成最后一环。",
        "全力完成，随后及时休息。",
    };
    static const char *const en[16] = {
        "Stop first; do not start a new plan.",
        "Tidy up and finish the smallest task.",
        "Care for basics and wait for timing.",
        "Talk first and clear one misunderstanding.",
        "Move steadily; do not take on too much.",
        "Keep rhythm; today is good for closure.",
        "Balance matters; do not skip rest.",
        "Good state; finish the core task.",
        "Learn and try a new method.",
        "Momentum rises; advance a key plan.",
        "Cooperate and listen to a partner.",
        "Speak boldly; an opportunity is near.",
        "Strong momentum; keep a safe exit.",
        "Take the challenge, but not alone.",
        "Reward is near; finish the last step.",
        "Give your best, then rest promptly.",
    };
    uint8_t index = sum < 3u ? 0 :
                    sum > 18u ? 15 :
                    (uint8_t)(sum - 3u);
    return pick_bilingual(zh[index], en[index]);
}
