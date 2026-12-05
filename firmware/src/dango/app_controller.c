#include "app_internal.h"

#include <stdio.h>
#include <string.h>

#include "app_care.h"
#include "app_weather.h"
#include "app_economy.h"
#include "audio.h"
#include "battery_guard.h"
#include "board.h"
#include "display.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "imu_service.h"
#include "personality.h"
#include "pet_audio.h"
#include "pet_ai.h"
#include "player_activity.h"
#include "power.h"
#include "rtc_clock.h"
#include "shop_catalog.h"
#include "soc/esp32s3/rtc.h"
#include "time_service.h"

static const char *TAG = "pixel-pet";
app_state_t g_app;
static bool s_autosave_pending;
static bool s_schedule_initialized[PET_ROSTER_MAX];
static bool s_schedule_night[PET_ROSTER_MAX];
static bool s_manual_sleep_choice[PET_ROSTER_MAX];
static bool s_clock_recovery_pending;
static uint32_t s_clock_recovery_epoch;
static uint32_t s_clock_recovery_applied;
static uint32_t s_next_auto_travel_ms;
static uint32_t s_autonomy_quiet_until_ms;
static uint32_t s_wake_grace_until_ms;
static uint32_t s_next_auto_play_ms[PET_ROSTER_MAX];
static uint32_t s_mood_reward_notice_at_ms;
static uint32_t s_wake_grumpy_until_ms[PET_ROSTER_MAX];
static uint8_t s_wake_grumpy_pets_remaining[PET_ROSTER_MAX];
static uint32_t s_sleep_started_ms[PET_ROSTER_MAX];
static uint32_t s_manual_wake_hold_until_ms[PET_ROSTER_MAX];
static bool s_resume_from_deep_sleep;
static bool s_allow_next_world_boss_test;
static bool s_world_boss_test_mode;
static bool s_activity_session_started;
static uint16_t s_last_report_notice_total;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

static uint32_t current_epoch_seconds(void)
{
    time_t epoch = 0;
    return time_service_get_epoch(&epoch) &&
                   epoch >= (time_t)1700000000
               ? (uint32_t)epoch : 0;
}

static uint32_t current_day_key(void)
{
    struct tm local_time;
    if (!time_service_get_local_tm(&local_time)) {
        uint64_t rtc_day = esp_rtc_get_time_us() / 86400000000ULL;
        return 0x80000000u | (uint32_t)(rtc_day + 1u);
    }
    return (uint32_t)(local_time.tm_year + 1900) * 512u +
           (uint32_t)(local_time.tm_mon + 1) * 32u +
           (uint32_t)local_time.tm_mday;
}

static uint8_t current_day_period(void)
{
    struct tm local_time;
    if (!time_service_get_local_tm(&local_time)) {
        return 1;
    }
    if (local_time.tm_hour >= 5 && local_time.tm_hour < 11) {
        return 0;
    }
    if (local_time.tm_hour >= 11 && local_time.tm_hour < 18) {
        return 1;
    }
    return 2;
}

static uint32_t random_delay_ms(uint32_t minimum, uint32_t span)
{
    return minimum + esp_random() % span;
}

static bool autonomy_quiet_active(void)
{
    return s_autonomy_quiet_until_ms != 0 &&
           (int32_t)(now_ms() - s_autonomy_quiet_until_ms) < 0;
}

static bool wake_grace_active(void)
{
    return s_wake_grace_until_ms != 0 &&
           (int32_t)(now_ms() - s_wake_grace_until_ms) < 0;
}

static void clear_wake_grumpy(uint8_t pet_index)
{
    if (pet_index >= PET_ROSTER_MAX) {
        return;
    }
    s_wake_grumpy_until_ms[pet_index] = 0;
    s_wake_grumpy_pets_remaining[pet_index] = 0;
}

static void maybe_begin_wake_grumpy(uint8_t pet_index)
{
    if (pet_index >= s_pet_count) {
        return;
    }
    uint16_t energy = g_app.roster.pets[pet_index].energy;
    uint8_t chance = energy >= 650 ? 20u :
                     energy >= 350 ? 60u : 100u;
    if (esp_random() % 100u >= chance) {
        clear_wake_grumpy(pet_index);
        return;
    }
    s_wake_grumpy_until_ms[pet_index] =
        now_ms() + PET_WAKE_GRUMPY_MS;
    s_wake_grumpy_pets_remaining[pet_index] =
        (uint8_t)(1u + esp_random() % 3u);
}

void app_note_pet_wake(bool allow_grumpy)
{
    if (s_pet_count == 0) {
        return;
    }
    uint32_t grace_ms = random_delay_ms(90000u, 90000u);
    s_wake_grace_until_ms = now_ms() + grace_ms;
    world_event_manager_delay(&s_world_events, now_ms(),
                              grace_ms + random_delay_ms(15000u, 30000u));
    s_next_auto_travel_ms =
        now_ms() + grace_ms + random_delay_ms(30000u, 60000u);
    s_pet.poop_timer_seconds = 0;
    s_attention_announced = false;
    if (allow_grumpy) {
        maybe_begin_wake_grumpy(s_pet_index);
    } else {
        clear_wake_grumpy(s_pet_index);
    }
}

bool app_pet_grumpy_active(void)
{
    return s_pet_count > 0 &&
           s_wake_grumpy_pets_remaining[s_pet_index] != 0 &&
           (int32_t)(s_wake_grumpy_until_ms[s_pet_index] - now_ms()) > 0;
}

uint8_t app_soothe_pet_grumpy(void)
{
    if (!app_pet_grumpy_active()) {
        return 0;
    }
    uint8_t remaining = s_wake_grumpy_pets_remaining[s_pet_index];
    if (remaining > 1) {
        s_wake_grumpy_pets_remaining[s_pet_index] =
            (uint8_t)(remaining - 1u);
        return 2;
    }
    s_wake_grumpy_until_ms[s_pet_index] = 0;
    s_wake_grumpy_pets_remaining[s_pet_index] = 0;
    return 1;
}

static void note_autonomous_activity(void)
{
    s_autonomy_quiet_until_ms =
        now_ms() + random_delay_ms(120000u, 180000u);
}

static void save_travel_daily_roster(void)
{
    esp_err_t err =
        storage_save_travel_daily_roster(&g_app.travel_daily);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "travel daily save failed: %s",
                 esp_err_to_name(err));
    }
}

static bool sync_active_travel_daily(uint32_t epoch)
{
    if (s_pet_count == 0) {
        return false;
    }
    bool changed = travel_daily_sync(
        &s_travel_daily, current_day_key(), epoch,
        s_pet.happiness, s_profile.seed);
    if (changed) {
        ESP_LOGI(TAG,
                 "travel plan day=%lu target=%u done=%u next=%lu",
                 (unsigned long)s_travel_daily.day_key,
                 s_travel_daily.target, s_travel_daily.trips_started,
                 (unsigned long)s_travel_daily.next_epoch);
        save_travel_daily_roster();
    }
    return changed;
}

static void set_next_auto_travel_delay(uint32_t delay_seconds)
{
    uint32_t delay_ms =
        delay_seconds > UINT32_MAX / 1000u
            ? UINT32_MAX : delay_seconds * 1000u;
    s_next_auto_travel_ms = now_ms() + delay_ms;
}

static void schedule_next_auto_travel(void)
{
    if (s_pet_count == 0) {
        s_next_auto_travel_ms = 0;
        return;
    }
    uint32_t epoch = current_epoch_seconds();
    sync_active_travel_daily(epoch);
    if (travel_daily_remaining(&s_travel_daily) == 0) {
        s_next_auto_travel_ms = 0;
        return;
    }
    if (epoch != 0 && s_travel_daily.next_epoch != 0) {
        set_next_auto_travel_delay(
            s_travel_daily.next_epoch > epoch
                ? s_travel_daily.next_epoch - epoch : 0);
        return;
    }
    set_next_auto_travel_delay(
        travel_daily_initial_delay_seconds(
            &s_travel_daily, s_pet.happiness, s_profile.seed));
}

static void schedule_next_auto_travel_after_activity(void)
{
    if (s_pet_count == 0) {
        s_next_auto_travel_ms = 0;
        return;
    }
    uint32_t epoch = current_epoch_seconds();
    sync_active_travel_daily(epoch);
    travel_daily_reschedule_after_report(
        &s_travel_daily, epoch, s_pet.happiness, s_profile.seed);
    save_travel_daily_roster();
    if (travel_daily_remaining(&s_travel_daily) == 0) {
        s_next_auto_travel_ms = 0;
        return;
    }
    set_next_auto_travel_delay(
        epoch != 0 && s_travel_daily.next_epoch > epoch
            ? s_travel_daily.next_epoch - epoch
            : travel_daily_return_delay_seconds(
                  &s_travel_daily, s_pet.happiness, s_profile.seed));
}

static void schedule_next_auto_play(uint8_t pet_index)
{
    if (pet_index < PET_ROSTER_MAX) {
        s_next_auto_play_ms[pet_index] =
            now_ms() + random_delay_ms(PET_AUTO_PLAY_DELAY_MIN_MS,
                                       PET_AUTO_PLAY_DELAY_SPAN_MS);
    }
}

static void record_mood_action(pet_mood_action_t action)
{
    if (s_pet_count == 0) {
        return;
    }
    if (!pet_mood_combo_record(&s_mood_combo, &s_pet, action, now_ms())) {
        return;
    }
    s_mood_reward_notice_at_ms = now_ms() + 1u;
    if (s_screen == APP_SCREEN_HOME) {
        s_view.home_motion_effect = UI_HOME_MOTION_PLAY;
        s_view.home_motion_until_ms = now_ms() + 1800u;
    }
    pet_audio_play(PET_VOICE_HAPPY);
    app_save_pet(false);
}

static uint32_t newborn_quiet_remaining_ms(const pet_state_t *pet)
{
    if (pet == NULL || pet->stage != PET_STAGE_BABY ||
        pet->age_seconds >= PET_EGG_SECONDS + PET_NEWBORN_QUIET_SECONDS) {
        return 0;
    }
    uint32_t ready_age = PET_EGG_SECONDS + PET_NEWBORN_QUIET_SECONDS;
    return (ready_age - pet->age_seconds) * 1000u;
}

static void defer_autonomy_for_newborn(void)
{
    uint32_t quiet_ms = newborn_quiet_remaining_ms(&s_pet);
    if (quiet_ms == 0) {
        return;
    }
    world_event_manager_delay(&s_world_events, now_ms(),
                              quiet_ms + random_delay_ms(35000u, 45000u));
    s_next_auto_travel_ms =
        now_ms() + quiet_ms + random_delay_ms(45000u, 75000u);
}

static void schedule_post_autonomy_gap(void)
{
    note_autonomous_activity();
    world_event_manager_delay(&s_world_events, now_ms(),
                              random_delay_ms(150000u, 210000u));
    schedule_next_auto_travel_after_activity();
}

static void save_clock_checkpoint(void)
{
    time_t epoch;
    uint32_t checkpoint = 0;
    if (time_service_get_epoch(&epoch) && epoch > 0) {
        checkpoint = (uint32_t)epoch;
    }
    esp_err_t err = storage_save_clock_epoch(checkpoint);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "clock checkpoint save failed: %s",
                 esp_err_to_name(err));
    }
}

static uint16_t unread_travel_reports_total(void)
{
    return travel_report_roster_unread(&g_app.travel_reports);
}

static void show_travel_report_notice(bool play_alert)
{
    uint16_t total = unread_travel_reports_total();
    if (total == 0) {
        return;
    }
    snprintf(s_toast, sizeof(s_toast), "%s x%u",
             i18n_text(I18N_TRAVEL_REPORT_NOTICE),
             total > 99u ? 99u : total);
    s_toast_until_ms = now_ms() + 2600u;
    s_last_report_notice_total = total;
    if (play_alert) {
        audio_play(AUDIO_FX_ALERT);
    }
}

static void update_travel_report_notice(void)
{
    uint16_t total = unread_travel_reports_total();
    if (total == 0) {
        s_last_report_notice_total = 0;
        return;
    }
    if (s_screen != APP_SCREEN_HOME ||
        total == s_last_report_notice_total ||
        (int32_t)(s_toast_until_ms - now_ms()) > 0) {
        return;
    }
    show_travel_report_notice(true);
}

static bool settle_travel_report(uint8_t pet_index)
{
    if (pet_index >= s_pet_count) {
        return false;
    }
    travel_state_t *travel = &g_app.travels.pets[pet_index];
    if (travel->report_ready != TRAVEL_REPORT_PENDING_REWARD) {
        return false;
    }
    pet_game_reward_t reward = {0};
    if (!travel_collect(travel, &g_app.roster.pets[pet_index], &reward)) {
        return false;
    }
    app_weather_adjust_travel_reward(&reward);
    pet_state_t *pet = &g_app.roster.pets[pet_index];
    if (pet_career_get(pet) == PET_CAREER_EXPLORER &&
        reward.coins > 0) {
        reward.coins =
            reward.coins *
            (100u + pet_career_bonus_percent(pet)) / 100u;
        app_add_career_mastery(pet_index, 3);
    }
    travel_report_record(&g_app.travel_reports.pets[pet_index],
                         travel->destination, reward.coins,
                         travel->new_photo != 0,
                         travel->new_souvenir != 0);
    personality_record(
        &pet->profile.personality,
        travel->destination >= 8 ? 1 : 0,
        travel->new_photo ? 2 : -1,
        travel->supply == TRAVEL_SUPPLY_BERRY ? 1 :
        travel->supply == TRAVEL_SUPPLY_ENERGY ? -1 : 0,
        travel->supply == TRAVEL_SUPPLY_ENERGY ? 1 :
        travel->supply == TRAVEL_SUPPLY_BENTO ? -1 : 0,
        1);
    pet_apply_game_reward(pet, &reward);
    return true;
}

