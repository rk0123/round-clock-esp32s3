#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "app_config.h"
#include "career.h"
#include "dango_pet.h"

typedef enum {
    WORK_STATUS_IDLE = 0,
    WORK_STATUS_WORKING,
    WORK_STATUS_REPORT,
} work_status_t;

typedef enum {
    WORK_START_OK = 0,
    WORK_START_LOCKED,
    WORK_START_NOT_SCHEDULED,
    WORK_START_BUSY,
    WORK_START_NOT_READY,
} work_start_result_t;

typedef enum {
    WORK_READY = 0,
    WORK_READY_BUSY,
    WORK_READY_CAREER_LOCKED,
    WORK_READY_IDLE_MODE,
    WORK_READY_NOT_SCHEDULED,
    WORK_READY_OUTSIDE_WINDOW,
    WORK_READY_ALREADY_DONE,
    WORK_READY_CONDITION,
    WORK_READY_INVALID,
} work_readiness_t;

typedef struct {
    uint32_t remaining_seconds;
    uint32_t started_epoch;
    uint32_t last_work_day;
    uint32_t mastery_day;
    uint16_t shifts_completed;
    uint16_t total_salary;
    uint16_t last_salary;
    uint16_t last_base_salary;
    uint8_t last_career_bonus;
    uint8_t last_career;
    uint8_t last_performance_bonus;
    uint8_t status;
    uint8_t auto_work;
    uint8_t career;
    uint8_t scene_variant;
    uint8_t performance;
    uint8_t mastery_today;
} work_state_t;

typedef struct {
    work_state_t pets[PET_ROSTER_MAX];
} work_roster_t;

typedef struct {
    uint8_t work_days;
    uint8_t rest_days;
    uint8_t start_hour;
    uint16_t duration_minutes;
    uint16_t base_salary;
} work_schedule_t;

void work_state_default(work_state_t *work);
bool work_state_valid(const work_state_t *work);
const work_schedule_t *work_schedule(pet_career_t career);
bool work_is_scheduled_day(pet_career_t career, time_t epoch);
bool work_is_start_window(pet_career_t career, const struct tm *local_time);
int work_next_scheduled_day_offset(const work_state_t *work,
                                   pet_career_t career, time_t epoch,
                                   const struct tm *local_time);
work_readiness_t work_check_start(const work_state_t *work,
                                  const pet_state_t *pet,
                                  pet_career_t career, time_t epoch,
                                  const struct tm *local_time);
bool work_can_start(const work_state_t *work, const pet_state_t *pet,
                    pet_career_t career, time_t epoch,
                    const struct tm *local_time);
work_start_result_t work_start(work_state_t *work, pet_state_t *pet,
                               pet_career_t career, time_t epoch,
                               const struct tm *local_time);
bool work_tick(work_state_t *work, pet_state_t *pet,
               uint32_t elapsed_seconds);
void work_dismiss_report(work_state_t *work);
