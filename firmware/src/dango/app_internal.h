#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app_config.h"
#include "app_game_catalog.h"
#include "farm.h"
#include "floor_decor.h"
#include "food.h"
#include "game_battle.h"
#include "game_boss.h"
#include "game_coop_breakout.h"
#include "divination.h"
#include "game_dig.h"
#include "game_dino.h"
#include "game_explore.h"
#include "game_fish.h"
#include "game_flappy.h"
#include "game_gomoku.h"
#include "game_jump.h"
#include "game_memory.h"
#include "game_parkour.h"
#include "game_pinball.h"
#include "game_rhythm.h"
#include "game_rpg.h"
#include "game_simon.h"
#include "game_snack.h"
#include "game_survivor.h"
#include "game_train.h"
#include "input.h"
#include "mood_reward.h"
#include "dango_pet.h"
#include "pet_interaction.h"
#include "profile.h"
#include "social.h"
#include "storage.h"
#include "travel.h"
#include "ui.h"
#include "wall_decor.h"
#include "weather.h"
#include "world_event.h"

typedef enum {
    APP_SCREEN_HOME = 0,
    APP_SCREEN_INTERACTION,
    APP_SCREEN_FEED,
    APP_SCREEN_CLEAN,
    APP_SCREEN_STATUS,
    APP_SCREEN_PERSONALITY,
    APP_SCREEN_CAREER,
    APP_SCREEN_WORK_CENTER,
    APP_SCREEN_CLINIC,
    APP_SCREEN_TRAVEL,
    APP_SCREEN_TRAVEL_COLLECTION,
    APP_SCREEN_TRAVEL_SHOP,
    APP_SCREEN_TRAVEL_REPORTS,
    APP_SCREEN_SYSTEM_MENU,
    APP_SCREEN_ARCADE,
    APP_SCREEN_GAME,
    APP_SCREEN_EGG_SELECT,
    APP_SCREEN_CONFIRM,
    APP_SCREEN_EVENT,
    APP_SCREEN_EVENT_RESULT,
    APP_SCREEN_SHOP,
    APP_SCREEN_ARMORY,
    APP_SCREEN_PETS,
    APP_SCREEN_FARM,
    APP_SCREEN_FILE_SHARE,
    APP_SCREEN_SOCIAL,
    APP_SCREEN_RESTORE_RESULT,
    APP_SCREEN_DIARY,
    APP_SCREEN_DIVINATION,
} app_screen_t;

typedef enum {
    CONFIRM_NEW_PET = 0,
    CONFIRM_DELETE_SAVE,
    CONFIRM_DELETE_PET,
    CONFIRM_CHANGE_CAREER,
    CONFIRM_RESTORE_SD,
#if APP_COMPACT_INPUT
    CONFIRM_POWER_OFF,
#endif
} confirm_action_t;

typedef union {
    dino_game_t dino;
    train_game_t train;
    battle_game_t battle;
    memory_game_t memory;
    rhythm_game_t rhythm;
    jump_game_t jump;
    fish_game_t fish;
    dig_game_t dig;
    snack_catch_game_t snack;
    simon_game_t simon;
    explore_game_t explore;
    gomoku_game_t gomoku;
    world_boss_game_t world_boss;
    rpg_game_t rpg;
    parkour_game_t parkour;
    pinball_game_t pinball;
    flappy_game_t flappy;
    survivor_game_t survivor;
    coop_breakout_game_t breakout;
} game_union_t;