static void merge_tick_result(pet_tick_result_t *target,
                              const pet_tick_result_t *source)
{
    target->pooped = target->pooped || source->pooped;
    target->became_sick = target->became_sick || source->became_sick;
    target->recovered = target->recovered || source->recovered;
    target->evolved = target->evolved || source->evolved;
    target->hatched = target->hatched || source->hatched;
    target->hospitalized = target->hospitalized || source->hospitalized;
    target->discharged = target->discharged || source->discharged;
    target->disease_review_ready =
        target->disease_review_ready || source->disease_review_ready;
    target->evolution_setback =
        target->evolution_setback || source->evolution_setback;
    target->needs_attention =
        target->needs_attention || source->needs_attention;
}

static bool advance_pet_with_travel(uint8_t pet_index,
                                    uint32_t elapsed_seconds,
                                    pet_tick_result_t *result,
                                    bool *work_completed)
{
    pet_state_t *pet = &g_app.roster.pets[pet_index];
    travel_state_t *travel = &g_app.travels.pets[pet_index];
    work_state_t *work = &g_app.works.pets[pet_index];
    *result = (pet_tick_result_t){0};
    if (work_completed != NULL) {
        *work_completed = false;
    }
    /*
     * Background pets follow the same elapsed-time split as the active pet:
     * special activity first, then any remaining time at home.
     */
    if (work->status == WORK_STATUS_WORKING) {
        pet_tick_age_only(pet, elapsed_seconds, result);
        bool completed = work_tick(work, pet, elapsed_seconds);
        if (work_completed != NULL) {
            *work_completed = completed;
        }
        result->elapsed_seconds = elapsed_seconds;
        return false;
    }
    if (pet_index == s_pet_index && s_screen == APP_SCREEN_GAME &&
        s_game_kind == GAME_RPG) {
        pet_tick_result_t game_result = {0};
        pet_tick_age_only(pet, elapsed_seconds, &game_result);
        merge_tick_result(result, &game_result);
        result->elapsed_seconds = elapsed_seconds;
        return false;
    }
    /*
     * A power cut can happen after travel_tick() marks the reward pending but
     * before it is settled. Recover that report before its visible timeout.
     */
    bool arrived =
        !travel->active &&
        travel->report_ready == TRAVEL_REPORT_PENDING_REWARD &&
        settle_travel_report(pet_index);
    bool was_traveling = travel->active;
    uint32_t away_seconds = 0;
    if (was_traveling) {
        away_seconds = travel->remaining_seconds < elapsed_seconds
                           ? travel->remaining_seconds : elapsed_seconds;
        if (away_seconds > 0) {
            pet_tick_result_t away_result = {0};
            if (pet->asleep) {
                /*
                 * Deep sleep puts the pet into its sleep pose even when a
                 * trip was already active. Advance the trip below, but use
                 * sleep needs rather than the much harsher travel decay.
                 */
                pet_tick_environment(
                    pet, away_seconds, app_weather_pet_effect(),
                    &away_result);
            } else {
                pet_tick_travel_environment(
                    pet, away_seconds, app_weather_pet_effect(),
                    &away_result);
            }
            merge_tick_result(result, &away_result);
        }
        arrived = travel_tick(travel, away_seconds);
        if (arrived) {
            settle_travel_report(pet_index);
        }
    }
    uint32_t home_seconds =
        !travel->active && (!was_traveling || arrived)
            ? elapsed_seconds - away_seconds : 0;
    if (home_seconds > 0) {
        pet_tick_result_t home_result = {0};
        pet_tick_environment(pet, home_seconds,
                             app_weather_pet_effect(), &home_result);
        merge_tick_result(result, &home_result);
    }
    result->elapsed_seconds = elapsed_seconds;
    return arrived;
}

bool app_record_care(pet_profile_care_t care)
{
    if (s_pet_count == 0) {
        return false;
    }
    bool recorded = pet_profile_record_care(
        &s_profile, &s_pet, care, current_day_key(),
        current_day_period());
    if (recorded && care == PET_PROFILE_CARE_PET &&
        pet_career_get(&s_pet) == PET_CAREER_ARTIST) {
        app_add_career_mastery(s_pet_index, 1);
    }
    if (care == PET_PROFILE_CARE_CLEAN) {
        record_mood_action(PET_MOOD_ACTION_CLEAN);
    } else if (care == PET_PROFILE_CARE_PET &&
               s_pet.stage != PET_STAGE_EGG) {
        record_mood_action(PET_MOOD_ACTION_PLAY);
    }
    return recorded;
}

bool app_record_food(bool preferred)
{
    if (s_pet_count == 0) {
        return false;
    }
    bool preferred_recorded = pet_profile_record_food(
        &s_profile, &s_pet, preferred, current_day_key(),
        current_day_period());
    record_mood_action(PET_MOOD_ACTION_FEED);
    return preferred_recorded;
}

void app_add_career_mastery(uint8_t pet_index, uint8_t amount)
{
    if (pet_index >= s_pet_count || amount == 0) {
        return;
    }
    pet_state_t *pet = &g_app.roster.pets[pet_index];
    work_state_t *work = &g_app.works.pets[pet_index];
    if (pet_career_get(pet) == PET_CAREER_NONE) {
        return;
    }
    uint32_t day = current_day_key();
    if (work->mastery_day != day) {
        work->mastery_day = day;
        work->mastery_today = 0;
    }
    uint8_t available = work->mastery_today < 8
                            ? (uint8_t)(8 - work->mastery_today) : 0;
    if (amount > available) {
        amount = available;
    }
    if (amount == 0) {
        return;
    }
    work->mastery_today += amount;
    pet_career_add_mastery(pet, amount);
}

bool app_claim_daily_quests(void)
{
    if (s_pet_count == 0 ||
        !pet_profile_claim_daily(&s_profile, &s_pet, current_day_key())) {
        return false;
    }
    app_save_pet(false);
    return true;
}

void app_show_toast(const char *text, uint32_t duration_ms)
{
    if (text == NULL) {
        return;
    }
    snprintf(s_toast, sizeof(s_toast), "%s", text);
    s_toast_until_ms = now_ms() + duration_ms;
}

static void show_score_toast(int score)
{
    snprintf(s_toast, sizeof(s_toast), "%s %d", i18n_text(I18N_GAME_SCORE), score);
    s_toast_until_ms = now_ms() + 2200;
}

void app_save_settings(void)
{
    esp_err_t err = storage_save_settings(&s_settings);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "settings save failed: %s", esp_err_to_name(err));
    }
}

/* 汉化迁移入口：上游 app_settings 零值 = 英文，旧存档会让整机停在英文。
   本机固件默认中文，启动时调用一次写回；之后用户在设置里切换语言仍照常生效。 */
void app_set_language_persist(app_language_t language)
{
    s_settings.language = (uint8_t)language;
    i18n_set_language(language);
    app_save_settings();
}

void app_save_pet(bool backup)
{
    if (s_pet_count == 0) {
        return;
    }
    /* Main pet data and independent food/wardrobe bags share one save point. */
    esp_err_t err = storage_save_pet_roster(&g_app.roster);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "pet save failed: %s", esp_err_to_name(err));
    }
    if (backup && (storage_sd_ready() || storage_internal_ready())) {
        storage_save_pet_roster_backup(&g_app.roster);
    }
    err = storage_save_travel_roster(&g_app.travels);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "travel save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_travel_reports(&g_app.travel_reports);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "travel report save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_work_roster(&g_app.works);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "work save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_food_roster(&g_app.foods);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "food save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_bedding_roster(&g_app.beddings);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "bedding save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_floor_decor_roster(&g_app.floor_decor);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "floor decor save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_wall_decor_roster(&g_app.wall_decor);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "wall decor save failed: %s", esp_err_to_name(err));
    }
    err = storage_save_farm(&g_app.farm);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "farm save failed: %s", esp_err_to_name(err));
    }
}

void app_save_activity(void)
{
    time_t epoch;
    if (time_service_get_epoch(&epoch) && epoch >= 1700000000) {
        player_activity_checkpoint(&s_activity, (uint32_t)epoch);
    }
    esp_err_t err = storage_save_player_activity(&s_activity);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "activity save failed: %s", esp_err_to_name(err));
    }
}

void app_reset_activity(void)
{
    player_activity_default(&s_activity);
    s_activity_session_started = false;
}

void app_save_weapons(void)
{
    if (s_pet_count == 0) {
        return;
    }
    esp_err_t err = storage_save_pet_roster(&g_app.roster);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "weapon save failed: %s", esp_err_to_name(err));
    }
}

void app_note_activity(void)
{
    s_last_activity_ms = now_ms();
    if (s_idle_dimmed) {
        s_idle_dimmed = false;
        display_set_backlight_level(s_settings.backlight_percent);
    }
}

void app_note_interaction(void)
{
    player_activity_note_interaction(&s_activity);
}

void app_update_idle_display(void)
{
    uint32_t idle_ms = now_ms() - s_last_activity_ms;
    if (!s_idle_dimmed && idle_ms >= IDLE_DIM_AFTER_MS) {
        uint32_t dimmed =
            s_settings.backlight_percent * IDLE_DIM_PERCENT / 100u;
        if (dimmed < 10u) {
            dimmed = 10u;
        }
        display_set_backlight_level((uint8_t)dimmed);
        s_idle_dimmed = true;
    }

    bool auto_sleep_blocked =
        s_screen == APP_SCREEN_GAME || s_screen == APP_SCREEN_EVENT ||
        s_screen == APP_SCREEN_EVENT_RESULT || s_screen == APP_SCREEN_FARM ||
        s_screen == APP_SCREEN_FILE_SHARE || app_file_share_connecting() ||
        s_screen == APP_SCREEN_RESTORE_RESULT ||
        s_screen == APP_SCREEN_CONFIRM ||
        s_screen == APP_SCREEN_DIVINATION;
    uint32_t auto_sleep_ms =
#if APP_BOARD_DANGO_BOY
        (uint32_t)s_settings.auto_sleep_value * 1000u;
#else
        (uint32_t)s_settings.auto_sleep_value * 60u * 1000u;
#endif
    if (!auto_sleep_blocked && auto_sleep_ms > 0 &&
        idle_ms >= auto_sleep_ms) {
        app_enter_deep_sleep();
    }
}

static void apply_elapsed_before_ui(uint32_t elapsed_seconds)
{
    if (elapsed_seconds == 0) {
        return;
    }
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        pet_tick_result_t result;
        bool work_completed = false;
        advance_pet_with_travel(i, elapsed_seconds, &result, &work_completed);
        if (elapsed_seconds >= 10u * 60u &&
            !g_app.travels.pets[i].active &&
            !work_completed &&
            g_app.works.pets[i].status == WORK_STATUS_IDLE) {
            uint16_t care_floor =
                (uint16_t)(120u + g_app.roster.pets[i].profile.bond / 20u);
            pet_state_t *pet = &g_app.roster.pets[i];
            if (care_floor > PET_STAT_MAX) {
                care_floor = PET_STAT_MAX;
            }
            if (pet->hunger < care_floor) {
                pet->hunger = care_floor;
            }
            if (pet->hygiene < care_floor) {
                pet->hygiene = care_floor;
            }
            /*
             * A sleeping pet needs hunger >= PET_SLEEP_MIN_HUNGER to be restful
             * (recover happiness) and to avoid the care-wake check pulling it
             * out of bed. Offline catch-up only tops the value up; it never
             * lowers it, so the online hunger curve is unaffected.
             */
            if (pet->asleep && pet->hunger < PET_SLEEP_MIN_HUNGER) {
                pet->hunger = PET_SLEEP_MIN_HUNGER;
            }
            uint16_t health_floor = (uint16_t)(180u + care_floor / 2u);
            if (pet->health < health_floor) {
                pet->health = health_floor;
            }
        }
    }
    if (s_pet_count > 0) {
        uint8_t ready_before = farm_ready_count(&g_app.farm);
        farm_advance(&g_app.farm, elapsed_seconds,
                     g_app.roster.pets[g_app.roster.active].stage);
        if (farm_ready_count(&g_app.farm) > ready_before) {
            app_show_toast(i18n_text(I18N_FARM_CROPS_READY), 2200);
        }
    }
    ESP_LOGI(TAG, "applied %lu seconds of sleep growth",
             (unsigned long)elapsed_seconds);
}

static bool sleep_window_for_pet(const pet_state_t *pet,
                                 const struct tm *local_time)
{
    static const uint16_t sleep_minutes[] = {
        21 * 60, 21 * 60 + 30, 22 * 60, 22 * 60 + 30,
    };
    static const uint16_t wake_minutes[] = {
        7 * 60 + 30, 7 * 60, 6 * 60 + 30, 6 * 60 + 30,
    };
    if (pet == NULL || local_time == NULL || pet->stage == PET_STAGE_EGG) {
        return false;
    }
    uint8_t stage = pet->stage >= PET_STAGE_BABY &&
                            pet->stage <= PET_STAGE_ADULT
                        ? pet->stage - PET_STAGE_BABY : 0;
    int bed =
        (int)sleep_minutes[stage] +
        player_activity_bedtime_shift_minutes(&s_activity);
    int wake =
        (int)wake_minutes[stage] +
        player_activity_wake_shift_minutes(&s_activity);
    bed %= 24 * 60;
    if (bed < 0) {
        bed += 24 * 60;
    }
    wake %= 24 * 60;
    if (wake < 0) {
        wake += 24 * 60;
    }
    uint16_t minute = (uint16_t)(local_time->tm_hour * 60 + local_time->tm_min);
    return minute >= bed || minute < wake;
}

