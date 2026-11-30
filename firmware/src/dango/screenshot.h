#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef void (*screenshot_captured_cb_t)(void *context);

esp_err_t screenshot_save(char *path, size_t path_size,
                          screenshot_captured_cb_t captured_cb,
                          void *captured_context);
