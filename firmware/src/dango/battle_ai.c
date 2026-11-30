#include "battle_ai.h"

#include <stddef.h>

#include "battle_ai_model.h"

static float ratio(uint16_t value, uint16_t maximum)
{
    return maximum == 0 ? 0.0f : (float)value / maximum;
}

battle_ai_action_t battle_ai_advise(const battle_ai_context_t *context)
{
    if (context == NULL) {
        return BATTLE_AI_ATTACK;
    }
    float input[BATTLE_AI_INPUT_COUNT] = {
        ratio(context->player_hp, context->player_max_hp),
        ratio(context->player_mana, context->player_max_mana),
        ratio(context->enemy_hp, context->enemy_max_hp),
        context->boss_charge ? 1.0f : 0.0f,
        context->boss_battle ? 1.0f : 0.0f,
        (float)context->boss_phase / 3.0f,
        (float)context->player_atb / 1000.0f,
        (float)context->enemy_atb / 1000.0f,
        context->potions > 0 ? 1.0f : 0.0f,
        context->ethers > 0 ? 1.0f : 0.0f,
        context->can_skill ? 1.0f : 0.0f,
        (float)(context->turn > 20u ? 20u : context->turn) / 20.0f,
    };
    float hidden[BATTLE_AI_HIDDEN_COUNT];
    for (uint8_t h = 0; h < BATTLE_AI_HIDDEN_COUNT; ++h) {
        float sum = BATTLE_AI_B1[h];
        for (uint8_t i = 0; i < BATTLE_AI_INPUT_COUNT; ++i) {
            sum += input[i] * BATTLE_AI_W1[i][h];
        }
        hidden[h] = sum > 0.0f ? sum : 0.0f;
    }

    battle_ai_action_t best = BATTLE_AI_ATTACK;
    float best_score = -1.0e30f;
    for (uint8_t action = 0; action < BATTLE_AI_ACTION_COUNT; ++action) {
        float score = BATTLE_AI_B2[action];
        for (uint8_t h = 0; h < BATTLE_AI_HIDDEN_COUNT; ++h) {
            score += hidden[h] * BATTLE_AI_W2[h][action];
        }
        if (score > best_score) {
            best_score = score;
            best = (battle_ai_action_t)action;
        }
    }
    return best;
}

const char *battle_ai_action_name(battle_ai_action_t action)
{
    static const char *const names[BATTLE_AI_ACTION_COUNT] = {
        "ATTACK", "SKILL", "ITEM", "GUARD", "ESCAPE",
    };
    return action < BATTLE_AI_ACTION_COUNT ? names[action] : "ATTACK";
}