typedef struct {
    pet_roster_t roster;
    travel_roster_t travels;
    travel_report_roster_t travel_reports;
    travel_daily_roster_t travel_daily;
    work_roster_t works;
    pet_food_roster_t foods;
    pet_bedding_roster_t beddings;
    pet_floor_decor_roster_t floor_decor;
    pet_wall_decor_roster_t wall_decor;
    farm_state_t farm;
    player_activity_state_t activity;
    divination_state_t divination;
    divination_session_t divination_session;
    social_state_t social;
    app_settings_t settings;
    ui_view_t view;
    app_screen_t screen;
    game_kind_t game_kind;
    game_union_t game;
    confirm_action_t confirm_action;
    weather_state_t weather;
    world_event_manager_t world_events;
    pet_interaction_runtime_t interactions[PET_ROSTER_MAX];
    pet_mood_combo_state_t mood_combos[PET_ROSTER_MAX];
    world_event_type_t pending_event_type;
    world_event_outcome_t pending_event_outcome;
    bool pending_event_accepted;
    bool has_saved_pet;
    bool can_cancel_generation;
    bool attention_announced;
    bool idle_dimmed;
    bool game_has_activity;
    bool game_countdown_active;
    bool compact_menu_active;
    bool restore_succeeded;
    bool charging;
    uint8_t battery_alert_stage;
    uint32_t battery_percent;
    uint32_t battery_shutdown_at_ms;
    uint32_t toast_until_ms;
    uint32_t feed_ready_ms;
    uint32_t clean_ready_ms;
    uint32_t home_pet_ready_ms[PET_ROSTER_MAX];
    uint32_t last_activity_ms;
    uint32_t last_recovery_notice_ms;
    uint32_t game_ready_ms;
    uint32_t restore_restart_at_ms;
    uint8_t compact_menu_context;
    uint8_t compact_menu_index;
    char toast[48];
    char ai_diary[384];
} app_state_t;

extern app_state_t g_app;

#define s_pet                 (g_app.roster.pets[g_app.roster.active])
#define s_settings            (g_app.settings)
#define s_weapons             (g_app.roster.weapons[g_app.roster.active])
#define s_profile             (s_pet.profile)
#define s_travel              (g_app.travels.pets[g_app.roster.active])
#define s_travel_report       (g_app.travel_reports.pets[g_app.roster.active])
#define s_travel_daily        (g_app.travel_daily.pets[g_app.roster.active])
#define s_work                (g_app.works.pets[g_app.roster.active])
#define s_food                (g_app.foods.pets[g_app.roster.active])
#define s_bedding             (g_app.beddings.pets[g_app.roster.active])
#define s_floor_decor          (g_app.floor_decor.pets[g_app.roster.active])
#define s_wall_decor           (g_app.wall_decor.pets[g_app.roster.active])
#define s_farm                (g_app.farm)
#define s_activity            (g_app.activity)
#define s_social_state        (g_app.social)
#define s_pet_count           (g_app.roster.count)
#define s_pet_index           (g_app.roster.active)
#define s_interaction_runtime (g_app.interactions[g_app.roster.active])
#define s_mood_combo          (g_app.mood_combos[g_app.roster.active])
#define s_view                (g_app.view)
#define s_screen              (g_app.screen)
#define s_game_kind           (g_app.game_kind)
#define s_game                (g_app.game)
#define s_confirm_action      (g_app.confirm_action)
#define s_world_events        (g_app.world_events)
#define s_pending_event_type  (g_app.pending_event_type)
#define s_pending_event_outcome (g_app.pending_event_outcome)
#define s_pending_event_accepted (g_app.pending_event_accepted)
#define s_has_saved_pet       (g_app.has_saved_pet)
#define s_can_cancel_generation (g_app.can_cancel_generation)
#define s_attention_announced (g_app.attention_announced)
#define s_battery_percent     (g_app.battery_percent)
#define s_charging            (g_app.charging)
#define s_toast_until_ms      (g_app.toast_until_ms)
#define s_feed_ready_ms       (g_app.feed_ready_ms)
#define s_clean_ready_ms      (g_app.clean_ready_ms)
#define s_home_pet_ready_ms   (g_app.home_pet_ready_ms[s_pet_index])
#define s_last_activity_ms    (g_app.last_activity_ms)
#define s_last_recovery_notice_ms (g_app.last_recovery_notice_ms)
#define s_idle_dimmed         (g_app.idle_dimmed)
#define s_game_has_activity   (g_app.game_has_activity)
#define s_game_countdown_active (g_app.game_countdown_active)
#define s_battery_alert_stage (g_app.battery_alert_stage)
#define s_battery_shutdown_at_ms (g_app.battery_shutdown_at_ms)
#define s_game_ready_ms       (g_app.game_ready_ms)
#define s_restore_succeeded    (g_app.restore_succeeded)
#define s_restore_restart_at_ms (g_app.restore_restart_at_ms)
#define s_toast               (g_app.toast)
#define s_ai_diary            (g_app.ai_diary)

