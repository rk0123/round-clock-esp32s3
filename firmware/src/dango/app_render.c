#include "app_internal.h"

#include "barometer_service.h"
#include "display.h"
#include "diary_ui.h"
#include "file_server.h"
#include "file_share_ui.h"
#include "storage.h"
#include "time_service.h"

static app_screen_t s_last_screen;
static bool s_has_last_screen;
static uint32_t s_screen_entered_ms;

static void draw_screen_transition(uint32_t now_ms)
{
    uint32_t elapsed = now_ms - s_screen_entered_ms;
    if (elapsed >= 360u) {
        return;
    }
    uint32_t progress = elapsed / 90u;
    uint32_t threshold = 4u - (progress > 4u ? 4u : progress);
    for (int y = 0; y < DISPLAY_HEIGHT; y += 8) {
        for (int x = 0; x < DISPLAY_WIDTH; x += 8) {
            if (((x / 8 + y / 8) % 4) < threshold) {
                display_fill_rect(x, y, 8, 8,
                                  ((x / 8 + y / 8) & 1) ? DISPLAY_NAVY : DISPLAY_PURPLE);
            }
        }
    }
    int sweep_y = (int)(elapsed * DISPLAY_HEIGHT / 360u);
    display_fill_rect(0, sweep_y, DISPLAY_WIDTH, 2, DISPLAY_YELLOW);
}

static void draw_game_countdown(uint8_t seconds)
{
    char number[4];
    snprintf(number, sizeof(number), "%u", seconds);
    display_fill_rect(38, 72, 164, 96, DISPLAY_NAVY);
    display_rect(40, 74, 160, 92, DISPLAY_YELLOW);
    display_text_center(120, 83, i18n_text(I18N_GET_READY),
                        DISPLAY_WHITE, 1);
    display_text_center(120, 107, number, DISPLAY_YELLOW, 3);
}

