#pragma once

#include <stdbool.h>
#include <stdint.h>

void battery_guard_reset(void);
uint8_t battery_guard_note_low_warning(uint8_t percent);
bool battery_guard_shutdown_due(void);
