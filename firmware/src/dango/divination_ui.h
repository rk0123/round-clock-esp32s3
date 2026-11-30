#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "divination.h"
#include "dango_pet.h"

void divination_ui_draw(const divination_state_t *state,
                        const divination_session_t *session,
                        const pet_state_t *pet, uint32_t epoch,
                        uint32_t day_key, uint32_t now_ms);
uint8_t divination_ui_wrapped_line_count(const char *text, int max_width);