uint32_t app_now_ms(void);
void app_show_toast(const char *text, uint32_t duration_ms);
void app_save_settings(void);
void app_set_language_persist(app_language_t language);
void app_save_pet(bool backup);
void app_save_weapons(void);
void app_save_activity(void);
void app_reset_activity(void);
bool app_record_care(pet_profile_care_t care);
bool app_record_food(bool preferred);
bool app_claim_daily_quests(void);
bool app_dismiss_travel_report(void);
bool app_end_active_travel(void);
void app_open_travel_reports(void);
void app_handle_travel_reports(const input_event_t *event);
bool app_mark_travel_report_read(void);
void app_note_activity(void);
void app_note_interaction(void);
void app_update_idle_display(void);
void app_start_game(game_kind_t kind);
void app_start_coop_game(void);
void app_start_coop_breakout_game(uint32_t seed, uint8_t local_player);
void app_start_world_boss_test(void);
bool app_game_is_complete(void);
void app_restart_game(void);
bool app_start_pending_world_event_game(void);
void app_dismiss_event_result(void);
bool app_game_exit_requested(void);
void app_finish_game(void);
void app_accept_world_event(void);
void app_reject_world_event(void);
void app_update_game_state(uint32_t elapsed_ms);
void app_update_pet_clock(uint32_t elapsed_seconds);
void app_note_manual_sleep_choice(void);
void app_add_career_mastery(uint8_t pet_index, uint8_t amount);
void app_note_pet_wake(bool allow_grumpy);
bool app_pet_grumpy_active(void);
uint8_t app_soothe_pet_grumpy(void);
void app_roster_changed(void);
void app_roster_reset(void);
void app_roster_entry_added(uint8_t pet_index);
void app_roster_entry_removed(uint8_t removed_index);
void app_prepare_deep_sleep(void);
void app_enter_deep_sleep(void) __attribute__((noreturn));
void app_load_state(uint32_t sleep_elapsed);
void app_init_runtime(void);
void app_advance_seconds(uint32_t elapsed_seconds);
void app_run_periodic_maintenance(uint32_t elapsed_seconds);
bool app_work_blocks_travel(void);
bool app_farm_available(const pet_state_t *pet);
void app_open_farm(bool from_arcade);
void app_divination_open(void);
bool app_divination_motion_roll(void);
void app_divination_handle(const input_event_t *event);
void app_divination_update(uint32_t now_ms);
void app_divination_render(void);
void app_divination_persist(void);
void app_divination_copy_persistent(divination_state_t *state);
void app_social_open(void);
void app_social_stop(void);
void app_social_handle(const input_event_t *event);
void app_social_update(uint32_t now_ms);
void app_social_render(void);
void app_social_persist(void);
bool app_social_coop_game_active(void);
void app_social_coop_game_finished(void);
void app_handle_farm(const input_event_t *event);
void app_farm_render(void);
void app_open_work_center(void);
void app_handle_work_center(const input_event_t *event);
void app_work_center_render(void);
void app_handle_event(const input_event_t *event);
void app_handle_travel_shop(const input_event_t *event);
void app_update_world_events(void);
bool app_file_share_connecting(void);
void app_update_file_share(void);
void app_update_auto_travel(void);
void app_update_frame(uint32_t elapsed_ms);
void app_ai_director_init(void);
void app_ai_director_update(uint32_t now_ms);
void app_refresh_battery(void);
void app_update_low_battery_shutdown(void);
void app_software_power_off(void) __attribute__((noreturn));
void app_autosave(void);
void app_render(void);
void app_render_snapshot(void);
esp_err_t app_save_sd_snapshot(void);
esp_err_t app_restore_sd_snapshot(void);
esp_err_t app_capture_screenshot(char *path, size_t size);
