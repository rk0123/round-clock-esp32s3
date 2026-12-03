#include "app_economy.h"

#include "app_config.h"

int app_scale_game_coin_reward(int coins)
{
    if (coins <= 0) {
        return 0;
    }
    int scaled =
        (coins * GAME_COIN_REWARD_PERCENT + 99) / 100;
    return scaled > 0 ? scaled : 1;
}

int app_scale_game_energy_cost(int energy_cost)
{
    if (energy_cost <= 0) {
        return 0;
    }
    int scaled =
        (energy_cost * GAME_SETTLEMENT_ENERGY_PERCENT + 50) / 100;
    return scaled > 0 ? scaled : 1;
}

int app_cap_game_coin_reward(int coins)
{
    return app_cap_game_coin_reward_to(
        coins, (int)GAME_COIN_REWARD_CAP);
}

int app_cap_game_coin_reward_to(int coins, int cap)
{
    if (coins <= 0) {
        return 0;
    }
    if (cap < 0) {
        cap = 0;
    }
    return coins < cap ? coins : cap;
}
