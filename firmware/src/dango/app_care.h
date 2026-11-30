#pragma once

#include <stdbool.h>

#include "input.h"

bool app_care_open_feed(void);
bool app_care_open_clean(void);
void app_care_handle_feed(const input_event_t *event);
void app_care_handle_clean(const input_event_t *event);
void app_care_update_animation(void);
