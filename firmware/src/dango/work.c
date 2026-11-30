#include "work.h"

static const work_schedule_t schedules[PET_CAREER_COUNT] = {
    [PET_CAREER_NONE] = {0, 0, 0, 0, 0},
    [PET_CAREER_EXPLORER] = {4, 3, 9, 90, 42},
    [PET_CAREER_CHEF] = {5, 2, 8, 75, 38},
    [PET_CAREER_ARTIST] = {3, 2, 13, 60, 34},
    [PET_CAREER_MEDIC] = {4, 2, 8, 90, 46},
    [PET_CAREER_ATHLETE] = {5, 2, 7, 60, 36},
    [PET_CAREER_SCHOLAR] = {4, 3, 10, 90, 44},
};

static uint32_t work_day_index(time_t epoch)
{
    return epoch > 0 ? (uint32_t)((epoch + 8 * 3600) / 86400) : 0;
}

void work_state_default(work_state_t *work)
{
    if (work == NULL) {
        return;
    }
    *work = (work_state_t){
        .auto_work = 0,
        .career = PET_CAREER_NONE,
    };
}

bool work_state_valid(const work_state_t *work)
{
    return work != NULL &&
           work->status <= WORK_STATUS_REPORT &&
           work->career < PET_CAREER_COUNT &&
           work->scene_variant < 3 &&
           work->performance <= 100 &&
           work->auto_work <= 1 &&
           work->last_career < PET_CAREER_COUNT &&
           work->last_career_bonus <= 100 &&
           work->last_performance_bonus <= 20 &&
           work->mastery_today <= 8;
}

const work_schedule_t *work_schedule(pet_career_t career)
{
    return career < PET_CAREER_COUNT ? &schedules[career] : NULL;
}

bool work_is_scheduled_day(pet_career_t career, time_t epoch)
{
    const work_schedule_t *schedule = work_schedule(career);
    if (schedule == NULL || career == PET_CAREER_NONE ||
        epoch <= 0) {
        return false;
    }
    uint32_t cycle = schedule->work_days + schedule->rest_days;
    uint32_t day = work_day_index(epoch);
    return cycle > 0 && day % cycle < schedule->work_days;
}

bool work_is_start_window(pet_career_t career, const struct tm *local_time)
{
    const work_schedule_t *schedule = work_schedule(career);
    if (schedule == NULL || local_time == NULL) {
        return false;
    }
    int minute = local_time->tm_hour * 60 + local_time->tm_min;
    int start = schedule->start_hour * 60;
    return minute >= start && minute < start + 120;
}

int work_next_scheduled_day_offset(const work_state_t *work,
                                   pet_career_t career, time_t epoch,
                                   const struct tm *local_time)
{
    const work_schedule_t *schedule = work_schedule(career);
    if (career == PET_CAREER_NONE || epoch <= 0 || local_time == NULL ||
        schedule == NULL) {
        return -1;
    }
    uint32_t current_day = work_day_index(epoch);
    int minute = local_time->tm_hour * 60 + local_time->tm_min;
    for (int day = 0; day < 15; ++day) {
        time_t candidate = epoch + day * 86400;
        if (!work_is_scheduled_day(career, candidate)) {
            continue;
        }
        if (day == 0) {
            bool already_done =
                work != NULL &&
                (work->last_work_day == current_day ||
                 work->status == WORK_STATUS_WORKING ||
                 work->status == WORK_STATUS_REPORT);
            if (already_done ||
                minute >= schedule->start_hour * 60 + 120) {
                continue;
            }
        }
        return day;
    }
    return -1;
}

static uint8_t work_performance(const pet_state_t *pet)
{
    uint32_t total = pet->hunger + pet->energy + pet->hygiene +
                     pet->happiness + pet->health;
    return (uint8_t)(total * 100u / (PET_STAT_MAX * 5u));
}

