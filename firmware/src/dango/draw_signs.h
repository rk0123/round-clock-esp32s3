#pragma once

#include <stdint.h>

#define DIVINATION_SIGN_COUNT 36
#define DIVINATION_SIGN_LINES 4

typedef struct {
    uint8_t fortune;
    const char *name;
    const char *lines[DIVINATION_SIGN_LINES];
} draw_sign_t;

uint8_t draw_sign_pick(uint8_t fortune, uint8_t focus, uint8_t lucky);
const draw_sign_t *draw_sign_get(uint8_t number);