static bool scheduled_night_for_pet(const pet_state_t *pet)
{
    struct tm local_time;
    return pet != NULL && time_service_get_local_tm(&local_time) &&
           sleep_window_for_pet(pet, &local_time);
}

static const char *sleep_blocked_message(pet_action_result_t result)
{
    if (result == PET_ACTION_TOO_HUNGRY) {
        return i18n_text(I18N_NEED_FOOD);
    }
    if (result == PET_ACTION_TOO_DIRTY) {
        return i18n_text(I18N_NEED_CLEAN);
    }
    return NULL;
}

void app_note_manual_sleep_choice(void)
{
    if (s_pet_count > 0) {
        s_manual_sleep_choice[s_pet_index] = true;
        uint32_t current = now_ms();
        s_sleep_started_ms[s_pet_index] =
            s_pet.asleep ? current : 0;
        s_manual_wake_hold_until_ms[s_pet_index] =
            s_pet.asleep ? 0 : current + PET_MANUAL_WAKE_HOLD_MS;
    }
}

static void autosave_sd_snapshot(void)
{
    if (s_pet_count == 0 || !storage_sd_ready()) {
        return;
    }
    esp_err_t err = app_save_sd_snapshot();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "periodic SD snapshot failed: %s",
                 esp_err_to_name(err));
    }
}

static void apply_real_time_sleep_schedule(bool notify)
{
    struct tm local_time;
    if (s_pet_count == 0 || !time_service_get_local_tm(&local_time)) {
        return;
    }

    bool changed = false;
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        pet_state_t *pet = &g_app.roster.pets[i];
        if (g_app.travels.pets[i].active ||
            g_app.works.pets[i].status == WORK_STATUS_WORKING ||
            pet_is_hospitalized(pet)) {
            continue;
        }
        if (i == s_pet_index &&
            (s_screen == APP_SCREEN_GAME || s_screen == APP_SCREEN_FARM ||
             s_screen == APP_SCREEN_FEED || s_screen == APP_SCREEN_CLEAN ||
             s_screen == APP_SCREEN_DIVINATION)) {
            continue;
        }
        bool night = sleep_window_for_pet(pet, &local_time);
        bool schedule_changed = false;
        if (!s_schedule_initialized[i]) {
            /*
             * First evaluation after boot only records the current day/night
             * side; it must NOT flip the saved sleep state. Otherwise a pet
             * that fell asleep (auto/manual) is woken on every daytime boot
             * before it has had a chance to rest.
             */
            s_schedule_initialized[i] = true;
            s_schedule_night[i] = night;
            if (s_manual_sleep_choice[i]) {
                s_manual_sleep_choice[i] = false;
                continue;
            }
        } else if (night != s_schedule_night[i]) {
            s_schedule_night[i] = night;
            s_manual_sleep_choice[i] = false;
            schedule_changed = true;
        }

        if (night) {
            if (pet->asleep) {
                if (!pet_is_night_sleeping(pet)) {
                    pet->evolution_flags &=
                        (uint16_t)~PET_STATE_FLAG_AUTO_SLEEP;
                    pet->evolution_flags |=
                        PET_STATE_FLAG_NIGHT_SLEEP;
                    changed = true;
                }
                continue;
            }
            if ((int32_t)(s_manual_wake_hold_until_ms[i] - now_ms()) > 0) {
                continue;
            }
            pet_action_result_t readiness = pet_sleep_readiness(pet);
            if (readiness != PET_ACTION_OK) {
                if (notify && schedule_changed && i == s_pet_index) {
                    const char *message = sleep_blocked_message(readiness);
                    if (message != NULL) {
                        app_show_toast(message, 1800);
                    }
                }
                continue;
            }
        } else if (!schedule_changed || !pet->asleep) {
            continue;
        }

        bool was_asleep = pet->asleep;
        pet->asleep = night;
        pet->evolution_flags &=
            (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                        PET_STATE_FLAG_NIGHT_SLEEP);
        if (night) {
            pet->evolution_flags |= PET_STATE_FLAG_NIGHT_SLEEP;
        }
        s_sleep_started_ms[i] = 0;
        s_manual_wake_hold_until_ms[i] = 0;
        changed = true;
        if (i == s_pet_index) {
            if (!night && was_asleep) {
                app_note_pet_wake(false);
            }
            if (notify) {
                app_show_toast(
                    i18n_text(night ? I18N_GOOD_NIGHT : I18N_GOOD_MORNING),
                    1800);
                pet_audio_play(night ? PET_VOICE_SLEEP : PET_VOICE_WAKE);
            }
        } else if (!night && was_asleep) {
            clear_wake_grumpy(i);
        }
    }
    if (changed) {
        app_save_pet(false);
    }
}

static void apply_energy_sleep_schedule(bool notify)
{
    if (s_pet_count == 0) {
        return;
    }
    struct tm local_time;
    bool has_time = time_service_get_local_tm(&local_time);
    bool changed = false;
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        pet_state_t *pet = &g_app.roster.pets[i];
        if (g_app.travels.pets[i].active ||
            g_app.works.pets[i].status == WORK_STATUS_WORKING ||
            pet_is_hospitalized(pet) ||
            pet->stage < PET_STAGE_BABY ||
            (i == s_pet_index &&
             (s_screen == APP_SCREEN_GAME || s_screen == APP_SCREEN_EVENT ||
              s_screen == APP_SCREEN_EVENT_RESULT ||
              s_screen == APP_SCREEN_FARM ||
              s_screen == APP_SCREEN_FEED ||
              s_screen == APP_SCREEN_CLEAN ||
              s_screen == APP_SCREEN_DIVINATION))) {
            continue;
        }
        bool wake_hold_active =
            (int32_t)(s_manual_wake_hold_until_ms[i] - now_ms()) > 0;
        bool care_wake =
            pet->asleep &&
            (pet->hunger < PET_SLEEP_MIN_HUNGER ||
             pet->hygiene < PET_SLEEP_MIN_HYGIENE ||
             pet->poops > PET_SLEEP_MAX_POOPS);
        if (care_wake) {
            bool hungry = pet->hunger < PET_SLEEP_MIN_HUNGER;
            pet->asleep = false;
            pet->evolution_flags &=
                (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                            PET_STATE_FLAG_NIGHT_SLEEP);
            s_sleep_started_ms[i] = 0;
            s_manual_wake_hold_until_ms[i] = 0;
            changed = true;
            if (i == s_pet_index) {
                app_note_pet_wake(false);
                if (notify) {
                    app_show_toast(i18n_text(hungry ? I18N_WOKE_HUNGRY
                                                   : I18N_WOKE_DIRTY),
                                   1800);
                    pet_audio_play(PET_VOICE_WAKE);
                }
            } else {
                clear_wake_grumpy(i);
            }
        } else if (!pet->asleep && !wake_hold_active &&
                   pet->energy <= PET_AUTO_SLEEP_ENERGY &&
                   pet_sleep_readiness(pet) == PET_ACTION_OK) {
            pet->asleep = true;
            pet->evolution_flags &=
                (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                            PET_STATE_FLAG_NIGHT_SLEEP);
            pet->evolution_flags |= PET_STATE_FLAG_AUTO_SLEEP;
            s_sleep_started_ms[i] = now_ms();
            s_manual_wake_hold_until_ms[i] = 0;
            changed = true;
            if (i == s_pet_index && notify) {
                app_show_toast(i18n_text(I18N_AUTO_SLEEP), 1800);
                pet_audio_play(PET_VOICE_SLEEP);
            }
        } else if (pet->asleep &&
                   pet->energy >= PET_AUTO_WAKE_ENERGY &&
                   (pet_is_auto_sleeping(pet) ||
                    (s_sleep_started_ms[i] != 0 &&
                     now_ms() - s_sleep_started_ms[i] >=
                         PET_MANUAL_SLEEP_MIN_MS)) &&
                   !(has_time && sleep_window_for_pet(pet, &local_time))) {
            pet->asleep = false;
            pet->evolution_flags &=
                (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                            PET_STATE_FLAG_NIGHT_SLEEP);
            s_sleep_started_ms[i] = 0;
            s_manual_wake_hold_until_ms[i] = 0;
            changed = true;
            if (i == s_pet_index) {
                app_note_pet_wake(false);
                if (notify) {
                    app_show_toast(i18n_text(I18N_AUTO_WAKE), 1800);
                    pet_audio_play(PET_VOICE_WAKE);
                }
            } else {
                clear_wake_grumpy(i);
            }
        }
    }
    if (changed) {
        app_save_pet(false);
    }
}

static void reset_roster_slot_runtime(uint8_t pet_index)
{
    if (pet_index >= PET_ROSTER_MAX) {
        return;
    }
    s_schedule_initialized[pet_index] = false;
    s_schedule_night[pet_index] = false;
    s_manual_sleep_choice[pet_index] = false;
    s_next_auto_play_ms[pet_index] = 0;
    s_wake_grumpy_until_ms[pet_index] = 0;
    s_wake_grumpy_pets_remaining[pet_index] = 0;
    s_sleep_started_ms[pet_index] = 0;
    s_manual_wake_hold_until_ms[pet_index] = 0;
    g_app.home_pet_ready_ms[pet_index] = 0;
    travel_daily_state_default(&g_app.travel_daily.pets[pet_index]);
    memset(&g_app.interactions[pet_index], 0,
           sizeof(g_app.interactions[pet_index]));
    pet_mood_combo_default(&g_app.mood_combos[pet_index]);
}

static void reset_all_roster_runtime(void)
{
    memset(s_schedule_initialized, 0, sizeof(s_schedule_initialized));
    memset(s_schedule_night, 0, sizeof(s_schedule_night));
    memset(s_manual_sleep_choice, 0, sizeof(s_manual_sleep_choice));
    memset(s_next_auto_play_ms, 0, sizeof(s_next_auto_play_ms));
    memset(s_wake_grumpy_until_ms, 0, sizeof(s_wake_grumpy_until_ms));
    memset(s_wake_grumpy_pets_remaining, 0,
           sizeof(s_wake_grumpy_pets_remaining));
    memset(s_sleep_started_ms, 0, sizeof(s_sleep_started_ms));
    memset(s_manual_wake_hold_until_ms, 0,
           sizeof(s_manual_wake_hold_until_ms));
    memset(g_app.home_pet_ready_ms, 0,
           sizeof(g_app.home_pet_ready_ms));
    memset(g_app.interactions, 0, sizeof(g_app.interactions));
    memset(g_app.mood_combos, 0, sizeof(g_app.mood_combos));
}

/* Active-slot switches keep per-pet sleep clocks; structural changes use
 * app_roster_entry_added(), app_roster_entry_removed(), or app_roster_reset(). */
void app_roster_changed(void)
{
    pet_audio_reset();
    s_view.home_speech_until_ms = 0;
    ui_reset_home_animation();
    s_attention_announced = false;
    s_last_recovery_notice_ms = 0;
    s_pending_event_accepted = false;
    s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
    world_event_manager_init(&s_world_events, now_ms());
    s_autonomy_quiet_until_ms = 0;
    s_wake_grace_until_ms = 0;
    s_mood_reward_notice_at_ms = 0;
    schedule_next_auto_travel();
    defer_autonomy_for_newborn();
}

void app_roster_reset(void)
{
    reset_all_roster_runtime();
    app_roster_changed();
}

void app_roster_entry_added(uint8_t pet_index)
{
    reset_roster_slot_runtime(pet_index);
    app_roster_changed();
}

void app_roster_entry_removed(uint8_t removed_index)
{
    if (removed_index >= PET_ROSTER_MAX ||
        removed_index > s_pet_count) {
        return;
    }
    for (uint8_t i = removed_index; i < s_pet_count; ++i) {
        s_schedule_initialized[i] = s_schedule_initialized[i + 1];
        s_schedule_night[i] = s_schedule_night[i + 1];
        s_manual_sleep_choice[i] = s_manual_sleep_choice[i + 1];
        s_next_auto_play_ms[i] = s_next_auto_play_ms[i + 1];
        s_wake_grumpy_until_ms[i] = s_wake_grumpy_until_ms[i + 1];
        s_wake_grumpy_pets_remaining[i] =
            s_wake_grumpy_pets_remaining[i + 1];
        s_sleep_started_ms[i] = s_sleep_started_ms[i + 1];
        s_manual_wake_hold_until_ms[i] =
            s_manual_wake_hold_until_ms[i + 1];
        g_app.home_pet_ready_ms[i] = g_app.home_pet_ready_ms[i + 1];
        g_app.interactions[i] = g_app.interactions[i + 1];
        g_app.mood_combos[i] = g_app.mood_combos[i + 1];
        g_app.travel_reports.pets[i] =
            g_app.travel_reports.pets[i + 1];
        g_app.travel_daily.pets[i] =
            g_app.travel_daily.pets[i + 1];
    }
    if (s_pet_count < PET_ROSTER_MAX) {
        travel_report_state_default(
            &g_app.travel_reports.pets[s_pet_count]);
    }
    reset_roster_slot_runtime(s_pet_count);
    save_travel_daily_roster();
    app_roster_changed();
}

/*
 * Put every restable roster pet to sleep before the device powers down. This
 * runs from app_prepare_deep_sleep, shared by manual deep sleep, idle
 * auto-sleep, software power-off and the periodic maintenance wake, so all
 * pets recover energy/happiness while the device is off instead of only the
 * active one. Pets already working a shift, hospitalized or still eggs are
 * left untouched. The AUTO_SLEEP flag lets apply_energy_sleep_schedule wake
 * them again once rested (energy >= PET_AUTO_WAKE_ENERGY).
 */
