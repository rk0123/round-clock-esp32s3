#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_sleep.h"

uint32_t power_take_elapsed_sleep_seconds(void);
esp_sleep_wakeup_cause_t power_wakeup_cause(void);
void power_enter_deep_sleep(void) __attribute__((noreturn));
void power_enter_maintenance_sleep(void) __attribute__((noreturn));
void power_software_off(void) __attribute__((noreturn));