static void app_render_frame(bool show_transition)
{
    s_view.pet = &s_pet;
    s_view.food = &s_food;
    s_view.bedding = &s_bedding;
    s_view.floor_decor = &s_floor_decor;
    s_view.wall_decor = &s_wall_decor;
    s_view.travel = &s_travel;
    s_view.travel_daily = &s_travel_daily;
    s_view.travel_report = &s_travel_report;
    s_view.work = &s_work;
    s_view.farm = &g_app.farm;
    s_view.roster_travels = g_app.travels.pets;
    s_view.roster_travel_reports = g_app.travel_reports.pets;
    s_view.roster_works = g_app.works.pets;
    s_view.weapons = &s_weapons;
    s_view.weather = &g_app.weather;
    s_view.barometer = barometer_service_current();
    s_view.roster_pets = g_app.roster.pets;
    s_view.roster_count = s_pet_count;
    s_view.active_pet_index = s_pet_index;
    s_view.battery_percent = (uint8_t)s_battery_percent;
    s_view.charging = s_charging;
    s_view.volume_percent = s_settings.volume_percent;
    s_view.backlight_percent = s_settings.backlight_percent;
    s_view.auto_sleep_value = s_settings.auto_sleep_value;
    s_view.sound_enabled = s_settings.sound_enabled;
    s_view.grumpy = app_pet_grumpy_active();
    s_view.interaction_index =
        s_view.interaction_index < PET_INTERACTION_COUNT
            ? s_view.interaction_index : 0;
    s_view.interaction_anim_type =
        s_view.interaction_anim_type < PET_INTERACTION_COUNT
            ? s_view.interaction_anim_type : PET_INTERACTION_HEAD;
    s_view.network_state = (uint8_t)time_service_get_state();
    s_view.sd_ready = storage_sd_ready();
    s_view.storage_ready = storage_internal_ready();
    s_view.now_ms = app_now_ms();
    s_view.compact_menu_context = g_app.compact_menu_context;
    s_view.compact_menu_index = g_app.compact_menu_index;
    s_view.interaction_combo =
        pet_interaction_combo(&s_interaction_runtime, s_view.now_ms);
    struct tm local_time;
    if (time_service_get_local_tm(&local_time)) {
        snprintf(s_view.clock_text, sizeof(s_view.clock_text), "%02d:%02d",
                 local_time.tm_hour, local_time.tm_min);
    } else {
        s_view.clock_text[0] = '\0';
    }
    s_view.toast = (int32_t)(s_toast_until_ms - s_view.now_ms) > 0 ? s_toast : NULL;
    if (!s_has_last_screen || s_last_screen != s_screen) {
        s_has_last_screen = true;
        s_last_screen = s_screen;
        s_screen_entered_ms = s_view.now_ms;
    }

    switch (s_screen) {
    case APP_SCREEN_HOME:
        ui_draw_home(&s_view);
        break;
    case APP_SCREEN_INTERACTION:
        ui_draw_interaction(&s_view);
        break;
    case APP_SCREEN_FEED:
        ui_draw_feed(&s_view);
        break;
    case APP_SCREEN_CLEAN:
        ui_draw_clean(&s_view);
        break;
    case APP_SCREEN_STATUS:
        ui_draw_status(&s_view);
        break;
    case APP_SCREEN_PERSONALITY:
        ui_draw_personality(&s_view);
        break;
    case APP_SCREEN_CAREER:
        ui_draw_career(&s_view);
        break;
    case APP_SCREEN_WORK_CENTER:
        app_work_center_render();
        break;
    case APP_SCREEN_CLINIC:
        ui_draw_clinic(&s_view);
        break;
    case APP_SCREEN_TRAVEL:
        ui_draw_travel(&s_view);
        break;
    case APP_SCREEN_TRAVEL_COLLECTION:
        ui_draw_travel_collection(&s_view);
        break;
    case APP_SCREEN_TRAVEL_SHOP:
        ui_draw_travel_shop(&s_view);
        break;
    case APP_SCREEN_TRAVEL_REPORTS:
        ui_draw_travel_reports(&s_view);
        break;
    case APP_SCREEN_SYSTEM_MENU:
        ui_draw_system_menu(&s_view);
        break;
    case APP_SCREEN_ARCADE:
        ui_draw_arcade(&s_view);
        break;
    case APP_SCREEN_GAME:
        switch (s_game_kind) {
        case GAME_DINO:
            dino_game_draw(&s_game.dino, s_view.now_ms);
            break;
        case GAME_TRAIN:
            train_game_draw(&s_game.train, s_view.now_ms);
            break;
        case GAME_BATTLE:
            battle_game_draw(&s_game.battle, s_view.now_ms);
            break;
        case GAME_MEMORY:
            memory_game_draw(&s_game.memory, s_view.now_ms);
            break;
        case GAME_RHYTHM:
            rhythm_game_draw(&s_game.rhythm, s_view.now_ms);
            break;
        case GAME_JUMP:
            jump_game_draw(&s_game.jump, s_view.now_ms);
            break;
        case GAME_FISH:
            fish_game_draw(&s_game.fish, s_view.now_ms);
            break;
        case GAME_DIG:
            dig_game_draw(&s_game.dig, s_view.now_ms);
            break;
        case GAME_SNACK:
            snack_catch_draw(&s_game.snack, s_view.now_ms);
            break;
        case GAME_SIMON:
            simon_game_draw(&s_game.simon, s_view.now_ms);
            break;
        case GAME_EXPLORE:
            explore_game_draw(&s_game.explore, s_view.now_ms);
            break;
        case GAME_GOMOKU:
            gomoku_game_draw(&s_game.gomoku, s_view.now_ms);
            break;
        case GAME_WORLD_BOSS:
            world_boss_game_draw(&s_game.world_boss, s_view.now_ms);
            break;
        case GAME_RPG:
            rpg_game_draw(&s_game.rpg, s_view.now_ms);
            break;
        case GAME_PARKOUR:
            parkour_game_draw(&s_game.parkour, s_view.now_ms);
            break;
        case GAME_PINBALL:
            pinball_game_draw(&s_game.pinball, s_view.now_ms);
            break;
        case GAME_FLAPPY:
            flappy_game_draw(&s_game.flappy, s_view.now_ms);
            break;
        case GAME_SURVIVOR:
            survivor_game_draw(&s_game.survivor, s_view.now_ms);
            break;
        case GAME_COOP_BREAKOUT:
            coop_breakout_game_draw(&s_game.breakout, s_view.now_ms);
            break;
        default:
            break;
        }
        break;
    case APP_SCREEN_EGG_SELECT:
        ui_draw_egg_select(&s_view);
        break;
    case APP_SCREEN_CONFIRM:
        ui_draw_confirm(&s_view,
                        s_confirm_action == CONFIRM_NEW_PET ? I18N_NEW_PET :
                        s_confirm_action == CONFIRM_DELETE_PET ? I18N_DELETE_PET :
                        s_confirm_action == CONFIRM_CHANGE_CAREER
                            ? I18N_CAREER_RESET_WARNING :
                        s_confirm_action == CONFIRM_RESTORE_SD
                            ? I18N_SD_LOAD :
#if APP_COMPACT_INPUT
                        s_confirm_action == CONFIRM_POWER_OFF
                            ? I18N_SOFT_POWER_OFF :
#endif
                        I18N_DELETE_SAVE);
        break;
    case APP_SCREEN_EVENT:
        s_view.event_type = (uint8_t)s_world_events.type;
        s_view.event_remaining_ms = world_event_remaining_ms(&s_world_events, s_view.now_ms);
        ui_draw_event(&s_view);
        break;
    case APP_SCREEN_EVENT_RESULT:
        s_view.event_type = (uint8_t)s_pending_event_type;
        s_view.event_outcome = (uint8_t)s_pending_event_outcome;
        ui_draw_event_result(&s_view, s_pending_event_accepted);
        break;
    case APP_SCREEN_SHOP:
        ui_draw_shop(&s_view);
        break;
    case APP_SCREEN_ARMORY:
        ui_draw_armory(&s_view);
        break;
    case APP_SCREEN_PETS:
        ui_draw_pets(&s_view);
        break;
    case APP_SCREEN_FARM:
        app_farm_render();
        break;
    case APP_SCREEN_FILE_SHARE: {
        char url[40] = "";
        file_server_url(url, sizeof(url));
        const char *ssid = file_server_hotspot_ssid();
        file_share_ui_draw(
            file_server_active(), url, ssid,
            ssid[0] != '\0' ? time_service_portal_password() : "");
        break;
    }
    case APP_SCREEN_SOCIAL:
        app_social_render();
        break;
    case APP_SCREEN_RESTORE_RESULT: {
        uint8_t seconds = 0;
        if (s_restore_succeeded &&
            (int32_t)(s_restore_restart_at_ms - s_view.now_ms) > 0) {
            seconds = (uint8_t)((s_restore_restart_at_ms - s_view.now_ms +
                                 999u) / 1000u);
        }
        ui_draw_restore_result(&s_view, s_restore_succeeded, seconds);
        break;
    }
    case APP_SCREEN_DIARY:
        diary_ui_draw(&s_view, s_ai_diary);
        break;
    case APP_SCREEN_DIVINATION:
        app_divination_render();
        break;
    default:
        ui_draw_home(&s_view);
        break;
    }

#if APP_COMPACT_INPUT
    if (g_app.compact_menu_active) {
        ui_draw_compact_menu(&s_view);
    }
#endif

    uint8_t game_countdown = 0;
    if (s_screen == APP_SCREEN_GAME && s_game_countdown_active &&
        !g_app.compact_menu_active) {
        int32_t remaining = (int32_t)(s_game_ready_ms - s_view.now_ms);
        if (remaining > 0) {
            game_countdown = (uint8_t)((remaining + 999) / 1000);
        }
    }

    if (s_screen != APP_SCREEN_HOME &&
        s_screen != APP_SCREEN_INTERACTION &&
        s_view.toast != NULL) {
        ui_draw_toast(s_view.toast);
    }
    if (show_transition) {
        draw_screen_transition(s_view.now_ms);
    }
    if (game_countdown > 0) {
        draw_game_countdown(game_countdown);
    }
    display_present();
}

void app_render(void)
{
    app_render_frame(true);
}

void app_render_snapshot(void)
{
    app_render_frame(false);
}