static void app_force_restable_pets_to_sleep(void)
{
    if (s_pet_count == 0) {
        return;
    }
    uint32_t now = now_ms();
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        pet_state_t *pet = &g_app.roster.pets[i];
        if (pet->stage == PET_STAGE_EGG || pet_is_hospitalized(pet) ||
            g_app.works.pets[i].status == WORK_STATUS_WORKING) {
            continue;
        }
        pet->asleep = true;
        pet->evolution_flags &=
            (uint16_t)~(PET_STATE_FLAG_AUTO_SLEEP |
                        PET_STATE_FLAG_NIGHT_SLEEP);
        pet->evolution_flags |= PET_STATE_FLAG_AUTO_SLEEP;
        s_sleep_started_ms[i] = now;
        s_manual_wake_hold_until_ms[i] = 0;
    }
}

void app_prepare_deep_sleep(void)
{
    app_social_stop();
    imu_service_enter_sleep();
    app_force_restable_pets_to_sleep();
    if (s_pet_count > 0) {
        for (uint8_t i = 0; i < s_pet_count; ++i) {
            pet_state_t *pet = &g_app.roster.pets[i];
            if (pet->asleep && scheduled_night_for_pet(pet)) {
                pet->evolution_flags &=
                    (uint16_t)~PET_STATE_FLAG_AUTO_SLEEP;
                pet->evolution_flags |= PET_STATE_FLAG_NIGHT_SLEEP;
            }
        }
        s_sleep_started_ms[s_pet_index] = 0;
        s_manual_wake_hold_until_ms[s_pet_index] = 0;
    }
    save_clock_checkpoint();
    app_save_activity();
}

bool app_work_blocks_travel(void)
{
    if (s_pet_count == 0) {
        return false;
    }
    if (s_work.status != WORK_STATUS_IDLE) {
        return true;
    }
    if (!s_work.auto_work) {
        return false;
    }
    time_t epoch;
    pet_career_t career = pet_career_get(&s_pet);
    return career != PET_CAREER_NONE &&
           pet_career_level(&s_pet) >= 5 &&
           s_pet.stage >= PET_STAGE_ADULT &&
           time_service_get_epoch(&epoch) &&
           work_is_scheduled_day(career, epoch);
}

static void app_update_work_schedule(void)
{
    if (s_pet_count == 0) {
        return;
    }
    time_t epoch;
    struct tm local_time;
    if (!time_service_get_epoch(&epoch) ||
        !time_service_get_local_tm(&local_time)) {
        return;
    }
    bool changed = false;
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        work_state_t *work = &g_app.works.pets[i];
        pet_state_t *pet = &g_app.roster.pets[i];
        pet_career_t career = pet_career_get(pet);
        if (g_app.travels.pets[i].active ||
            g_app.travels.pets[i].report_ready != TRAVEL_REPORT_NONE ||
            (i == s_pet_index && s_screen != APP_SCREEN_HOME)) {
            continue;
        }
        if (work_start(work, pet, career, epoch, &local_time) ==
            WORK_START_OK) {
            changed = true;
            if (i == s_pet_index) {
                app_show_toast(i18n_text(I18N_WORKING), 1800);
                pet_audio_play(PET_VOICE_HAPPY);
            }
        }
    }
    if (changed) {
        app_save_pet(false);
    }
}

static void reconcile_clock_after_power_loss(void)
{
    if (!s_clock_recovery_pending) {
        return;
    }
    time_t current;
    if (!time_service_get_epoch(&current)) {
        return;
    }

    uint32_t now_epoch = (uint32_t)current;
    uint32_t wall_elapsed = now_epoch > s_clock_recovery_epoch
                                ? now_epoch - s_clock_recovery_epoch : 0;
    uint32_t missing = wall_elapsed > s_clock_recovery_applied
                           ? wall_elapsed - s_clock_recovery_applied : 0;
    s_clock_recovery_pending = false;
    if (missing > 0) {
        ESP_LOGI(TAG, "recovered %lu seconds from wall-clock checkpoint",
                 (unsigned long)missing);
        app_update_pet_clock(missing);
    }
    storage_save_clock_epoch(now_epoch);
    app_save_pet(false);
}