work_readiness_t work_check_start(const work_state_t *work,
                                  const pet_state_t *pet,
                                  pet_career_t career, time_t epoch,
                                  const struct tm *local_time)
{
    if (work == NULL || pet == NULL) {
        return WORK_READY_INVALID;
    }
    if (work->status != WORK_STATUS_IDLE) {
        return WORK_READY_BUSY;
    }
    if (pet_career_get(pet) != career || pet_career_level(pet) < 5 ||
        pet->stage < PET_STAGE_ADULT) {
        return WORK_READY_CAREER_LOCKED;
    }
    if (!work->auto_work) {
        return WORK_READY_IDLE_MODE;
    }
    if (!work_is_scheduled_day(career, epoch)) {
        return WORK_READY_NOT_SCHEDULED;
    }
    if (!work_is_start_window(career, local_time)) {
        return WORK_READY_OUTSIDE_WINDOW;
    }
    if (work->last_work_day == work_day_index(epoch)) {
        return WORK_READY_ALREADY_DONE;
    }
    if (pet->sick || pet->asleep || pet->frailty_seconds > 0 ||
        pet->hunger < 220 || pet->energy < 220 || pet->hygiene < 220) {
        return WORK_READY_CONDITION;
    }
    return WORK_READY;
}

bool work_can_start(const work_state_t *work, const pet_state_t *pet,
                    pet_career_t career, time_t epoch,
                    const struct tm *local_time)
{
    return work_check_start(work, pet, career, epoch, local_time) ==
           WORK_READY;
}

work_start_result_t work_start(work_state_t *work, pet_state_t *pet,
                               pet_career_t career, time_t epoch,
                               const struct tm *local_time)
{
    work_readiness_t readiness =
        work_check_start(work, pet, career, epoch, local_time);
    switch (readiness) {
    case WORK_READY:
        break;
    case WORK_READY_BUSY:
        return WORK_START_BUSY;
    case WORK_READY_CAREER_LOCKED:
        return WORK_START_LOCKED;
    case WORK_READY_NOT_SCHEDULED:
    case WORK_READY_OUTSIDE_WINDOW:
        return WORK_START_NOT_SCHEDULED;
    case WORK_READY_IDLE_MODE:
    case WORK_READY_ALREADY_DONE:
    case WORK_READY_CONDITION:
    case WORK_READY_INVALID:
    default:
        return WORK_START_NOT_READY;
    }
    const work_schedule_t *schedule = work_schedule(career);
    work->status = WORK_STATUS_WORKING;
    work->career = (uint8_t)career;
    work->scene_variant =
        (uint8_t)((work->shifts_completed + (uint8_t)career +
                   work_day_index(epoch)) % 3u);
    work->remaining_seconds = schedule->duration_minutes * 60u;
    work->started_epoch = (uint32_t)epoch;
    work->last_work_day = work_day_index(epoch);
    work->performance = work_performance(pet);
    return WORK_START_OK;
}

bool work_tick(work_state_t *work, pet_state_t *pet,
               uint32_t elapsed_seconds)
{
    if (work == NULL || pet == NULL ||
        work->status != WORK_STATUS_WORKING) {
        return false;
    }
    if (work->remaining_seconds > elapsed_seconds) {
        work->remaining_seconds -= elapsed_seconds;
        return false;
    }
    work->remaining_seconds = 0;
    work->status = WORK_STATUS_REPORT;
    pet_career_t career = (pet_career_t)work->career;
    const work_schedule_t *schedule = work_schedule(career);
    if (schedule == NULL) {
        return false;
    }
    pet->energy = pet->energy > 160 ? (uint16_t)(pet->energy - 160) : 0;
    pet->hunger = pet->hunger > 120 ? (uint16_t)(pet->hunger - 120) : 0;
    pet->hygiene = pet->hygiene > 100 ? (uint16_t)(pet->hygiene - 100) : 0;
    pet->happiness =
        pet->happiness < PET_STAT_MAX - 40
            ? (uint16_t)(pet->happiness + 40) : PET_STAT_MAX;
    uint16_t base_salary = schedule->base_salary;
    uint8_t career_bonus =
        (uint8_t)(base_salary * pet_career_bonus_percent(pet) / 100u);
    uint8_t performance_bonus = work->performance / 5u;
    uint16_t salary = base_salary + career_bonus + performance_bonus;
    work->last_base_salary = base_salary;
    work->last_career_bonus = career_bonus;
    work->last_career = work->career;
    work->last_performance_bonus = performance_bonus;
    work->last_salary = salary;
    pet->coins = pet->coins + salary > UINT16_MAX
                     ? UINT16_MAX : (uint16_t)(pet->coins + salary);
    if (work->total_salary <= UINT16_MAX - salary) {
        work->total_salary += salary;
    }
    if (work->shifts_completed < UINT16_MAX) {
        ++work->shifts_completed;
    }
    return true;
}

void work_dismiss_report(work_state_t *work)
{
    if (work != NULL && work->status == WORK_STATUS_REPORT) {
        work->status = WORK_STATUS_IDLE;
    }
}
