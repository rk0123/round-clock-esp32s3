#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int score;
    int coins;
    int happiness;
    int energy;
    int strength;
    int health;
    int seeds;
    uint32_t seed_mask[10];
    bool victory;
} game_result_t;
