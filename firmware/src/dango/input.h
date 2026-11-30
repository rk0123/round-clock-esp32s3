#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
    INPUT_KEY_UP = 0,
    INPUT_KEY_DOWN,
    INPUT_KEY_LEFT,
    INPUT_KEY_RIGHT,
    INPUT_KEY_A,
    INPUT_KEY_B,
    INPUT_KEY_SELECT,
    INPUT_KEY_START,
    INPUT_KEY_MENU,
    INPUT_KEY_OPTION,
    INPUT_KEY_COUNT,
} input_key_t;

typedef enum {
    INPUT_EVENT_PRESS = 0,
    INPUT_EVENT_LONG_PRESS,
    INPUT_EVENT_EXTENDED_LONG_PRESS,
    INPUT_EVENT_REPEAT,
} input_event_type_t;

typedef enum {
    INPUT_SOURCE_GPIO = 0,
    INPUT_SOURCE_OK,
    INPUT_SOURCE_CHORD,
} input_event_source_t;

typedef struct {
    input_key_t key;
    input_event_type_t type;
    uint32_t held_ms;
    input_event_source_t source;
} input_event_t;

esp_err_t input_init(void);
size_t input_poll(input_event_t *events, size_t max_events);
bool input_is_down(input_key_t key);
bool input_any_down(void);
const char *input_key_name(input_key_t key);