static void start_game_internal(game_kind_t kind, bool allow_resting)
{
    g_app.compact_menu_active = false;
    g_app.compact_menu_context = UI_COMPACT_MENU_PAGE;
    g_app.compact_menu_index = 0;
    bool test_mode =
        s_allow_next_world_boss_test && kind == GAME_WORLD_BOSS;
    s_allow_next_world_boss_test = false;
    s_world_boss_test_mode = false;
    if (s_pet.stage == PET_STAGE_EGG) {
        app_show_toast(i18n_text(APP_COMPACT_INPUT ? I18N_A_HATCH_COMPACT
                                                   : I18N_A_HATCH),
                       1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_pet.asleep && !allow_resting) {
        app_show_toast(i18n_text(I18N_GOOD_NIGHT), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_travel.active) {
        app_show_toast(i18n_text(I18N_TRAVELING), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (pet_is_hospitalized(&s_pet)) {
        app_show_toast(i18n_text(I18N_HOSPITAL), 1600);
        audio_play(AUDIO_FX_ALERT);
        return;
    }
    bool event_only_game = kind == GAME_WORLD_BOSS;
    bool social_only_game = kind == GAME_COOP_BREAKOUT;
    if (event_only_game && !test_mode && s_pet.stage < PET_STAGE_TEEN) {
        app_show_toast(i18n_text(I18N_GROW_MORE), 1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (!event_only_game && !social_only_game) {
        ui_arcade_item_t arcade_item = app_arcade_item_for_game_kind(kind);
        if (arcade_item >= UI_ARCADE_COUNT ||
            !ui_arcade_unlocked(&s_pet, arcade_item)) {
            app_show_toast(i18n_text(I18N_GROW_MORE), 1800);
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
    }
    if (s_pet.hygiene < 150) {
        app_show_toast(i18n_text(I18N_NEED_CLEAN), 1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_pet.hunger < 120) {
        app_show_toast(i18n_text(I18N_NEED_FOOD), 1800);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    bool calm_game = kind == GAME_MEMORY || kind == GAME_FISH ||
                     kind == GAME_GOMOKU;
    if (s_pet.sick && !calm_game) {
        app_show_toast(i18n_text(I18N_SICK), 1800);
        audio_play(AUDIO_FX_ALERT);
        return;
    }
    if (s_pet.frailty_seconds > 0 && !calm_game) {
        app_show_toast(i18n_text(I18N_REST_FIRST), 1800);
        audio_play(AUDIO_FX_ALERT);
        return;
    }
    bool strenuous_game = kind == GAME_BATTLE ||
                          kind == GAME_WORLD_BOSS || kind == GAME_RPG ||
                          kind == GAME_SURVIVOR;
    uint16_t minimum_energy =
        calm_game ? 25 : strenuous_game ? 120 : 100;
    if (s_pet.energy < minimum_energy && !allow_resting) {
        app_show_toast(i18n_text(I18N_TOO_TIRED), 1800);
        audio_play(AUDIO_FX_ALERT);
        return;
    }

    s_toast_until_ms = 0;
    s_toast[0] = '\0';
    s_game_kind = kind;
    s_game_has_activity = false;
    s_game_countdown_active = true;
    s_game_ready_ms = now_ms() + GAME_START_COUNTDOWN_MS;
    s_screen = APP_SCREEN_GAME;
    s_world_boss_test_mode = test_mode;
    switch (kind) {
    case GAME_DINO:
        dino_game_start(&s_game.dino, s_pet.best_dino_score);
        break;
    case GAME_TRAIN:
        train_game_start(&s_game.train, s_pet.best_train_score);
        break;
    case GAME_BATTLE:
        battle_game_start(&s_game.battle, s_pet.strength, s_weapons.equipped,
                          weapon_attack_bonus((pet_weapon_t)s_weapons.equipped),
                          s_pet.best_battle_score);
        break;
    case GAME_MEMORY:
        memory_game_start(&s_game.memory, s_pet.best_memory_score);
        break;
    case GAME_RHYTHM:
        rhythm_game_start(&s_game.rhythm, s_pet.best_rhythm_score);
        break;
    case GAME_JUMP: {
        uint8_t jump_stage =
            s_pet.stage >= PET_STAGE_BABY && s_pet.stage <= PET_STAGE_ADULT
                ? (uint8_t)(s_pet.stage - PET_STAGE_BABY)
                : 0;
        jump_game_start(&s_game.jump, s_pet.best_jump_score,
                        s_pet.path, jump_stage);
        break;
    }
    case GAME_FISH:
        fish_game_start(&s_game.fish, s_pet.best_fish_score);
        break;
    case GAME_DIG:
        dig_game_start(&s_game.dig, s_pet.best_dig_score);
        break;
    case GAME_SNACK:
        snack_catch_start(&s_game.snack, s_pet.best_snack_score);
        break;
    case GAME_SIMON:
        simon_game_start(&s_game.simon, s_pet.best_simon_score);
        break;
    case GAME_EXPLORE:
        explore_game_start(&s_game.explore, s_pet.best_explore_score,
                           s_pet.explore_found_mask);
        break;
    case GAME_GOMOKU:
        gomoku_game_start(&s_game.gomoku, &s_pet, esp_random());
        break;
    case GAME_WORLD_BOSS:
        world_boss_game_start(&s_game.world_boss, s_pet.stage, s_pet.strength,
                              s_weapons.equipped,
                              weapon_attack_bonus((pet_weapon_t)s_weapons.equipped),
                              s_pet.best_boss_score);
        break;
    case GAME_RPG:
        rpg_game_start(&s_game.rpg, &s_pet.rpg, &s_pet, &s_weapons,
                       esp_random());
        break;
    case GAME_PARKOUR:
        parkour_game_start(&s_game.parkour, s_pet.path,
                           s_pet.stage >= PET_STAGE_BABY &&
                                   s_pet.stage <= PET_STAGE_ADULT
                               ? (uint8_t)(s_pet.stage - PET_STAGE_BABY) : 0);
        break;
    case GAME_PINBALL:
        pinball_game_start(&s_game.pinball);
        break;
    case GAME_FLAPPY:
        flappy_game_start(
            &s_game.flappy, s_pet.path,
            s_pet.stage >= PET_STAGE_BABY && s_pet.stage <= PET_STAGE_ADULT
                ? (uint8_t)(s_pet.stage - PET_STAGE_BABY)
                : 0,
            0);
        break;
    case GAME_SURVIVOR:
        survivor_game_start(&s_game.survivor, esp_random(), 1, 0,
                            s_pet.path, s_pet.stage);
        break;
    case GAME_COOP_BREAKOUT:
        coop_breakout_game_start(&s_game.breakout, esp_random(), 0, true);
        break;
    default:
        break;
    }
    float difficulty = 0.65f + (float)s_pet.stage * 0.08f;
    switch (kind) {
    case GAME_DINO:
        s_game.dino.obstacle_speed *= difficulty;
        break;
    case GAME_TRAIN:
        s_game.train.marker_speed *= difficulty;
        break;
    case GAME_BATTLE:
        s_game.battle.max_enemy_hp = (uint16_t)(s_game.battle.max_enemy_hp * difficulty);
        s_game.battle.enemy_hp = s_game.battle.max_enemy_hp;
        break;
    case GAME_FISH:
        s_game.fish.marker_speed *= difficulty;
        break;
    default:
        break;
    }
    audio_play(AUDIO_FX_CONFIRM);
}

void app_start_game(game_kind_t kind)
{
    start_game_internal(kind, false);
}

void app_start_coop_game(void)
{
    start_game_internal(GAME_SURVIVOR, true);
}

void app_start_coop_breakout_game(uint32_t seed, uint8_t local_player)
{
    start_game_internal(GAME_COOP_BREAKOUT, true);
    if (s_screen == APP_SCREEN_GAME &&
        s_game_kind == GAME_COOP_BREAKOUT) {
        coop_breakout_game_start(&s_game.breakout, seed, local_player,
                                 local_player == 0);
    }
}

void app_start_world_boss_test(void)
{
#if APP_GAME_TEST_UNLOCK
    s_allow_next_world_boss_test = true;
    app_start_game(GAME_WORLD_BOSS);
    s_allow_next_world_boss_test = false;
#endif
}

bool app_game_exit_requested(void)
{
    switch (s_game_kind) {
    case GAME_DINO:
        return s_game.dino.exit_requested;
    case GAME_TRAIN:
        return s_game.train.exit_requested;
    case GAME_BATTLE:
        return s_game.battle.exit_requested;
    case GAME_MEMORY:
        return s_game.memory.exit_requested;
    case GAME_RHYTHM:
        return s_game.rhythm.exit_requested;
    case GAME_JUMP:
        return s_game.jump.exit_requested;
    case GAME_FISH:
        return s_game.fish.exit_requested;
    case GAME_DIG:
        return s_game.dig.exit_requested;
    case GAME_SNACK:
        return s_game.snack.exit_requested;
    case GAME_SIMON:
        return s_game.simon.exit_requested;
    case GAME_EXPLORE:
        return s_game.explore.exit_requested;
    case GAME_GOMOKU:
        return s_game.gomoku.exit_requested;
    case GAME_WORLD_BOSS:
        return s_game.world_boss.exit_requested;
    case GAME_RPG:
        return rpg_game_exit_requested(&s_game.rpg);
    case GAME_PARKOUR:
        return s_game.parkour.exit_requested;
    case GAME_PINBALL:
        return s_game.pinball.exit_requested;
    case GAME_FLAPPY:
        return s_game.flappy.exit_requested;
    case GAME_SURVIVOR:
        return s_game.survivor.exit_requested;
    case GAME_COOP_BREAKOUT:
        return s_game.breakout.exit_requested;
    default:
        return false;
    }
}

bool app_game_is_complete(void)
{
    if (s_pending_event_accepted) {
        return false;
    }
    switch (s_game_kind) {
    case GAME_DINO:
        return s_game.dino.game_over;
    case GAME_TRAIN:
        return s_game.train.complete;
    case GAME_BATTLE:
        return s_game.battle.complete;
    case GAME_MEMORY:
        return s_game.memory.complete;
    case GAME_RHYTHM:
        return s_game.rhythm.complete;
    case GAME_JUMP:
        return s_game.jump.game_over;
    case GAME_FISH:
        return s_game.fish.complete;
    case GAME_DIG:
        return s_game.dig.complete;
    case GAME_SNACK:
        return s_game.snack.complete;
    case GAME_SIMON:
        return s_game.simon.complete;
    case GAME_EXPLORE:
        return s_game.explore.complete;
    case GAME_GOMOKU:
        return s_game.gomoku.phase == GOMOKU_PHASE_COMPLETE;
    case GAME_WORLD_BOSS:
        return s_game.world_boss.complete;
    case GAME_PARKOUR:
        return s_game.parkour.game_over;
    case GAME_PINBALL:
        return s_game.pinball.game_over;
    case GAME_FLAPPY:
        return s_game.flappy.complete;
    case GAME_SURVIVOR:
        return s_game.survivor.complete;
    case GAME_COOP_BREAKOUT:
        return s_game.breakout.complete;
    default:
        return false;
    }
}

void app_restart_game(void)
{
    game_kind_t previous = s_game_kind;
    if (previous == GAME_NONE || previous == GAME_RPG ||
        previous == GAME_COOP_BREAKOUT) {
        return;
    }
    bool world_boss_test =
        previous == GAME_WORLD_BOSS && s_world_boss_test_mode;
    app_finish_game();
    if (world_boss_test) {
        app_start_world_boss_test();
    } else {
        app_start_game(previous);
    }
}

static bool career_matches_game(pet_career_t career, game_kind_t kind)
{
    switch (career) {
    case PET_CAREER_EXPLORER:
        return kind == GAME_DIG || kind == GAME_EXPLORE;
    case PET_CAREER_CHEF:
        return kind == GAME_SNACK;
    case PET_CAREER_ARTIST:
        return kind == GAME_RHYTHM || kind == GAME_GOMOKU;
    case PET_CAREER_ATHLETE:
        return kind == GAME_DINO || kind == GAME_TRAIN ||
               kind == GAME_BATTLE || kind == GAME_JUMP ||
               kind == GAME_WORLD_BOSS || kind == GAME_PARKOUR ||
               kind == GAME_PINBALL || kind == GAME_FLAPPY ||
               kind == GAME_SURVIVOR;
    case PET_CAREER_SCHOLAR:
        return kind == GAME_MEMORY || kind == GAME_SIMON ||
               kind == GAME_FISH;
    default:
        return false;
    }
}

static int career_scale_reward(int value, uint8_t bonus_percent)
{
    return value > 0
               ? (int)(((int64_t)value * (100u + bonus_percent)) / 100u)
               : value;
}

static void apply_career_game_bonus(pet_game_reward_t *reward,
                                    uint8_t mastery_gain)
{
    pet_career_t career = pet_career_get(&s_pet);
    if (career == PET_CAREER_NONE ||
        !career_matches_game(career, s_game_kind)) {
        return;
    }
    uint8_t bonus = pet_career_bonus_percent(&s_pet);
    reward->coins = career_scale_reward(reward->coins, bonus);
    reward->happiness = career_scale_reward(reward->happiness, bonus);
    reward->strength = career_scale_reward(reward->strength, bonus);
    reward->health = career_scale_reward(reward->health, bonus);
    app_add_career_mastery(s_pet_index, mastery_gain);
}

void app_finish_game(void)
{
    s_game_countdown_active = false;
    if (s_game_kind == GAME_RPG) {
        s_world_boss_test_mode = false;
        audio_stop_bgm();
        if (pet_career_get(&s_pet) == PET_CAREER_EXPLORER) {
            app_add_career_mastery(s_pet_index, 3);
        }
        app_save_pet(true);
        s_game_kind = GAME_NONE;
        s_game_has_activity = false;
        s_screen = APP_SCREEN_ARCADE;
        schedule_post_autonomy_gap();
        return;
    }
    if (!s_game_has_activity) {
        s_world_boss_test_mode = false;
        s_pending_event_accepted = false;
        s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
        s_game_kind = GAME_NONE;
        if (app_social_coop_game_active()) {
            app_social_coop_game_finished();
        } else {
            s_screen = APP_SCREEN_ARCADE;
        }
        schedule_post_autonomy_gap();
        app_show_toast(i18n_text(I18N_NO_REWARD), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }

    game_result_t result = {0};
    switch (s_game_kind) {
    case GAME_DINO:
        result = dino_game_result(&s_game.dino);
        if (s_game.dino.best > s_pet.best_dino_score) {
            s_pet.best_dino_score = s_game.dino.best;
        }
        break;
    case GAME_TRAIN:
        result = train_game_result(&s_game.train);
        if (s_game.train.best > s_pet.best_train_score) {
            s_pet.best_train_score = s_game.train.best;
        }
        ++s_pet.training_count;
        break;
    case GAME_BATTLE:
        result = battle_game_result(&s_game.battle);
        if (s_game.battle.best > s_pet.best_battle_score) {
            s_pet.best_battle_score = s_game.battle.best;
        }
        break;
    case GAME_MEMORY:
        result = memory_game_result(&s_game.memory);
        if (s_game.memory.best > s_pet.best_memory_score) {
            s_pet.best_memory_score = s_game.memory.best;
        }
        break;
    case GAME_RHYTHM:
        result = rhythm_game_result(&s_game.rhythm);
        if (s_game.rhythm.best > s_pet.best_rhythm_score) {
            s_pet.best_rhythm_score = s_game.rhythm.best;
        }
        break;
    case GAME_JUMP:
        result = jump_game_result(&s_game.jump);
        if (s_game.jump.best > s_pet.best_jump_score) {
            s_pet.best_jump_score = s_game.jump.best;
        }
        break;
    case GAME_FISH:
        result = fish_game_result(&s_game.fish);
        if (s_game.fish.best > s_pet.best_fish_score) {
            s_pet.best_fish_score = s_game.fish.best;
        }
        break;
    case GAME_DIG:
        result = dig_game_result(&s_game.dig);
        if (s_game.dig.best > s_pet.best_dig_score) {
            s_pet.best_dig_score = s_game.dig.best;
        }
        break;
    case GAME_SNACK:
        result = snack_catch_result(&s_game.snack);
        if (s_game.snack.best > s_pet.best_snack_score) {
            s_pet.best_snack_score = s_game.snack.best;
        }
        break;
    case GAME_SIMON:
        result = simon_game_result(&s_game.simon);
        if (s_game.simon.best > s_pet.best_simon_score) {
            s_pet.best_simon_score = s_game.simon.best;
        }
        break;
    case GAME_EXPLORE:
        result = explore_game_result(&s_game.explore);
        if (s_game.explore.best > s_pet.best_explore_score) {
            s_pet.best_explore_score = s_game.explore.best;
        }
        break;
    case GAME_GOMOKU:
        result = gomoku_game_result(&s_game.gomoku);
        break;
    case GAME_WORLD_BOSS:
        result = world_boss_game_result(&s_game.world_boss);
        if (s_game.world_boss.best > s_pet.best_boss_score) {
            s_pet.best_boss_score = s_game.world_boss.best;
        }
        break;
    case GAME_PARKOUR:
        result = parkour_game_result(&s_game.parkour);
        break;
    case GAME_PINBALL:
        result = pinball_game_result(&s_game.pinball);
        break;
    case GAME_FLAPPY:
        result = flappy_game_result(&s_game.flappy);
        break;
    case GAME_SURVIVOR:
        result = survivor_game_result(&s_game.survivor);
        break;
    case GAME_COOP_BREAKOUT:
        result = coop_breakout_game_result(&s_game.breakout);
        break;
    default:
        break;
    }

    if (result.energy < 0) {
        result.energy = -app_scale_game_energy_cost(-result.energy);
    }

    uint8_t weapon_uses = 0;
    if (s_game_kind == GAME_BATTLE) {
        weapon_uses = s_game.battle.weapon_uses;
    } else if (s_game_kind == GAME_WORLD_BOSS) {
        weapon_uses = s_game.world_boss.weapon_uses;
    }
    pet_weapon_t broken_weapon =
        weapon_use_durability(&s_weapons, weapon_uses);
    bool world_boss_test =
        s_game_kind == GAME_WORLD_BOSS && s_world_boss_test_mode;
    pet_weapon_t unlocked_weapon =
        s_game_kind == GAME_WORLD_BOSS && result.victory && !world_boss_test
            ? weapon_unlock(&s_weapons, PET_WEAPON_ANCIENT_FANG)
            : PET_WEAPON_NONE;
    s_world_boss_test_mode = false;

    uint8_t stage_percent[] = {70, 80, 95, 110, 125};
    int stage_bonus = stage_percent[s_pet.stage <= PET_STAGE_ADULT ? s_pet.stage : 0];
    int path_bonus = 100;
    if (s_pet.path == PET_PATH_CARING &&
        (s_game_kind == GAME_MEMORY || s_game_kind == GAME_FISH ||
         s_game_kind == GAME_GOMOKU)) {
        path_bonus = 130;
    } else if (s_pet.path == PET_PATH_BATTLE &&
               (s_game_kind == GAME_TRAIN || s_game_kind == GAME_BATTLE ||
                s_game_kind == GAME_JUMP || s_game_kind == GAME_WORLD_BOSS ||
                s_game_kind == GAME_PARKOUR ||
                s_game_kind == GAME_FLAPPY)) {
        path_bonus = 130;
    } else if (s_pet.path == PET_PATH_BALANCED) {
        path_bonus = 110;
    }
    int reward_percent = stage_bonus * path_bonus / 100;
    if (result.score > 0) {
        result.score = result.score * reward_percent / 100;
    }
    result.coins = app_scale_game_coin_reward(result.coins);
    if (result.coins > 0) {
        result.coins = result.coins * reward_percent / 100;
    }
    if (result.happiness > 0) {
        result.happiness = result.happiness * reward_percent / 100;
    }
    if (result.strength > 0) {
        result.strength = result.strength * reward_percent / 100;
    }

    pet_game_reward_t reward = {
        .score = result.score,
        .coins = result.coins,
        .happiness = result.happiness,
        .energy = result.energy,
        .strength = result.strength,
        .health = result.health,
        .seeds = result.seeds,
        .seed_mask = {
            result.seed_mask[0], result.seed_mask[1], result.seed_mask[2],
            result.seed_mask[3], result.seed_mask[4], result.seed_mask[5],
            result.seed_mask[6], result.seed_mask[7], result.seed_mask[8],
            result.seed_mask[9],
        },
        .victory = result.victory,
        .count_battle_win = s_game_kind == GAME_BATTLE && result.victory,
    };
    bool event_mission =
        s_pending_event_accepted &&
        s_pending_event_outcome != WORLD_EVENT_OUTCOME_NONE;
    int event_coin_bonus = event_mission
        ? world_event_add_completion_reward(s_pending_event_type, &result, &reward)
        : 0;
    uint8_t game_index =
        s_game_kind >= GAME_DINO && s_game_kind <= GAME_GOMOKU
            ? (uint8_t)(s_game_kind - GAME_DINO) :
        s_game_kind == GAME_PARKOUR ? UI_ARCADE_PARKOUR :
        s_game_kind == GAME_PINBALL ? UI_ARCADE_PINBALL :
        s_game_kind == GAME_FLAPPY ? UI_ARCADE_FLAPPY :
        s_game_kind == GAME_SURVIVOR ? UI_ARCADE_SURVIVOR : UINT8_MAX;
    bool favorite_game =
        pet_profile_record_game(&s_profile, &s_pet, game_index,
                                s_game_kind == GAME_EXPLORE,
                                current_day_key(), current_day_period());
    uint8_t skill_level = s_game_kind == GAME_EXPLORE
                              ? pet_profile_explore_level(&s_profile, &s_pet)
                              : pet_profile_play_level(&s_profile);
    uint8_t skill_percent = pet_profile_skill_bonus_percent(skill_level);
    if (reward.coins > 0) {
        reward.coins = reward.coins * skill_percent / 100;
    }
    if (favorite_game) {
        reward.happiness += 25;
    }
    apply_career_game_bonus(
        &reward, result.score >= 800 ? 3 : result.score >= 200 ? 2 : 1);
    int coin_cap = (int)GAME_COIN_REWARD_CAP;
    if (s_game_kind == GAME_WORLD_BOSS) {
        coin_cap = result.victory
                       ? (int)WORLD_BOSS_WIN_COIN_CAP
                       : (int)WORLD_BOSS_LOSS_COIN_CAP;
    }
    reward.coins = app_cap_game_coin_reward_to(reward.coins, coin_cap);
    pet_apply_game_reward(&s_pet, &reward);
    app_save_pet(true);
    if (broken_weapon != PET_WEAPON_NONE) {
        app_show_toast(i18n_text(
                           weapon_is_special(broken_weapon)
                               ? I18N_SPECIAL_BROKEN : I18N_WEAPON_BROKEN),
                       2200);
    } else if (unlocked_weapon != PET_WEAPON_NONE) {
        snprintf(s_toast, sizeof(s_toast), "%s %s", i18n_text(I18N_OBTAINED),
                 ui_weapon_name(unlocked_weapon));
        s_toast_until_ms = now_ms() + 2400;
    } else if (event_mission && event_coin_bonus > 0) {
        snprintf(s_toast, sizeof(s_toast), "%s +%d", i18n_text(I18N_EVENT_REWARD),
                 event_coin_bonus);
        s_toast_until_ms = now_ms() + 2400;
    } else {
        show_score_toast(result.score);
    }
    audio_play(result.victory ? AUDIO_FX_WIN : AUDIO_FX_LOSE);
    pet_audio_play(result.victory ? PET_VOICE_HAPPY : PET_VOICE_TIRED);
    s_pending_event_accepted = false;
    s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
    s_game_kind = GAME_NONE;
    s_game_has_activity = false;
    if (app_social_coop_game_active()) {
        app_social_coop_game_finished();
    } else {
        s_screen = APP_SCREEN_ARCADE;
    }
    schedule_post_autonomy_gap();
}

static game_kind_t event_outcome_game(world_event_outcome_t outcome)
{
    switch (outcome) {
    case WORLD_EVENT_OUTCOME_DINO:
        return GAME_DINO;
    case WORLD_EVENT_OUTCOME_TRAIN:
        return GAME_TRAIN;
    case WORLD_EVENT_OUTCOME_BATTLE:
        return GAME_BATTLE;
    case WORLD_EVENT_OUTCOME_MEMORY:
        return GAME_MEMORY;
    case WORLD_EVENT_OUTCOME_RHYTHM:
        return GAME_RHYTHM;
    case WORLD_EVENT_OUTCOME_JUMP:
        return GAME_JUMP;
    case WORLD_EVENT_OUTCOME_FISH:
        return GAME_FISH;
    case WORLD_EVENT_OUTCOME_DIG:
        return GAME_DIG;
    case WORLD_EVENT_OUTCOME_EXPLORE:
        return GAME_EXPLORE;
    case WORLD_EVENT_OUTCOME_SNACK:
        return GAME_SNACK;
    case WORLD_EVENT_OUTCOME_BOSS:
        return GAME_WORLD_BOSS;
    case WORLD_EVENT_OUTCOME_PARKOUR:
        return GAME_PARKOUR;
    default:
        return GAME_NONE;
    }
}

bool app_start_pending_world_event_game(void)
{
    if (!s_pending_event_accepted) {
        app_dismiss_event_result();
        return false;
    }
    game_kind_t kind = event_outcome_game(s_pending_event_outcome);
    if (kind == GAME_NONE) {
        app_dismiss_event_result();
        return false;
    }
    app_start_game(kind);
    return s_screen == APP_SCREEN_GAME;
}

void app_dismiss_event_result(void)
{
    s_pending_event_accepted = false;
    s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
    s_screen = APP_SCREEN_HOME;
    schedule_post_autonomy_gap();
    audio_play(AUDIO_FX_CANCEL);
}

void app_accept_world_event(void)
{
    const char *toast = NULL;
    s_pending_event_type = s_world_events.type;
    world_event_outcome_t outcome =
        world_event_accept(&s_world_events, &s_pet, now_ms(), &toast);
    s_pending_event_outcome = outcome;
    s_pending_event_accepted = true;
    s_screen = APP_SCREEN_EVENT_RESULT;
    if (toast != NULL && toast[0] != '\0') {
        app_show_toast(toast, 1800);
    }
    app_save_pet(false);
    audio_play(AUDIO_FX_CONFIRM);
}

void app_reject_world_event(void)
{
    s_pending_event_type = s_world_events.type;
    const char *toast = world_event_reject(&s_world_events, &s_pet, now_ms());
    s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
    s_pending_event_accepted = false;
    s_screen = APP_SCREEN_HOME;
    s_view.event_choice = 0;
    schedule_post_autonomy_gap();
    if (toast != NULL && toast[0] != '\0') {
        app_show_toast(toast, 1600);
    }
    app_save_pet(false);
    audio_play(AUDIO_FX_CANCEL);
}

static uint8_t game_motion_update_steps(void)
{
    switch (s_game_kind) {
    case GAME_DINO:
    case GAME_TRAIN:
    case GAME_BATTLE:
    case GAME_JUMP:
    case GAME_FISH:
    case GAME_SNACK:
    case GAME_EXPLORE:
    case GAME_WORLD_BOSS:
    case GAME_RPG:
    case GAME_PARKOUR:
    case GAME_PINBALL:
    case GAME_SURVIVOR:
        return (uint8_t)(GAME_MOTION_TIME_PERCENT / 100u);
    default:
        return 1;
    }
}

void app_update_game_state(uint32_t elapsed_ms)
{
    switch (s_game_kind) {
    case GAME_DINO:
        dino_game_update(&s_game.dino, elapsed_ms);
        break;
    case GAME_TRAIN:
        train_game_update(&s_game.train, elapsed_ms);
        break;
    case GAME_BATTLE:
        battle_game_update(&s_game.battle, elapsed_ms);
        break;
    case GAME_MEMORY:
        memory_game_update(&s_game.memory, elapsed_ms);
        break;
    case GAME_RHYTHM:
        rhythm_game_update(&s_game.rhythm, elapsed_ms);
        break;
    case GAME_JUMP:
        jump_game_update(&s_game.jump, elapsed_ms);
        break;
    case GAME_FISH:
        fish_game_update(&s_game.fish, elapsed_ms);
        break;
    case GAME_DIG:
        dig_game_update(&s_game.dig, elapsed_ms);
        break;
    case GAME_SNACK: {
        float old_player_x = s_game.snack.player_x;
        snack_catch_update(&s_game.snack, elapsed_ms);
        if (old_player_x != s_game.snack.player_x ||
            s_game.snack.caught > 0 || s_game.snack.score > 0) {
            s_game_has_activity = true;
        }
        break;
    }
    case GAME_SIMON:
        simon_game_update(&s_game.simon, elapsed_ms);
        break;
    case GAME_EXPLORE:
        explore_game_update(&s_game.explore, elapsed_ms);
        break;
    case GAME_GOMOKU:
        gomoku_game_update(&s_game.gomoku, elapsed_ms);
        break;
    case GAME_WORLD_BOSS:
        world_boss_game_update(&s_game.world_boss, elapsed_ms);
        break;
    case GAME_RPG:
        rpg_game_update(&s_game.rpg, elapsed_ms);
        break;
    case GAME_PARKOUR:
        parkour_game_update(&s_game.parkour, elapsed_ms);
        break;
    case GAME_PINBALL:
        pinball_game_update(&s_game.pinball, elapsed_ms);
        break;
    case GAME_FLAPPY:
        flappy_game_update(&s_game.flappy, elapsed_ms);
        break;
    case GAME_SURVIVOR:
        survivor_game_update(&s_game.survivor, elapsed_ms);
        break;
    case GAME_COOP_BREAKOUT: {
        uint8_t input = 0;
        if (input_is_down(INPUT_KEY_LEFT)) {
            input |= COOP_BREAKOUT_INPUT_LEFT;
        }
        if (input_is_down(INPUT_KEY_RIGHT)) {
            input |= COOP_BREAKOUT_INPUT_RIGHT;
        }
        if (input_is_down(INPUT_KEY_A)) {
            input |= COOP_BREAKOUT_INPUT_ACTION;
        }
        float old_x =
            s_game.breakout.paddle_x[s_game.breakout.local_player];
        coop_breakout_game_update(&s_game.breakout, elapsed_ms, input);
        if (old_x !=
                s_game.breakout.paddle_x[s_game.breakout.local_player] ||
            input != 0 || s_game.breakout.score > 0) {
            s_game_has_activity = true;
        }
        break;
    }
    default:
        break;
    }
}

void app_update_pet_clock(uint32_t elapsed_seconds)
{
    if (elapsed_seconds == 0 || s_pet_count == 0) {
        return;
    }
    pet_tick_result_t active_result = {0};
    bool travel_arrived = false;
    bool travel_changed = false;
    bool active_report_timed_out = false;
    bool work_changed = false;
    bool active_work_completed = false;
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        pet_tick_result_t result;
        bool work_completed = false;
        bool had_visible_report =
            g_app.travels.pets[i].report_ready != TRAVEL_REPORT_NONE;
        bool arrived = advance_pet_with_travel(
            i, elapsed_seconds, &result, &work_completed);
        travel_report_state_t *report =
            &g_app.travel_reports.pets[i];
        travel_state_t *travel = &g_app.travels.pets[i];
        if (!arrived && had_visible_report &&
            travel->report_ready != TRAVEL_REPORT_NONE) {
            travel_report_advance_visible(report, elapsed_seconds);
            if (report->visible_seconds >= TRAVEL_REPORT_TIMEOUT_SECONDS &&
                travel_dismiss_report(travel)) {
                travel_report_reset_visible(report);
                travel_changed = true;
                active_report_timed_out =
                    active_report_timed_out || i == s_pet_index;
            }
        }
        if (i == s_pet_index) {
            active_result = result;
        }
        if (arrived) {
            travel_changed = true;
            travel_arrived = travel_arrived || i == s_pet_index;
        }
        if (work_completed) {
            work_changed = true;
            active_work_completed =
                active_work_completed || i == s_pet_index;
        }
    }
    bool suppress_game_notices =
        s_screen == APP_SCREEN_GAME || s_screen == APP_SCREEN_FARM;
    if (active_result.hospitalized) {
        if (!suppress_game_notices) {
            app_show_toast(i18n_text(I18N_HOSPITAL), 2000);
            pet_audio_play(PET_VOICE_SICK);
        }
    } else if (active_result.disease_review_ready) {
        if (!suppress_game_notices) {
            app_show_toast(
                i18n_text(APP_COMPACT_INPUT ? I18N_CHECKUP_READY_COMPACT
                                            : I18N_CHECKUP_READY),
                1800);
            pet_audio_play(PET_VOICE_TIRED);
        }
    } else if (active_result.discharged) {
        if (!suppress_game_notices) {
            app_show_toast(i18n_text(active_result.evolution_setback
                                         ? I18N_EVOLUTION_SETBACK
                                         : I18N_POST_HOSPITAL),
                           2200);
            pet_audio_play(active_result.evolution_setback
                               ? PET_VOICE_GRUMPY : PET_VOICE_HAPPY);
        }
    } else if (active_result.hatched) {
        if (!suppress_game_notices) {
            app_show_toast(i18n_text(I18N_HATCHED), 2000);
            pet_audio_play(PET_VOICE_HELLO);
        }
        defer_autonomy_for_newborn();
    } else if (active_result.evolved) {
        if (!suppress_game_notices) {
            app_show_toast(i18n_text(I18N_GREW_UP), 1800);
            pet_audio_play(PET_VOICE_EVOLVE);
        }
        world_event_manager_delay(&s_world_events, now_ms(),
                                  random_delay_ms(35000u, 45000u));
        schedule_next_auto_travel();
    } else if (active_result.became_sick) {
        if (!suppress_game_notices) {
            app_show_toast(i18n_text(I18N_SICK), 1800);
            pet_audio_play(PET_VOICE_SICK);
        }
    } else if (active_result.pooped) {
        if (!suppress_game_notices && !wake_grace_active()) {
            app_show_toast(i18n_text(I18N_NEW_POOP), 1200);
            pet_audio_play(PET_VOICE_GRUMPY);
        }
    } else if (active_result.recovered) {
        uint32_t current = now_ms();
        if (!suppress_game_notices &&
            (s_last_recovery_notice_ms == 0 ||
             current - s_last_recovery_notice_ms >= 30000u)) {
            app_show_toast(i18n_text(I18N_HEALED), 1600);
            pet_audio_play(PET_VOICE_HAPPY);
            s_last_recovery_notice_ms = current;
        }
    }
    if (active_result.hospitalized || active_result.disease_review_ready ||
        active_result.discharged || active_result.became_sick) {
        app_save_pet(false);
    }
    if (travel_arrived) {
        if (!suppress_game_notices) {
            show_travel_report_notice(false);
            pet_audio_play(PET_VOICE_RETURN);
        }
    }
    if (travel_changed) {
        app_save_pet(false);
    }
    if (work_changed) {
        app_save_pet(false);
    }
    if (active_report_timed_out) {
        schedule_post_autonomy_gap();
    }
    if (active_work_completed && !suppress_game_notices) {
        snprintf(s_toast, sizeof(s_toast), "%s +%u",
                 i18n_text(I18N_WORK_COMPLETE), s_work.last_salary);
        s_toast_until_ms = now_ms() + 2200;
        pet_audio_play(PET_VOICE_HAPPY);
    }

    bool attention = !s_travel.active && s_work.status == WORK_STATUS_IDLE &&
                     !scheduled_night_for_pet(&s_pet) &&
                     pet_needs_attention(&s_pet);
    if (!suppress_game_notices && attention && !s_attention_announced) {
        audio_play(AUDIO_FX_ALERT);
    }
    s_attention_announced = attention;
}

static void load_or_create_state(uint32_t sleep_elapsed)
{
    esp_err_t settings_err = storage_load_settings(&s_settings);
    if (settings_err != ESP_OK) {
        ESP_LOGI(TAG, "using default settings");
        /* 全零默认下 language=APP_LANGUAGE_EN，中文固件必须补上默认语言。 */
        s_settings.language = (uint8_t)i18n_default_language();
    }
    i18n_set_language((app_language_t)s_settings.language);
    if (storage_load_player_activity(&s_activity) != ESP_OK) {
        player_activity_default(&s_activity);
    }
    if (storage_load_divination(&g_app.divination) != ESP_OK) {
        divination_state_default(&g_app.divination);
    }
    if (storage_load_social(&g_app.social) != ESP_OK) {
        social_state_default(&g_app.social);
    }
    divination_session_reset(&g_app.divination_session);
    player_activity_resume(&s_activity);
    s_activity_session_started = false;

    bool was_deep_sleep = s_settings.deep_sleep_mode != 0;
    uint32_t saved_epoch = 0;
    if ((was_deep_sleep || rtc_clock_available()) &&
        storage_load_clock_epoch(&saved_epoch) == ESP_OK &&
        saved_epoch >= 1700000000u) {
        s_clock_recovery_pending = true;
        s_clock_recovery_epoch = saved_epoch;
        s_clock_recovery_applied = sleep_elapsed;
    }

    /*
     * Restore the pet roster first because legacy food and bedding migrations
     * depend on per-pet ownership data.
     */
    esp_err_t roster_err = storage_load_pet_roster(&g_app.roster);
    /* 主档读不出来（写一半掉电 / 区块损坏）时退到备份，别直接重建一只新蛋。
     * 备份由 app_save_pet(true) 在关键节点写，独立键 save_petros_bk。 */
    if (roster_err != ESP_OK) {
        if (storage_load_pet_roster_backup(&g_app.roster) == ESP_OK &&
            g_app.roster.count > 0 &&
            g_app.roster.count <= PET_ROSTER_MAX) {
            ESP_LOGW(TAG, "roster main slot unreadable (%s); restored from backup",
                     esp_err_to_name(roster_err));
            roster_err = ESP_OK;
            storage_save_pet_roster(&g_app.roster);   /* 立刻写回主档 */
        }
    }
    if (roster_err == ESP_OK) {
        ESP_LOGI(TAG, "loaded pet roster: count=%u active=%u",
                 g_app.roster.count, g_app.roster.active);
        if (storage_load_travel_roster(&g_app.travels) != ESP_OK) {
            memset(&g_app.travels, 0, sizeof(g_app.travels));
            for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
                travel_state_default(&g_app.travels.pets[i]);
            }
            storage_save_travel_roster(&g_app.travels);
        }
        if (storage_load_travel_reports(&g_app.travel_reports) != ESP_OK) {
            memset(&g_app.travel_reports, 0,
                   sizeof(g_app.travel_reports));
            for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
                travel_report_state_default(
                    &g_app.travel_reports.pets[i]);
            }
            storage_save_travel_reports(&g_app.travel_reports);
        }
        if (storage_load_travel_daily_roster(&g_app.travel_daily) != ESP_OK) {
            travel_daily_roster_default(&g_app.travel_daily);
            storage_save_travel_daily_roster(&g_app.travel_daily);
        }
        /*
         * Build the first report ledger from an older settled report so an
         * upgrade does not lose the report that is currently on screen.
         */
        for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
            travel_state_t *travel = &g_app.travels.pets[i];
            travel_report_state_t *report =
                &g_app.travel_reports.pets[i];
            if (travel->report_ready == TRAVEL_REPORT_SETTLED &&
                !travel_report_has_unread(report)) {
                travel_report_record(report, travel->destination,
                                     travel_reward_coins(travel),
                                     travel->new_photo != 0,
                                     travel->new_souvenir != 0);
            }
        }
        if (storage_load_work_roster(&g_app.works) != ESP_OK) {
            memset(&g_app.works, 0, sizeof(g_app.works));
            for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
                work_state_default(&g_app.works.pets[i]);
            }
            storage_save_work_roster(&g_app.works);
        }
        if (storage_load_food_roster(&g_app.foods) != ESP_OK) {
            pet_food_roster_default(&g_app.foods);
            storage_save_food_roster(&g_app.foods);
        }
        if (storage_load_bedding_roster(&g_app.beddings) != ESP_OK) {
            for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
                pet_bedding_migrate(&g_app.beddings.pets[i],
                                    &g_app.roster.pets[i]);
            }
            storage_save_bedding_roster(&g_app.beddings);
        }
        if (storage_load_floor_decor_roster(&g_app.floor_decor) != ESP_OK) {
            pet_floor_decor_roster_default(&g_app.floor_decor);
            storage_save_floor_decor_roster(&g_app.floor_decor);
        }
        if (storage_load_wall_decor_roster(&g_app.wall_decor) != ESP_OK) {
            pet_wall_decor_roster_default(&g_app.wall_decor);
            storage_save_wall_decor_roster(&g_app.wall_decor);
        }
        if (storage_load_farm(&g_app.farm) != ESP_OK) {
            farm_state_default(&g_app.farm);
            storage_save_farm(&g_app.farm);
        }
        apply_elapsed_before_ui(sleep_elapsed);
        app_save_pet(false);
        s_screen = APP_SCREEN_HOME;
        s_has_saved_pet = true;
    } else {
        memset(&g_app.roster, 0, sizeof(g_app.roster));
        memset(&g_app.travels, 0, sizeof(g_app.travels));
        memset(&g_app.travel_reports, 0, sizeof(g_app.travel_reports));
        travel_daily_roster_default(&g_app.travel_daily);
        memset(&g_app.works, 0, sizeof(g_app.works));
        pet_food_roster_default(&g_app.foods);
        pet_bedding_roster_default(&g_app.beddings);
        pet_floor_decor_roster_default(&g_app.floor_decor);
        pet_wall_decor_roster_default(&g_app.wall_decor);
        farm_state_default(&g_app.farm);
        pet_state_default(&g_app.roster.pets[0]);
        weapon_state_default(&g_app.roster.weapons[0]);
        work_state_default(&g_app.works.pets[0]);
        travel_report_state_default(&g_app.travel_reports.pets[0]);
        s_screen = APP_SCREEN_EGG_SELECT;
        s_view.egg_index = PET_PATH_BALANCED;
        s_has_saved_pet = false;
        s_can_cancel_generation = false;
        s_clock_recovery_pending = false;
    }
    if (s_settings.deep_sleep_mode) {
        s_settings.deep_sleep_mode = 0;
        app_save_settings();
    }
}



uint32_t app_now_ms(void)
{
    return now_ms();
}

void app_load_state(uint32_t sleep_elapsed)
{
    app_weather_init();
    app_ai_director_init();
    s_resume_from_deep_sleep = sleep_elapsed > 0;
    load_or_create_state(sleep_elapsed);
}

void app_advance_seconds(uint32_t elapsed_seconds)
{
    s_charging = board_is_charging();
    app_weather_refresh(true);
    time_t activity_epoch;
    bool has_activity_epoch =
        time_service_get_epoch(&activity_epoch) &&
        activity_epoch >= 1700000000;
    if (!s_activity_session_started && has_activity_epoch) {
        player_activity_begin_session(&s_activity,
                                      (uint32_t)activity_epoch);
        s_activity_session_started = true;
    }
    player_activity_tick(&s_activity, elapsed_seconds, current_day_key());
    if (has_activity_epoch) {
        player_activity_checkpoint(&s_activity, (uint32_t)activity_epoch);
    }
    /* Shared one-second simulation tick for every pet and schedule. */
    app_update_pet_clock(elapsed_seconds);
    if (s_pet_count > 0) {
        uint8_t ready_before = farm_ready_count(&g_app.farm);
        farm_advance(&g_app.farm, elapsed_seconds, s_pet.stage);
        if (farm_ready_count(&g_app.farm) > ready_before) {
            app_show_toast(i18n_text(I18N_FARM_CROPS_READY), 2200);
        }
    }
    if (s_clock_recovery_pending) {
        s_clock_recovery_applied =
            UINT32_MAX - s_clock_recovery_applied < elapsed_seconds
                ? UINT32_MAX
                : s_clock_recovery_applied + elapsed_seconds;
    }
    reconcile_clock_after_power_loss();
    apply_real_time_sleep_schedule(true);
    apply_energy_sleep_schedule(true);
    app_update_work_schedule();
    uint32_t day_key = current_day_key();
    if (day_key != 0) {
        for (uint8_t i = 0; i < s_pet_count; ++i) {
            pet_profile_rollover(&g_app.roster.pets[i].profile, day_key);
        }
    }
    if (sync_active_travel_daily(current_epoch_seconds())) {
        schedule_next_auto_travel();
    }
}

void app_run_periodic_maintenance(uint32_t elapsed_seconds)
{
    app_load_state(elapsed_seconds);
#if APP_BOARD_DANGO_BOY
    uint32_t voltage_mv = 0;
    if (board_is_charging()) {
        battery_guard_reset();
    } else if (board_read_battery_mv(&voltage_mv) == ESP_OK) {
        uint8_t percent = board_battery_percent(voltage_mv);
        s_battery_percent = percent;
        if (percent >= BATTERY_ALERT_RESET_PERCENT) {
            battery_guard_reset();
        } else if (percent <= BATTERY_ALERT_FINAL_PERCENT) {
            uint8_t warning_count =
                battery_guard_note_low_warning(percent);
            ESP_LOGI(TAG,
                     "critical maintenance battery: %lu mV / %u%%, "
                     "warning %u/%u",
                     (unsigned long)voltage_mv, percent, warning_count,
                     BATTERY_SHUTDOWN_WARNING_LIMIT);
            if (battery_guard_shutdown_due()) {
                app_software_power_off();
            }
        }
    } else {
        ESP_LOGW(TAG, "maintenance battery check failed");
    }
#endif
    if (s_pet_count > 0) {
        apply_real_time_sleep_schedule(false);
        /*
         * Run the energy-based sleep/wake arbitration during maintenance too,
         * so rested pets wake up (and can start a work shift or a trip) while
         * tired pets go back to sleep. notify=false suppresses toasts/audio,
         * which are not initialized on a timer maintenance wake.
         */
        apply_energy_sleep_schedule(false);
        app_update_work_schedule();
        uint32_t epoch = current_epoch_seconds();
        sync_active_travel_daily(epoch);
        if (!app_work_blocks_travel() && !s_travel.active &&
            s_travel.report_ready == TRAVEL_REPORT_NONE &&
            !scheduled_night_for_pet(&s_pet) &&
            travel_daily_can_start(
                &s_travel_daily, current_day_key(), epoch)) {
            /*
             * travel_auto_start() refuses an asleep pet, but a resting pet may
             * still be fit to travel (it then advances at the gentle sleep rate
             * in advance_pet_with_travel). Flip asleep only around the call and
             * restore it afterwards, so a pet that does not start a trip keeps
             * resting and one that does keeps its sleep pose for the trip.
             */
            bool was_asleep = s_pet.asleep;
            s_pet.asleep = false;
            travel_start_result_t result =
                travel_auto_start(&s_travel, &s_pet, esp_random());
            s_pet.asleep = was_asleep;
            if (result == TRAVEL_START_OK) {
                travel_daily_note_start(
                    &s_travel_daily, epoch,
                    travel_duration_seconds(s_travel.destination,
                                            s_travel.supply),
                    s_pet.happiness, s_profile.seed);
                save_travel_daily_roster();
                ESP_LOGI(TAG, "periodic maintenance started a new trip");
            }
        }
        app_save_pet(true);
        autosave_sd_snapshot();
    }
    s_settings.deep_sleep_mode = 1;
    app_save_settings();
    app_prepare_deep_sleep();
}

static void close_timed_out_world_event(void)
{
    bool storm = s_world_events.type == WORLD_EVENT_STORM;
    const char *toast =
        world_event_reject(&s_world_events, &s_pet, now_ms());
    s_pending_event_outcome = WORLD_EVENT_OUTCOME_NONE;
    s_pending_event_accepted = false;
    s_screen = APP_SCREEN_HOME;
    schedule_post_autonomy_gap();
    if (storm && toast != NULL && toast[0] != '\0') {
        app_show_toast(toast, 1400);
    }
    app_save_pet(false);
    audio_play(AUDIO_FX_CANCEL);
}

void app_update_world_events(void)
{
    /* Events are modal and may start only from a settled home screen. */
    if (s_screen == APP_SCREEN_EVENT &&
        world_event_remaining_ms(&s_world_events, now_ms()) == 0) {
        close_timed_out_world_event();
    }
    if (s_screen == APP_SCREEN_HOME && s_pet.stage != PET_STAGE_EGG &&
        newborn_quiet_remaining_ms(&s_pet) == 0 &&
        !autonomy_quiet_active() && !wake_grace_active() &&
        !s_pet.asleep && !scheduled_night_for_pet(&s_pet) &&
        !s_pet.sick && !s_travel.active &&
        s_work.status == WORK_STATUS_IDLE &&
        s_travel.report_ready == TRAVEL_REPORT_NONE &&
        world_event_update(&s_world_events, now_ms(), &s_pet,
                           app_weather_current(), true)) {
        s_view.event_choice = 0;
        s_screen = APP_SCREEN_EVENT;
        note_autonomous_activity();
        audio_play(AUDIO_FX_ALERT);
    }
}

void app_update_auto_travel(void)
{
    /* Travel never interrupts gameplay, care animations or modal events. */
    uint32_t current_ms = now_ms();
    if ((s_screen != APP_SCREEN_HOME && s_screen != APP_SCREEN_TRAVEL) ||
        s_pet_count == 0 ||
        s_travel.active ||
        s_travel.report_ready != TRAVEL_REPORT_NONE) {
        return;
    }
    if (app_work_blocks_travel()) {
        return;
    }
    if (scheduled_night_for_pet(&s_pet)) {
        return;
    }
    if (autonomy_quiet_active() || wake_grace_active()) {
        return;
    }
    uint32_t newborn_quiet_ms = newborn_quiet_remaining_ms(&s_pet);
    if (newborn_quiet_ms > 0) {
        uint32_t earliest =
            current_ms + newborn_quiet_ms + 45000u;
        if (s_next_auto_travel_ms == 0 ||
            (int32_t)(s_next_auto_travel_ms - earliest) < 0) {
            s_next_auto_travel_ms =
                current_ms + newborn_quiet_ms +
                random_delay_ms(45000u, 75000u);
        }
        return;
    }
    uint32_t epoch = current_epoch_seconds();
    sync_active_travel_daily(epoch);
    if (travel_daily_remaining(&s_travel_daily) == 0) {
        s_next_auto_travel_ms = 0;
        return;
    }
    if (epoch != 0 && !travel_daily_can_start(
                           &s_travel_daily, current_day_key(), epoch)) {
        if (s_travel_daily.next_epoch > epoch) {
            s_next_auto_travel_ms =
                current_ms +
                (s_travel_daily.next_epoch - epoch) * 1000u;
        }
        return;
    }
    if (s_next_auto_travel_ms == 0) {
        schedule_next_auto_travel();
        return;
    }
    if ((int32_t)(current_ms - s_next_auto_travel_ms) < 0) {
        return;
    }

    if (app_weather_blocks_travel()) {
        s_next_auto_travel_ms =
            current_ms + random_delay_ms(20000u, 35000u);
        return;
    }

    travel_start_result_t result =
        travel_auto_start(&s_travel, &s_pet, esp_random());
    if (result == TRAVEL_START_OK) {
        travel_daily_note_start(
            &s_travel_daily, epoch,
            travel_duration_seconds(s_travel.destination, s_travel.supply),
            s_pet.happiness, s_profile.seed);
        ESP_LOGI(TAG, "travel plan started %u/%u next=%lu",
                 s_travel_daily.trips_started, s_travel_daily.target,
                 (unsigned long)s_travel_daily.next_epoch);
        save_travel_daily_roster();
        app_show_toast(i18n_text(I18N_TRAVEL_AUTO_START), 2400);
        pet_audio_play(PET_VOICE_TRAVEL);
        note_autonomous_activity();
        s_next_auto_travel_ms = 0;
        app_save_pet(true);
    } else {
        s_next_auto_travel_ms =
            current_ms + random_delay_ms(20000u, 35000u);
    }
}

static void app_update_auto_play(uint32_t current_ms)
{
    if (s_pet_count == 0 || s_screen != APP_SCREEN_HOME) {
        return;
    }
    if (s_next_auto_play_ms[s_pet_index] == 0) {
        schedule_next_auto_play(s_pet_index);
        return;
    }
    if ((int32_t)(current_ms - s_next_auto_play_ms[s_pet_index]) < 0) {
        return;
    }
    if (s_travel.active || s_travel.report_ready != TRAVEL_REPORT_NONE ||
        s_work.status != WORK_STATUS_IDLE ||
        s_pet.asleep || scheduled_night_for_pet(&s_pet) ||
        autonomy_quiet_active() || wake_grace_active() ||
        newborn_quiet_remaining_ms(&s_pet) > 0) {
        return;
    }

    uint16_t gained = pet_auto_play(&s_pet);
    if (gained == 0) {
        s_next_auto_play_ms[s_pet_index] =
            current_ms + random_delay_ms(600000u, 600000u);
        return;
    }

    app_show_toast(i18n_text(I18N_AUTO_PLAY), 2000);
    s_view.home_motion_effect = UI_HOME_MOTION_PLAY;
    s_view.home_motion_until_ms = current_ms + 1800u;
    pet_audio_play(PET_VOICE_HAPPY);
    schedule_post_autonomy_gap();
    schedule_next_auto_play(s_pet_index);
    app_save_pet(false);
    ESP_LOGI(TAG, "autonomous play restored %u happiness",
             (unsigned)gained);
}

static void update_mood_reward_notice(uint32_t current_ms)
{
    if (s_mood_reward_notice_at_ms == 0 ||
        (int32_t)(current_ms - s_mood_reward_notice_at_ms) < 0) {
        return;
    }
    s_mood_reward_notice_at_ms = 0;
    app_show_toast(i18n_text(I18N_MOOD_COMBO_REWARD), 1800);
}

void app_update_frame(uint32_t elapsed_ms)
{
    /* Per-frame order: autonomy, care animation, speech/voice, then gameplay. */
    uint32_t current_ms = now_ms();
    if (s_screen == APP_SCREEN_RESTORE_RESULT) {
        if (s_restore_succeeded &&
            (int32_t)(current_ms - s_restore_restart_at_ms) >= 0) {
            esp_restart();
        }
        return;
    }
    app_update_file_share();
    if (s_autosave_pending && s_screen != APP_SCREEN_GAME) {
        s_autosave_pending = false;
        app_autosave();
    }
    app_update_idle_display();
    update_travel_report_notice();
    update_mood_reward_notice(current_ms);
    app_update_auto_play(current_ms);
    app_update_auto_travel();
    app_care_update_animation();
    bool pet_home_audio =
        s_pet_count > 0 && s_screen == APP_SCREEN_HOME &&
        s_pet.stage != PET_STAGE_EGG && !s_travel.active &&
        s_work.status == WORK_STATUS_IDLE;
    bool sleeping_snore = pet_home_audio && s_pet.asleep;
    bool awake_voice = pet_home_audio && !s_pet.sick && !s_pet.asleep &&
                       !scheduled_night_for_pet(&s_pet);
    bool idle_voice_allowed = sleeping_snore || awake_voice;
    pet_audio_update_home(&s_pet, app_now_ms(), idle_voice_allowed,
                          &s_view.home_speech_until_ms);
    app_ai_director_update(current_ms);
    if (s_screen == APP_SCREEN_DIVINATION) {
        app_divination_update(current_ms);
    }
    if (s_screen == APP_SCREEN_SOCIAL ||
        app_social_coop_game_active()) {
        app_social_update(current_ms);
    }
    if (s_screen != APP_SCREEN_GAME) {
        return;
    }
    if (s_game_countdown_active) {
        if ((int32_t)(now_ms() - s_game_ready_ms) < 0) {
            return;
        }
        s_game_countdown_active = false;
    }
    if (!g_app.compact_menu_active) {
        uint8_t update_steps = game_motion_update_steps();
        for (uint8_t step = 0; step < update_steps; ++step) {
            app_update_game_state(elapsed_ms);
        }
    }
    if (app_game_exit_requested()) {
        app_finish_game();
    }
}

void app_refresh_battery(void)
{
    uint32_t voltage = 0;
    if (board_read_battery_mv(&voltage) == ESP_OK) {
        uint8_t percent = board_battery_percent(voltage);
        s_battery_percent = percent;
        s_charging = board_is_charging();
        uint8_t stage =
            percent <= BATTERY_ALERT_FINAL_PERCENT ? 3u :
            percent <= BATTERY_ALERT_CRITICAL_PERCENT ? 2u :
            percent <= BATTERY_ALERT_LOW_PERCENT ? 1u : 0u;
        if (s_charging || percent >= BATTERY_ALERT_RESET_PERCENT) {
            s_battery_alert_stage = 0;
            s_battery_shutdown_at_ms = 0;
#if APP_BOARD_DANGO_BOY
            battery_guard_reset();
#endif
        } else if (stage > s_battery_alert_stage) {
            s_battery_alert_stage = stage;
#if APP_BOARD_DANGO_BOY
            uint8_t warning_count =
                battery_guard_note_low_warning(percent);
            bool shutdown_required =
                stage >= 3u || battery_guard_shutdown_due();
            ESP_LOGI(TAG, "battery warning %u/%u at %u%%",
                     warning_count, BATTERY_SHUTDOWN_WARNING_LIMIT, percent);
            const char *warning =
                shutdown_required ? i18n_text(I18N_LOW_BATTERY_SHUTDOWN)
                                  : i18n_text(I18N_LOW_BATTERY);
#else
            bool shutdown_required = false;
            const char *warning = i18n_text(I18N_LOW_BATTERY);
#endif
            snprintf(s_toast, sizeof(s_toast), "%s %u%%",
                     warning, percent);
            s_toast_until_ms =
                now_ms() + (shutdown_required ? BATTERY_SHUTDOWN_DELAY_MS
                                              : 3500u);
            audio_play(AUDIO_FX_ALERT);
#if APP_BOARD_DANGO_BOY
            if (shutdown_required) {
                s_battery_shutdown_at_ms =
                    now_ms() + BATTERY_SHUTDOWN_DELAY_MS;
            }
            if (warning_count >= BATTERY_SHUTDOWN_WARNING_LIMIT ||
                stage == 3u) {
                app_save_pet(true);
            }
#else
            if (stage == 3u) {
                app_save_pet(true);
            }
#endif
        }
    }
}

void app_update_low_battery_shutdown(void)
{
#if APP_BOARD_DANGO_BOY
    if (s_charging) {
        s_battery_shutdown_at_ms = 0;
        return;
    }
    if (s_battery_shutdown_at_ms == 0 ||
        (int32_t)(now_ms() - s_battery_shutdown_at_ms) < 0) {
        return;
    }

    s_battery_shutdown_at_ms = 0;
    ESP_LOGW(TAG, "final low-battery warning reached; powering off");
    app_software_power_off();
#endif
}

void app_software_power_off(void)
{
    s_autosave_pending = false;
    app_prepare_deep_sleep();
    app_divination_persist();
    app_save_pet(true);
    app_save_settings();
    autosave_sd_snapshot();
    ESP_LOGW(TAG, "saving complete; entering software power-off");
    time_service_stop_all();
    display_enter_sleep();
    audio_shutdown();
    power_software_off();
}

void app_autosave(void)
{
    if (s_screen == APP_SCREEN_GAME) {
        s_autosave_pending = true;
        return;
    }
    s_autosave_pending = false;
    app_save_activity();
    app_divination_persist();
    app_social_persist();
    app_save_pet(true);
    save_clock_checkpoint();
    autosave_sd_snapshot();
}

void app_init_runtime(void)
{
    s_restore_succeeded = false;
    s_restore_restart_at_ms = 0;
    s_view.action_index = UI_ACTION_FEED;
    s_view.home_shortcut_index = UI_HOME_SHORTCUT_WORK_CENTER;
    s_view.home_shortcut_focus = false;
    divination_session_reset(&g_app.divination_session);
    s_view.stats_index = UI_STATS_MEDICINE;
    s_view.menu_index = UI_MENU_LANGUAGE;
    s_view.arcade_index = UI_ARCADE_DINO;
    s_view.confirm_index = 1;
    s_view.shop_tab = SHOP_TAB_MEAL;
    s_view.shop_index = 0;
    s_view.travel_report_page = 0;
    s_view.weapon_index = 0;
    s_view.career_index = 0;
    s_view.work = &s_work;
    s_view.roster_index = s_pet_count > 0 ? s_pet_index : 0;
    s_view.weapons = &s_weapons;
    s_feed_ready_ms = 0;
    s_clean_ready_ms = 0;
    s_last_activity_ms = now_ms();
    s_last_recovery_notice_ms = 0;
    s_idle_dimmed = false;
    s_game_countdown_active = false;
    s_game_ready_ms = 0;
    s_battery_shutdown_at_ms = 0;
    s_attention_announced = false;
    s_autonomy_quiet_until_ms = 0;
    s_wake_grace_until_ms = 0;
    memset(s_wake_grumpy_until_ms, 0, sizeof(s_wake_grumpy_until_ms));
    memset(s_wake_grumpy_pets_remaining, 0,
           sizeof(s_wake_grumpy_pets_remaining));
    memset(s_sleep_started_ms, 0, sizeof(s_sleep_started_ms));
    memset(s_next_auto_play_ms, 0, sizeof(s_next_auto_play_ms));
    memset(g_app.interactions, 0, sizeof(g_app.interactions));
    memset(g_app.mood_combos, 0, sizeof(g_app.mood_combos));
    world_event_manager_init(&s_world_events, now_ms());
    defer_autonomy_for_newborn();
    for (uint8_t i = 0; i < s_pet_count; ++i) {
        if (g_app.roster.pets[i].asleep) {
            s_sleep_started_ms[i] = now_ms();
        }
    }
    schedule_next_auto_travel();
    if (s_pet_count > 0) {
        pet_ai_decision_t ai =
            pet_ai_decide(&s_pet, app_weather_current(), now_ms());
        ESP_LOGI(TAG,
                 "pet AI v%lu behavior=%s/%u%% recommend=%s/%u%% "
                 "event=%s/%u%% tone=%s/%u%%",
                 (unsigned long)pet_ai_model_version(),
                 pet_ai_intent_name(ai.intent), ai.intent_confidence,
                 pet_ai_recommendation_name(ai.recommendation),
                 ai.recommendation_confidence,
                 pet_ai_event_name(ai.event_category), ai.event_confidence,
                  pet_ai_tone_name(ai.tone), ai.tone_confidence);
    }
    ESP_LOGI(TAG,
             "activity model level=%u interaction=%u/h crop=%lu min "
             "sleep=%+d/%+d min",
             player_activity_level(&s_activity),
             player_activity_rate_per_hour(&s_activity),
             (unsigned long)(player_activity_recommended_crop_seconds(
                                 &s_activity) / 60u),
             player_activity_bedtime_shift_minutes(&s_activity),
             player_activity_wake_shift_minutes(&s_activity));
    if (s_resume_from_deep_sleep) {
        app_note_pet_wake(false);
        s_resume_from_deep_sleep = false;
        app_save_pet(false);
    }
    app_refresh_battery();
    pet_audio_reset();
    if (s_pet_count > 0 && s_pet.stage != PET_STAGE_EGG &&
        !s_pet.asleep) {
        s_view.home_speech_until_ms = app_now_ms() + 3600u;
        pet_audio_play(PET_VOICE_HELLO);
    }
}

bool app_dismiss_travel_report(void)
{
    if (s_pet_count == 0) {
        return false;
    }
    if (s_travel.report_ready == TRAVEL_REPORT_PENDING_REWARD) {
        settle_travel_report(s_pet_index);
    }
    if (!travel_dismiss_report(&s_travel)) {
        return false;
    }
    travel_report_reset_visible(&s_travel_report);
    schedule_post_autonomy_gap();
    app_save_pet(true);
    return true;
}

bool app_end_active_travel(void)
{
    if (!travel_end_early(&s_travel)) {
        return false;
    }
    schedule_next_auto_travel_after_activity();
    app_save_pet(false);
    return true;
}
