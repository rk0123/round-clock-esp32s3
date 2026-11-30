#pragma once

#include <stdbool.h>

typedef enum {
    IMU_EVENT_PICKUP = 0,
    IMU_EVENT_SHAKE,
} imu_event_t;

bool imu_service_init(void);
bool imu_service_available(void);
bool imu_service_take_event(imu_event_t *event);
void imu_service_set_shake_context(bool active);
void imu_service_enter_sleep(void);
