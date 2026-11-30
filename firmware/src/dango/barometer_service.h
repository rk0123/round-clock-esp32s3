#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pressure_pa;
    float temperature_c;
    bool valid;
} barometer_reading_t;

bool barometer_service_init(void);
void barometer_service_update(uint32_t now_ms);
const barometer_reading_t *barometer_service_current(void);
