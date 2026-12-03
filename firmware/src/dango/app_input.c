#include "app_internal.h"

#include <stdio.h>
#include <string.h>

#include "app_care.h"
#include "ai_diary.h"
#include "app_weather.h"
#include "audio.h"
#include "bedding.h"
#include "board.h"
#include "display.h"
#include "esp_random.h"
#include "esp_system.h"
#include "file_server.h"
#include "floor_decor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "power.h"
#include "pet_audio.h"
#include "shop_catalog.h"
#include "time_service.h"
#include "wall_decor.h"

static app_screen_t s_system_menu_source = APP_SCREEN_HOME;
static void open_travel_collection(void);
static void handle_event(const input_event_t *event);

static void open_system_menu(ui_menu_item_t initial_item)
{
    if (s_screen != APP_SCREEN_SYSTEM_MENU) {
        s_system_menu_source = s_screen;
    }
    s_screen = APP_SCREEN_SYSTEM_MENU;
    s_view.menu_index = (uint8_t)initial_item;
}

#if BOARD_COMPACT_INPUT
static ui_compact_menu_context_t compact_menu_context_for_screen(void)
{
    if (s_screen == APP_SCREEN_GAME) {
        return UI_COMPACT_MENU_GAME;
    }
    if (s_screen == APP_SCREEN_TRAVEL) {
#if TRAVEL_MANUAL_END_BUTTON_ENABLED
        if (s_travel.active) {
            return UI_COMPACT_MENU_TRAVEL_ACTIVE;
        }
#endif
        return UI_COMPACT_MENU_TRAVEL;
    }
    if (s_screen == APP_SCREEN_TRAVEL_COLLECTION &&
        !s_view.travel_collection_detail) {
        return UI_COMPACT_MENU_TRAVEL_COLLECTION;
    }
    if (s_screen == APP_SCREEN_WORK_CENTER) {
        return UI_COMPACT_MENU_WORK_CENTER;
    }
    return UI_COMPACT_MENU_PAGE;
}

static bool compact_menu_required(void)
{
    return s_screen == APP_SCREEN_GAME ||
           s_screen == APP_SCREEN_TRAVEL ||
           (s_screen == APP_SCREEN_TRAVEL_COLLECTION &&
            !s_view.travel_collection_detail) ||
           s_screen == APP_SCREEN_WORK_CENTER;
}

static void open_compact_menu(void)
{
    g_app.compact_menu_context =
        (uint8_t)compact_menu_context_for_screen();
    g_app.compact_menu_index = 0;
    g_app.compact_menu_active = true;
    audio_play(AUDIO_FX_CONFIRM);
}

static void close_compact_menu(void)
{
    g_app.compact_menu_active = false;
    g_app.compact_menu_index = 0;
    audio_play(AUDIO_FX_CANCEL);
}

static void compact_exit_page(void)
{
    close_compact_menu();
    input_event_t back = {
        .key = INPUT_KEY_B,
        .type = INPUT_EVENT_PRESS,
        .source = INPUT_SOURCE_GPIO,
    };
    handle_event(&back);
}

static void handle_compact_menu(const input_event_t *event)
{
    ui_compact_menu_context_t context =
        (ui_compact_menu_context_t)g_app.compact_menu_context;
    uint8_t count = ui_compact_menu_option_count(context);
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT) {
        g_app.compact_menu_index =
            event->key == INPUT_KEY_RIGHT
                ? (uint8_t)((g_app.compact_menu_index + 1u) % count)
                : (uint8_t)((g_app.compact_menu_index + count - 1u) % count);
        audio_play(AUDIO_FX_CLICK);
        return;
    }
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
        uint8_t index = g_app.compact_menu_index;
        if (index == 0) {
            close_compact_menu();
            return;
        }
        if (context == UI_COMPACT_MENU_GAME) {
            g_app.compact_menu_active = false;
            app_finish_game();
            return;
        }
        if ((context == UI_COMPACT_MENU_TRAVEL ||
             context == UI_COMPACT_MENU_TRAVEL_ACTIVE) &&
            index == 1) {
            g_app.compact_menu_active = false;
            open_travel_collection();
            return;
        }
        if (context == UI_COMPACT_MENU_TRAVEL_ACTIVE && index == 2) {
            bool ended = app_end_active_travel();
            g_app.compact_menu_active = false;
            s_screen = APP_SCREEN_HOME;
            app_show_toast(i18n_text(ended ? I18N_TRAVEL_ENDED
                                           : I18N_OPERATION_FAILED),
                           1600);
            audio_play(ended ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
            return;
        }
        if (context == UI_COMPACT_MENU_TRAVEL_COLLECTION && index == 1) {
            g_app.compact_menu_active = false;
            s_view.travel_shop_index = 0;
            s_screen = APP_SCREEN_TRAVEL_SHOP;
            audio_play(AUDIO_FX_CONFIRM);
            return;
        }
        if (context == UI_COMPACT_MENU_WORK_CENTER && index == 1) {
            g_app.compact_menu_active = false;
            input_event_t toggle = {
                .key = INPUT_KEY_SELECT,
                .type = INPUT_EVENT_PRESS,
                .source = INPUT_SOURCE_GPIO,
            };
            app_handle_work_center(&toggle);
            return;
        }
        compact_exit_page();
        return;
    }
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
        close_compact_menu();
    }
}

static input_key_t compact_vertical_key(input_key_t key)
{
    if (key == INPUT_KEY_LEFT) {
        return INPUT_KEY_UP;
    }
    if (key == INPUT_KEY_RIGHT) {
        return INPUT_KEY_DOWN;
    }
    return key;
}
#endif

static void open_interaction_page(void)
{
    s_view.home_shortcut_focus = false;
    s_view.interaction_index = app_pet_grumpy_active()
                                   ? PET_INTERACTION_HUG
                                   : PET_INTERACTION_HEAD;
    s_view.interaction_anim_type = s_view.interaction_index;
    s_view.interaction_result = PET_INTERACTION_OK;
    s_view.interaction_anim_until = 0;
    s_screen = APP_SCREEN_INTERACTION;
    audio_play(AUDIO_FX_CONFIRM);
}

static const char *random_grumpy_message(void)
{
    static const i18n_key_t messages[] = {
        I18N_STILL_GRUMPY, I18N_GRUMPY_PET_MORE,
        I18N_GRUMPY_HUG, I18N_GRUMPY_HMPH,
    };
    static uint8_t last_index = UINT8_MAX;
    enum { MESSAGE_COUNT = sizeof(messages) / sizeof(messages[0]) };
    uint8_t index = (uint8_t)(esp_random() % MESSAGE_COUNT);
    if (index == last_index) {
        index = (uint8_t)((index + 1u + esp_random() % (MESSAGE_COUNT - 1u)) %
                          MESSAGE_COUNT);
    }
    last_index = index;
    return i18n_text(messages[index]);
}

static void handle_game(const input_event_t *event)
{
    if (s_game_countdown_active) {
        return;
    }
    if (app_game_is_complete()) {
        if (app_social_coop_game_active()) {
            /* Survivor uses A to fire, so only a fresh A press may confirm
             * the results screen; this keeps the ending shot from skipping it. */
            bool breakout_confirm =
                s_game_kind == GAME_COOP_BREAKOUT &&
                event->key == INPUT_KEY_A &&
                event->type == INPUT_EVENT_PRESS;
            if (event->key == INPUT_KEY_START ||
                event->key == INPUT_KEY_B ||
                event->key == INPUT_KEY_MENU ||
                breakout_confirm) {
                audio_play(AUDIO_FX_CONFIRM);
                app_finish_game();
            }
            return;
        }
        if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
            audio_play(AUDIO_FX_CONFIRM);
            app_restart_game();
        } else if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            audio_play(AUDIO_FX_CANCEL);
            app_finish_game();
        }
        return;
    }
    bool parkour_map_select =
        s_game_kind == GAME_PARKOUR &&
        s_game.parkour.phase == PARKOUR_PHASE_MAP_SELECT;
    bool handled = false;
    switch (s_game_kind) {
    case GAME_DINO:
        handled = dino_game_handle_key(&s_game.dino, event->key);
        break;
    case GAME_TRAIN:
        handled = train_game_handle_key(&s_game.train, event->key);
        break;
    case GAME_BATTLE:
        handled = battle_game_handle_key(&s_game.battle, event->key);
        break;
    case GAME_MEMORY:
        handled = memory_game_handle_key(&s_game.memory, event->key);
        break;
    case GAME_RHYTHM:
        handled = rhythm_game_handle_key(&s_game.rhythm, event->key);
        break;
    case GAME_JUMP:
        handled = jump_game_handle_key(&s_game.jump, event->key);
        break;
    case GAME_FISH:
        handled = fish_game_handle_key(&s_game.fish, event->key);
        break;
    case GAME_DIG:
        handled = dig_game_handle_key(&s_game.dig, event->key);
        break;
    case GAME_SNACK:
        handled = snack_catch_handle_key(&s_game.snack, event->key);
        break;
    case GAME_SIMON:
        handled = simon_game_handle_key(&s_game.simon, event->key);
        break;
    case GAME_EXPLORE:
        handled = explore_game_handle_key(&s_game.explore, event->key);
        break;
    case GAME_GOMOKU:
        handled = gomoku_game_handle_key(&s_game.gomoku, event->key);
        break;
    case GAME_WORLD_BOSS:
        handled = world_boss_game_handle_key(&s_game.world_boss, event->key);
        break;
    case GAME_RPG:
        handled = rpg_game_handle_key(&s_game.rpg, event->key);
        break;
    case GAME_PARKOUR:
        handled = parkour_game_handle_key(&s_game.parkour, event->key);
        break;
    case GAME_PINBALL:
        handled = pinball_game_handle_key(&s_game.pinball, event->key);
        break;
    case GAME_FLAPPY:
        if (event->key == INPUT_KEY_RIGHT &&
            event->type != INPUT_EVENT_PRESS) {
            handled = true;
        } else {
            handled = flappy_game_handle_key(&s_game.flappy, event->key);
        }
        break;
    case GAME_SURVIVOR:
        handled = survivor_game_handle_key(&s_game.survivor, event->key);
        break;
    case GAME_COOP_BREAKOUT:
        handled = coop_breakout_game_handle_key(&s_game.breakout, event->key);
        break;
    default:
        break;
    }
    bool flappy_action =
        s_game_kind == GAME_FLAPPY &&
        (event->key == INPUT_KEY_A || event->key == INPUT_KEY_UP ||
         event->key == INPUT_KEY_RIGHT);
    bool rhythm_note_action =
        s_game_kind == GAME_RHYTHM &&
        !s_game.rhythm.paused && !s_game.rhythm.complete &&
        (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT ||
         event->key == INPUT_KEY_A
#if !APP_COMPACT_INPUT
         || event->key == INPUT_KEY_B
#endif
        );
    bool survivor_action =
        s_game_kind == GAME_SURVIVOR &&
        (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT ||
         event->key == INPUT_KEY_A);
    bool breakout_action =
        s_game_kind == GAME_COOP_BREAKOUT &&
        (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT ||
         event->key == INPUT_KEY_A);
    if (handled && event->type != INPUT_EVENT_REPEAT && !flappy_action &&
        !rhythm_note_action && !survivor_action && !breakout_action) {
        audio_play(AUDIO_FX_CLICK);
    }
    if (handled && event->key != INPUT_KEY_B &&
        event->key != INPUT_KEY_MENU && !app_game_exit_requested()) {
        if (parkour_map_select) {
            s_game_has_activity =
                s_game_has_activity ||
                ((event->key == INPUT_KEY_A ||
                  event->key == INPUT_KEY_START) &&
                 s_game.parkour.phase == PARKOUR_PHASE_RUNNING);
        } else if (event->key == INPUT_KEY_START) {
            /* Start pauses active games but must not create a reward run. */
        } else if (s_game_kind == GAME_GOMOKU) {
            s_game_has_activity =
                s_game_has_activity || s_game.gomoku.board.moves > 0;
        } else {
            s_game_has_activity = true;
        }
    }
    if (app_game_exit_requested()) {
        app_finish_game();
    }
}

static void handle_care_action(void)
{
    /* Shared gates keep travel, illness, work and a trip from being interrupted. */
    pet_action_result_t result = PET_ACTION_REFUSED;
    const char *toast = NULL;
    audio_fx_t sound = AUDIO_FX_CONFIRM;
    bool voice_played = false;
    ui_action_t action = (ui_action_t)s_view.action_index;

    if (action == UI_ACTION_FARM) {
        app_open_farm(false);
        return;
    }
    if (action == UI_ACTION_SOCIAL) {
        app_social_open();
        return;
    }
    if (action == UI_ACTION_TRAVEL) {
        if (app_work_blocks_travel()) {
            app_show_toast(i18n_text(s_work.status == WORK_STATUS_IDLE
                                         ? I18N_WORKDAY : I18N_WORKING),
                           1500);
            audio_play(AUDIO_FX_CANCEL);
            return;
        }
        if (!s_travel.active &&
            s_travel.report_ready == TRAVEL_REPORT_NONE &&
            s_pet.energy < 120) {
            app_show_toast(i18n_text(I18N_TOO_TIRED), 1500);
            audio_play(AUDIO_FX_ALERT);
            return;
        }
        s_screen = APP_SCREEN_TRAVEL;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    if (pet_is_hospitalized(&s_pet)) {
        app_show_toast(i18n_text(I18N_HOSPITAL), 1600);
        audio_play(AUDIO_FX_ALERT);
        return;
    }
    bool travel_access_allowed =
        action == UI_ACTION_STATUS ||
#if APP_BOARD_DANGO_BOY
        action == UI_ACTION_SHOP || action == UI_ACTION_PETS;
#else
        false;
#endif
    if (s_travel.active && !travel_access_allowed) {
        app_show_toast(i18n_text(I18N_TRAVELING), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_work.status == WORK_STATUS_WORKING &&
        action != UI_ACTION_STATUS) {
        app_show_toast(i18n_text(I18N_WORKING), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }

    switch (action) {
    case UI_ACTION_FEED:
        app_care_open_feed();
        return;
    case UI_ACTION_PLAY:
        s_screen = APP_SCREEN_ARCADE;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    case UI_ACTION_CLEAN:
        app_care_open_clean();
        return;
    case UI_ACTION_SLEEP: {
        bool was_asleep = s_pet.asleep;
        result = pet_toggle_sleep(&s_pet);
        toast = result == PET_ACTION_TOO_HUNGRY
                    ? i18n_text(I18N_NEED_FOOD)
                    : result == PET_ACTION_TOO_DIRTY
                          ? i18n_text(I18N_NEED_CLEAN)
                    : s_pet.asleep ? i18n_text(I18N_GOOD_NIGHT)
                                   : i18n_text(I18N_GOOD_MORNING);
        if (result == PET_ACTION_OK) {
            app_note_manual_sleep_choice();
            if (was_asleep && !s_pet.asleep) {
                app_note_pet_wake(true);
            }
            pet_audio_play(s_pet.asleep ? PET_VOICE_SLEEP : PET_VOICE_WAKE);
            voice_played = true;
        }
        sound = result == PET_ACTION_OK ? AUDIO_FX_CONFIRM :
                result == PET_ACTION_TOO_HUNGRY ||
                        result == PET_ACTION_TOO_DIRTY
                    ? AUDIO_FX_ALERT : AUDIO_FX_CANCEL;
        break;
    }
    case UI_ACTION_STATUS:
        s_screen = APP_SCREEN_STATUS;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    case UI_ACTION_SHOP:
        s_view.shop_return_home = true;
        s_view.shop_tab = SHOP_TAB_MEAL;
        s_view.shop_index = 0;
        s_view.shop_focus_items = false;
        s_screen = APP_SCREEN_SHOP;
        audio_play(AUDIO_FX_CONFIRM);
        return;
#if APP_BOARD_DANGO_BOY
    case UI_ACTION_PETS:
        s_view.roster_index = s_pet_count > 0 ? s_pet_index : 0;
        s_screen = APP_SCREEN_PETS;
        audio_play(AUDIO_FX_CONFIRM);
        return;
#else
    case UI_ACTION_ARMORY:
        s_view.armory_return_home = true;
        s_view.weapon_index = s_weapons.equipped > PET_WEAPON_NONE
                                  ? s_weapons.equipped - 1u : 0;
        s_screen = APP_SCREEN_ARMORY;
        audio_play(AUDIO_FX_CONFIRM);
        return;
#endif
#if APP_COMPACT_INPUT
    case UI_ACTION_INTERACT:
        open_interaction_page();
        return;
#endif
    default:
        break;
    }

    if (result == PET_ACTION_OK) {
        app_save_pet(false);
    }
    app_show_toast(toast, 1800);
    if (!voice_played) {
        audio_play(sound);
    }
}

void app_enter_deep_sleep(void)
{
    file_server_stop();
    time_service_stop_all();
    /*
     * app_prepare_deep_sleep() puts all restable roster pets (including the
     * active one) to sleep with the AUTO_SLEEP flag, so they recover while the
     * device is off and can be woken again by the energy schedule.
     */
    app_prepare_deep_sleep();
    app_save_pet(true);
    s_settings.deep_sleep_mode = 1;
    app_save_settings();
    app_show_toast(i18n_text(I18N_GOOD_NIGHT), 700);
    display_clear(DISPLAY_BLACK);
    display_present();
    display_enter_sleep();
    board_prepare_deep_sleep();
    audio_shutdown();
    vTaskDelay(pdMS_TO_TICKS(150));
    power_enter_deep_sleep();
}

static void activate_home_shortcut(void)
{
    ui_home_shortcut_t shortcut =
        (ui_home_shortcut_t)s_view.home_shortcut_index;
    if (shortcut == UI_HOME_SHORTCUT_WORK_CENTER) {
        app_open_work_center();
    } else if (shortcut == UI_HOME_SHORTCUT_PETS) {
        s_view.roster_index = s_pet_count > 0 ? s_pet_index : 0;
        s_screen = APP_SCREEN_PETS;
        audio_play(AUDIO_FX_CONFIRM);
    } else if (shortcut == UI_HOME_SHORTCUT_DIVINATION) {
        app_divination_open();
    } else if (shortcut == UI_HOME_SHORTCUT_HIBERNATE) {
        app_enter_deep_sleep();
    }
}

static void handle_home(const input_event_t *event, bool long_press)
{
    /* HOME uses two focus rows: the care dock and the utility shortcuts. */
    if (long_press) {
        if (event->key == INPUT_KEY_MENU) {
            s_view.home_shortcut_focus = false;
            open_system_menu(UI_MENU_LANGUAGE);
            audio_play(AUDIO_FX_CONFIRM);
        } else if (event->key == INPUT_KEY_B) {
            if (s_travel.active) {
                app_show_toast(i18n_text(I18N_TRAVELING), 1400);
                audio_play(AUDIO_FX_CANCEL);
            } else if (s_pet.stage == PET_STAGE_EGG) {
                app_show_toast(i18n_text(I18N_REFUSED), 1400);
                audio_play(AUDIO_FX_CANCEL);
            } else {
                open_interaction_page();
            }
        }
        return;
    }
    switch (event->key) {
    case INPUT_KEY_LEFT:
        if (s_view.home_shortcut_focus) {
            s_view.home_shortcut_index =
                s_view.home_shortcut_index == 0
                    ? UI_HOME_SHORTCUT_COUNT - 1
                    : s_view.home_shortcut_index - 1;
        } else {
            s_view.action_index =
                s_view.action_index == 0 ? UI_ACTION_COUNT - 1
                                         : s_view.action_index - 1;
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        if (s_view.home_shortcut_focus) {
            s_view.home_shortcut_index =
                (uint8_t)((s_view.home_shortcut_index + 1u) %
                          UI_HOME_SHORTCUT_COUNT);
        } else {
            s_view.action_index =
                (s_view.action_index + 1) % UI_ACTION_COUNT;
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_UP:
        if (!s_view.home_shortcut_focus) {
            s_view.home_shortcut_focus = true;
            if (s_view.home_shortcut_index >= UI_HOME_SHORTCUT_COUNT) {
                s_view.home_shortcut_index = UI_HOME_SHORTCUT_WORK_CENTER;
            }
            audio_play(AUDIO_FX_CLICK);
        }
        break;
    case INPUT_KEY_DOWN:
        if (s_view.home_shortcut_focus) {
            s_view.home_shortcut_focus = false;
            audio_play(AUDIO_FX_CLICK);
        } else {
            audio_play(AUDIO_FX_CLICK);
        }
        break;
    case INPUT_KEY_A:
        if (s_view.home_shortcut_focus) {
            activate_home_shortcut();
        } else {
            handle_care_action();
        }
        break;
    case INPUT_KEY_B: {
        if (s_view.home_shortcut_focus) {
            s_view.home_shortcut_focus = false;
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (s_travel.active) {
            app_show_toast(i18n_text(I18N_TRAVELING), 1400);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        uint32_t current = app_now_ms();
        if ((int32_t)(s_home_pet_ready_ms - current) > 0) {
            app_show_toast(i18n_text(I18N_COOLDOWN), 1200);
            audio_play(AUDIO_FX_CLICK);
            break;
        }
        if (s_pet.stage == PET_STAGE_EGG) {
            bool was_egg = s_pet.stage == PET_STAGE_EGG;
            pet_pet_pet(&s_pet);
            app_record_care(PET_PROFILE_CARE_PET);
            s_home_pet_ready_ms =
                current + PET_HOME_PET_COOLDOWN_MS;
            app_show_toast(was_egg && s_pet.stage == PET_STAGE_BABY
                           ? i18n_text(I18N_HATCHED)
                           : i18n_text(I18N_HAPPY_MSG),
                       1600);
            audio_play(was_egg && s_pet.stage == PET_STAGE_BABY
                           ? AUDIO_FX_HATCH : AUDIO_FX_HAPPY);
        } else {
            pet_action_result_t result = pet_pet_pet(&s_pet);
            uint8_t soothe_result = 0;
            if (result == PET_ACTION_OK) {
                app_record_care(PET_PROFILE_CARE_PET);
                soothe_result = app_soothe_pet_grumpy();
                s_home_pet_ready_ms =
                    current + PET_HOME_PET_COOLDOWN_MS;
                s_view.home_pet_anim_until_ms =
                    app_now_ms() + 1200u;
            }
            app_show_toast(
                result == PET_ACTION_HOSPITALIZED ? i18n_text(I18N_HOSPITAL) :
                result == PET_ACTION_ASLEEP ? i18n_text(I18N_GOOD_NIGHT)
                : soothe_result == 1 ? i18n_text(I18N_SOOTHED)
                : soothe_result > 1 ? random_grumpy_message()
                                            : i18n_text(I18N_HAPPY_MSG),
                       1400);
            if (result == PET_ACTION_OK) {
                pet_audio_play(
                    soothe_result > 1 ? PET_VOICE_GRUMPY
                                      : PET_VOICE_INTERACT_HEAD);
            } else {
                audio_play(AUDIO_FX_CANCEL);
            }
        }
        app_save_pet(false);
        break;
    }
    case INPUT_KEY_START:
        s_view.home_shortcut_focus = false;
        if (s_travel.active) {
            app_show_toast(i18n_text(I18N_TRAVELING), 1400);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        s_screen = APP_SCREEN_ARCADE;
        audio_play(AUDIO_FX_CONFIRM);
        break;
    case INPUT_KEY_SELECT:
        s_view.home_shortcut_focus = false;
        if (s_work.status == WORK_STATUS_WORKING ||
            s_work.status == WORK_STATUS_REPORT) {
            app_open_work_center();
        } else {
            s_screen = APP_SCREEN_STATUS;
            s_view.stats_index = UI_STATS_MEDICINE;
            audio_play(AUDIO_FX_CONFIRM);
        }
        break;
    case INPUT_KEY_MENU:
        s_view.home_shortcut_focus = false;
        open_system_menu(UI_MENU_LANGUAGE);
        audio_play(AUDIO_FX_CONFIRM);
        break;
    default:
        break;
    }
}

static const char *interaction_success_text(pet_interaction_type_t type)
{
    static const i18n_key_t keys[PET_INTERACTION_COUNT] = {
        I18N_INTERACT_REACT_HEAD, I18N_INTERACT_REACT_CHIN,
        I18N_INTERACT_REACT_BELLY, I18N_INTERACT_REACT_TOY,
        I18N_INTERACT_REACT_HUG,
    };
    return type < PET_INTERACTION_COUNT
               ? i18n_text(keys[type]) : i18n_text(I18N_HAPPY_MSG);
}

static pet_voice_t interaction_voice(pet_interaction_type_t type)
{
    static const pet_voice_t voices[PET_INTERACTION_COUNT] = {
        PET_VOICE_INTERACT_HEAD, PET_VOICE_INTERACT_CHIN,
        PET_VOICE_INTERACT_BELLY, PET_VOICE_INTERACT_TOY,
        PET_VOICE_INTERACT_HUG,
    };
    return type < PET_INTERACTION_COUNT ? voices[type]
                                        : PET_VOICE_HAPPY;
}

static const char *interaction_result_text(pet_interaction_result_t result)
{
    switch (result) {
    case PET_INTERACTION_ASLEEP:
        return i18n_text(I18N_GOOD_NIGHT);
    case PET_INTERACTION_HOSPITALIZED:
        return i18n_text(I18N_HOSPITAL);
    case PET_INTERACTION_NEED_FOOD:
        return i18n_text(I18N_NEED_FOOD);
    case PET_INTERACTION_FULL:
        return i18n_text(I18N_FULL);
    case PET_INTERACTION_TOO_TIRED:
        return i18n_text(I18N_TOO_TIRED);
    case PET_INTERACTION_OVERSTIMULATED:
        return i18n_text(I18N_INTERACT_OVERSTIMULATED);
    case PET_INTERACTION_COOLDOWN:
        return i18n_text(I18N_COOLDOWN);
    default:
        return i18n_text(I18N_REFUSED);
    }
}

static void handle_interaction(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
    case INPUT_KEY_LEFT:
        s_view.interaction_index =
            s_view.interaction_index == 0
                ? PET_INTERACTION_COUNT - 1
                : s_view.interaction_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
    case INPUT_KEY_RIGHT:
        s_view.interaction_index =
            (uint8_t)((s_view.interaction_index + 1u) %
                      PET_INTERACTION_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        pet_interaction_type_t type =
            (pet_interaction_type_t)s_view.interaction_index;
        s_view.interaction_anim_type = (uint8_t)type;
        bool soothing_grumpy =
            app_pet_grumpy_active() &&
            type == PET_INTERACTION_HUG;
        if (app_pet_grumpy_active() && !soothing_grumpy) {
            s_view.interaction_result = PET_INTERACTION_REFUSED;
            s_view.interaction_anim_until = app_now_ms() + 1200u;
            app_show_toast(random_grumpy_message(), 1400);
            pet_audio_play(PET_VOICE_GRUMPY);
            break;
        }
        pet_interaction_result_t result =
            pet_interaction_apply(&s_pet, type,
                                  &s_interaction_runtime,
                                  app_now_ms());
        if (soothing_grumpy &&
            result == PET_INTERACTION_OVERSTIMULATED) {
            pet_interaction_runtime_reset(&s_interaction_runtime);
            result = pet_interaction_apply(&s_pet, type,
                                           &s_interaction_runtime,
                                           app_now_ms());
        }
        s_view.interaction_result = (uint8_t)result;
        s_view.interaction_anim_until = app_now_ms() + 1200u;
        const char *toast = NULL;
        if (result == PET_INTERACTION_OK) {
            bool cared = app_record_care(PET_PROFILE_CARE_PET);
            if (soothing_grumpy && app_pet_grumpy_active()) {
                uint8_t soothe = app_soothe_pet_grumpy();
                toast = soothe == 1 ? i18n_text(I18N_SOOTHED) :
                        soothe > 1 ? random_grumpy_message() :
                        interaction_success_text(type);
            } else {
                toast = interaction_success_text(type);
            }
            if (cared && !soothing_grumpy) {
                toast = i18n_text(I18N_FAVORITE_CARE);
            }
            app_save_pet(false);
            pet_audio_play(interaction_voice(type));
        } else {
            toast = interaction_result_text(result);
            if (result == PET_INTERACTION_COOLDOWN) {
                audio_play(AUDIO_FX_CLICK);
            } else if (result == PET_INTERACTION_OVERSTIMULATED ||
                       result == PET_INTERACTION_REFUSED) {
                pet_audio_play(PET_VOICE_GRUMPY);
            } else {
                audio_play(AUDIO_FX_CANCEL);
            }
        }
        app_show_toast(toast, 1400);
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
    case INPUT_KEY_SELECT:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_status(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.stats_index = (s_view.stats_index + UI_STATS_ACTION_COUNT - 1) %
                             UI_STATS_ACTION_COUNT;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.stats_index = (s_view.stats_index + 1) %
                             UI_STATS_ACTION_COUNT;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
        if (s_view.stats_index == UI_STATS_DIARY) {
            ai_diary_generate(&s_pet, &s_travel, &s_work, &s_farm,
                              app_weather_current(), app_now_ms(),
                              s_ai_diary, sizeof(s_ai_diary));
            s_screen = APP_SCREEN_DIARY;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        }
        if (s_view.stats_index == UI_STATS_PERSONALITY) {
            s_screen = APP_SCREEN_PERSONALITY;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        }
        if (s_view.stats_index == UI_STATS_CAREER) {
            if (!pet_career_available(&s_pet)) {
                app_show_toast(i18n_text(I18N_CAREER_LOCKED), 1500);
                audio_play(AUDIO_FX_CANCEL);
            } else {
                pet_career_t current = pet_career_get(&s_pet);
                s_view.career_index =
                    (uint8_t)current;
                s_screen = APP_SCREEN_CAREER;
                audio_play(AUDIO_FX_CONFIRM);
            }
            break;
        }
        if (s_travel.active) {
            app_show_toast(i18n_text(I18N_TRAVELING), 1400);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (s_view.stats_index == UI_STATS_MEDICINE) {
            if (!s_pet.sick) {
                app_show_toast(i18n_text(s_pet.frailty_seconds > 0
                                             ? I18N_REST_FIRST : I18N_NOT_SICK),
                               1400);
                audio_play(s_pet.frailty_seconds > 0
                               ? AUDIO_FX_ALERT : AUDIO_FX_CANCEL);
            } else {
                s_view.clinic_index = 0;
                s_screen = APP_SCREEN_CLINIC;
                audio_play(AUDIO_FX_CONFIRM);
            }
        } else if (s_view.stats_index == UI_STATS_DISCIPLINE) {
            pet_action_result_t result = pet_discipline(&s_pet);
            app_show_toast(
                result == PET_ACTION_HOSPITALIZED ? i18n_text(I18N_HOSPITAL) :
                result == PET_ACTION_OK ? i18n_text(I18N_DISCIPLINE)
                                        : i18n_text(I18N_REFUSED),
                       1500);
            if (result == PET_ACTION_OK) {
                app_record_care(PET_PROFILE_CARE_DISCIPLINE);
            }
            audio_play(result == PET_ACTION_OK ? AUDIO_FX_CONFIRM :
                       result == PET_ACTION_HOSPITALIZED
                           ? AUDIO_FX_ALERT : AUDIO_FX_CANCEL);
        } else if (s_view.stats_index == UI_STATS_CLAIM) {
            bool claimed = app_claim_daily_quests();
            app_show_toast(i18n_text(claimed ? I18N_CLAIMED
                                             : I18N_CLAIM_NOT_READY),
                           1400);
            audio_play(claimed ? AUDIO_FX_HAPPY : AUDIO_FX_CANCEL);
        }
        if (pet_state_valid(&s_pet)) {
            app_save_pet(false);
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_SELECT:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_personality(const input_event_t *event)
{
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU ||
        event->key == INPUT_KEY_SELECT) {
        s_screen = APP_SCREEN_STATUS;
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_diary(const input_event_t *event)
{
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU ||
        event->key == INPUT_KEY_SELECT) {
        s_screen = APP_SCREEN_STATUS;
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_career(const input_event_t *event)
{
    enum { CAREER_SELECT_COUNT = PET_CAREER_COUNT };
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.career_index =
            s_view.career_index == 0 ? CAREER_SELECT_COUNT - 1
                                     : s_view.career_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.career_index =
            (uint8_t)((s_view.career_index + 1u) % CAREER_SELECT_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (!pet_career_available(&s_pet)) {
            app_show_toast(i18n_text(I18N_CAREER_LOCKED), 1500);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (s_work.status == WORK_STATUS_WORKING) {
            app_show_toast(i18n_text(I18N_WORKING), 1400);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (s_work.status == WORK_STATUS_REPORT) {
            app_show_toast(i18n_text(I18N_WORK_REPORT), 1400);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        pet_career_t selected =
            (pet_career_t)s_view.career_index;
        pet_career_t current = pet_career_get(&s_pet);
        if (current == selected) {
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (current == PET_CAREER_NONE) {
            if (pet_career_assign(&s_pet, selected, true)) {
                s_work.career = (uint8_t)selected;
                s_work.auto_work = 0;
                app_save_pet(false);
                app_show_toast(ui_career_name(selected), 1600);
                audio_play(AUDIO_FX_CONFIRM);
            }
        } else {
            s_view.confirm_index = 1;
            s_confirm_action = CONFIRM_CHANGE_CAREER;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_ALERT);
        }
        break;
    }
    case INPUT_KEY_SELECT:
        app_open_work_center();
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_STATUS;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_clinic(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.clinic_index =
            s_view.clinic_index == 0 ? 2 : s_view.clinic_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.clinic_index = (s_view.clinic_index + 1) % 3;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        bool medicine_attempt =
            s_pet.disease_phase == PET_DISEASE_PHASE_ACTIVE;
        pet_medicine_t medicine =
            (pet_medicine_t)(s_view.clinic_index + 1);
        uint16_t medicine_price =
            medicine_attempt ? pet_medicine_price(medicine) : 0;
        if (medicine_attempt && s_pet.coins < medicine_price) {
            app_show_toast(i18n_text(I18N_NOT_ENOUGH_COINS), 1500);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        pet_treatment_result_t result =
            s_pet.disease_phase == PET_DISEASE_PHASE_REVIEW ||
                    s_pet.disease_phase == PET_DISEASE_PHASE_POST_HOSPITAL
                ? pet_checkup(&s_pet)
                : pet_treat(&s_pet, medicine);
        if (medicine_attempt) {
            s_pet.coins = s_pet.coins >= medicine_price
                              ? (uint16_t)(s_pet.coins - medicine_price) : 0;
        }
        i18n_key_t message =
            result == PET_TREATMENT_OK ? I18N_TREATING :
            result == PET_TREATMENT_WRONG ? I18N_WRONG_MEDICINE :
            result == PET_TREATMENT_HOSPITALIZED ? I18N_HOSPITAL :
            result == PET_TREATMENT_CURED ? I18N_CURED :
            result == PET_TREATMENT_NEEDS_CARE ? I18N_NEED_CARE :
            result == PET_TREATMENT_WAITING ? I18N_WAITING :
            result == PET_TREATMENT_NOT_READY ? I18N_WAITING :
            I18N_NOT_SICK;
        app_show_toast(i18n_text(message), 1700);
        if (result == PET_TREATMENT_CURED) {
            pet_audio_play(PET_VOICE_LOVE);
        } else if (result == PET_TREATMENT_OK) {
            pet_audio_play(PET_VOICE_HAPPY);
        } else if (result == PET_TREATMENT_WRONG ||
                   result == PET_TREATMENT_HOSPITALIZED) {
            pet_audio_play(PET_VOICE_SICK);
        } else {
            audio_play(AUDIO_FX_ALERT);
        }
        if (result == PET_TREATMENT_OK) {
            app_record_care(PET_PROFILE_CARE_MEDICINE);
            if (pet_career_get(&s_pet) == PET_CAREER_MEDIC) {
                app_add_career_mastery(s_pet_index, 2);
            }
        }
        if (result != PET_TREATMENT_NOT_SICK) {
            app_save_pet(false);
        }
        if (result == PET_TREATMENT_CURED) {
            s_screen = APP_SCREEN_STATUS;
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
    case INPUT_KEY_SELECT:
        s_screen = APP_SCREEN_STATUS;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

#if APP_BOARD_DANGO_BOY
static const uint8_t s_sleep_timer_options[] = {10, 30, 60, 0};
#else
static const uint8_t s_sleep_timer_options[] = {0, 1, 5, 10, 30};
#endif

static void cycle_sleep_timer(bool forward)
{
    uint8_t current = 0;
    for (uint8_t i = 0;
         i < sizeof(s_sleep_timer_options) /
                 sizeof(s_sleep_timer_options[0]);
         ++i) {
        if (s_sleep_timer_options[i] == s_settings.auto_sleep_value) {
            current = i;
            break;
        }
    }
    uint8_t count =
        sizeof(s_sleep_timer_options) / sizeof(s_sleep_timer_options[0]);
    current = forward ? (uint8_t)((current + 1u) % count)
                      : (uint8_t)((current + count - 1u) % count);
    s_settings.auto_sleep_value = s_sleep_timer_options[current];
    app_save_settings();
}

#define FILE_SHARE_CONNECT_TIMEOUT_MS 30000u

static bool s_file_share_connecting;
static uint32_t s_file_share_connect_deadline_ms;

static void clear_file_share_notice(void)
{
    s_toast[0] = '\0';
    s_toast_until_ms = 0;
}

static void open_file_share_page(void)
{
    esp_err_t err = file_server_start();
    if (err == ESP_OK) {
        clear_file_share_notice();
        s_screen = APP_SCREEN_FILE_SHARE;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    time_service_release_file_share();
    app_show_toast(i18n_text(I18N_OPERATION_FAILED), 1800);
    audio_play(AUDIO_FX_CANCEL);
}

static void begin_file_share(void)
{
    if (s_file_share_connecting) {
        return;
    }
    /*
     * Without saved credentials a station connection is impossible, so keep
     * the provisioning-hotspot fallback. Otherwise connect on demand first.
     */
    if (!time_service_has_credentials() ||
        time_service_station_connected()) {
        open_file_share_page();
        return;
    }
    time_service_acquire_file_share();
    s_file_share_connecting = true;
    s_file_share_connect_deadline_ms =
        app_now_ms() + FILE_SHARE_CONNECT_TIMEOUT_MS;
    char text[48];
    snprintf(text, sizeof(text), "%s %s",
             i18n_text(I18N_FILE_SHARE), i18n_text(I18N_WIFI_LINKING));
    app_show_toast(text, FILE_SHARE_CONNECT_TIMEOUT_MS);
    audio_play(AUDIO_FX_CONFIRM);
}

static void cancel_file_share_connect(void)
{
    s_file_share_connecting = false;
    time_service_release_file_share();
    clear_file_share_notice();
    audio_play(AUDIO_FX_CANCEL);
}

bool app_file_share_connecting(void)
{
    return s_file_share_connecting;
}

void app_update_file_share(void)
{
    if (!s_file_share_connecting) {
        return;
    }
    if (time_service_station_connected()) {
        s_file_share_connecting = false;
        open_file_share_page();
        return;
    }
    if ((int32_t)(s_file_share_connect_deadline_ms - app_now_ms()) >= 0) {
        return;
    }
    s_file_share_connecting = false;
    time_service_release_file_share();
    clear_file_share_notice();
    app_show_toast(i18n_text(I18N_OPERATION_FAILED), 1800);
    audio_play(AUDIO_FX_CANCEL);
}

static void handle_system_menu(const input_event_t *event)
{
    s_view.menu_index %= UI_MENU_COUNT;
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.menu_index = s_view.menu_index == 0 ? UI_MENU_COUNT - 1
                                                   : s_view.menu_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.menu_index = (s_view.menu_index + 1) % UI_MENU_COUNT;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT: {
        int direction = event->key == INPUT_KEY_LEFT ? -10 : 10;
        if (s_view.menu_index == UI_MENU_VOLUME) {
            int value = (int)s_settings.volume_percent + direction;
            s_settings.volume_percent = value < 0 ? 0 : value > 100 ? 100 : value;
            audio_set_volume(s_settings.volume_percent);
            audio_play(AUDIO_FX_CONFIRM);
            app_save_settings();
        } else if (s_view.menu_index == UI_MENU_BACKLIGHT) {
            int value = (int)s_settings.backlight_percent + direction;
            s_settings.backlight_percent = value < 10 ? 10 : value > 100 ? 100 : value;
            display_set_backlight_level(s_settings.backlight_percent);
            audio_play(AUDIO_FX_CLICK);
            app_save_settings();
        } else if (s_view.menu_index == UI_MENU_SLEEP_TIMER) {
            cycle_sleep_timer(event->key == INPUT_KEY_RIGHT);
            audio_play(AUDIO_FX_CLICK);
        }
        break;
    }
    case INPUT_KEY_A:
        switch ((ui_menu_item_t)s_view.menu_index) {
        case UI_MENU_LANGUAGE:
            s_settings.language = i18n_toggle_language();
            app_save_settings();
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_SOUND:
            s_settings.sound_enabled = !s_settings.sound_enabled;
            audio_set_enabled(s_settings.sound_enabled);
            app_save_settings();
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_VOLUME:
            s_settings.volume_percent = s_settings.volume_percent >= 100
                                            ? 0 : s_settings.volume_percent + 10;
            if (s_settings.volume_percent > 100) {
                s_settings.volume_percent = 100;
            }
            audio_set_volume(s_settings.volume_percent);
            app_save_settings();
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_BACKLIGHT:
            s_settings.backlight_percent = s_settings.backlight_percent >= 100
                                               ? 10 : s_settings.backlight_percent + 10;
            display_set_backlight_level(s_settings.backlight_percent);
            app_save_settings();
            audio_play(AUDIO_FX_CLICK);
            break;
#if APP_COMPACT_INPUT
        case UI_MENU_WORK_CENTER:
            app_open_work_center();
            break;
        case UI_MENU_DIVINATION:
            app_divination_open();
            break;
#endif
        case UI_MENU_SHOP:
            s_view.shop_return_home = false;
            s_view.shop_tab = SHOP_TAB_MEAL;
            s_view.shop_index = 0;
            s_view.shop_focus_items = false;
            s_screen = APP_SCREEN_SHOP;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_ARMORY:
            s_view.armory_return_home = false;
            s_view.weapon_index = s_weapons.equipped > PET_WEAPON_NONE
                                      ? s_weapons.equipped - 1u : 0;
            s_screen = APP_SCREEN_ARMORY;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_PETS:
            s_view.roster_index = s_pet_count > 0 ? s_pet_index : 0;
            s_screen = APP_SCREEN_PETS;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_SAVE:
            app_save_pet(true);
            app_show_toast(i18n_text(I18N_SAVED), 1500);
            audio_play(AUDIO_FX_CONFIRM);
            break;
#if !APP_COMPACT_INPUT
        case UI_MENU_SD_SAVE: {
            esp_err_t err = app_save_sd_snapshot();
            app_show_toast(i18n_text(err == ESP_OK
                                         ? I18N_SAVED
                                         : I18N_OPERATION_FAILED),
                           1800);
            audio_play(err == ESP_OK ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
            break;
        }
        case UI_MENU_SD_LOAD:
            if (!storage_ensure_sd()) {
                app_show_toast(i18n_text(I18N_NO_SD), 1600);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            s_confirm_action = CONFIRM_RESTORE_SD;
            s_view.confirm_index = 1;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
            break;
#endif
        case UI_MENU_SCREENSHOT: {
            app_screen_t source = s_system_menu_source;
            if (source == APP_SCREEN_SYSTEM_MENU) {
                source = APP_SCREEN_HOME;
            }
            s_screen = source;
            app_render_snapshot();
            char path[96];
            esp_err_t err = app_capture_screenshot(path, sizeof(path));
            s_screen = APP_SCREEN_SYSTEM_MENU;
            app_show_toast(i18n_text(err == ESP_OK
                                         ? I18N_SCREENSHOT_SAVED
                                         : I18N_OPERATION_FAILED),
                           1800);
            audio_play(err == ESP_OK ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
            break;
        }
        case UI_MENU_FILE_SHARE:
            begin_file_share();
            break;
        case UI_MENU_SOCIAL:
            app_social_open();
            break;
        case UI_MENU_NEW_PET:
            if (s_pet_count >= PET_ROSTER_MAX) {
                app_show_toast(i18n_text(I18N_ROSTER_FULL), 1600);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            s_confirm_action = CONFIRM_NEW_PET;
            s_view.confirm_index = 1;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_DELETE_SAVE:
            s_confirm_action = CONFIRM_DELETE_SAVE;
            s_view.confirm_index = 1;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_WIFI: {
            if (time_service_portal_active()) {
                esp_err_t err = time_service_stop_portal();
                app_show_toast(i18n_text(err == ESP_OK ? I18N_WIFI_CLOSED
                                                       : I18N_WIFI_OFFLINE),
                               1800);
                audio_play(err == ESP_OK ? AUDIO_FX_CANCEL : AUDIO_FX_ALERT);
            } else {
                esp_err_t err = time_service_start_portal();
                app_show_toast(i18n_text(err == ESP_OK ? I18N_WIFI_AP_NAME
                                                       : I18N_WIFI_OFFLINE),
                               5000);
                audio_play(err == ESP_OK ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
            }
            break;
        }
        case UI_MENU_SLEEP_TIMER:
            cycle_sleep_timer(true);
            audio_play(AUDIO_FX_CONFIRM);
            break;
        case UI_MENU_SLEEP:
            app_enter_deep_sleep();
            break;
#if APP_COMPACT_INPUT
        case UI_MENU_POWER_OFF:
            s_confirm_action = CONFIRM_POWER_OFF;
            s_view.confirm_index = 1;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
            break;
#endif
        case UI_MENU_BACK:
            s_screen = APP_SCREEN_HOME;
            audio_play(AUDIO_FX_CANCEL);
            break;
        default:
            break;
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

/* LEFT/RIGHT switches category tabs; UP/DOWN scrolls inside the selected tab. */
static void handle_shop(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
#if APP_COMPACT_INPUT
        if (s_view.shop_focus_items) {
            uint8_t count =
                shop_tab_item_count((shop_tab_t)s_view.shop_tab);
            s_view.shop_index =
                count == 0 ? 0 :
                s_view.shop_index == 0 ? count - 1
                                       : s_view.shop_index - 1;
            audio_play(AUDIO_FX_CLICK);
            break;
        }
#endif
        s_view.shop_tab =
            s_view.shop_tab == 0 ? SHOP_TAB_COUNT - 1
                                 : s_view.shop_tab - 1;
        s_view.shop_index = 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
#if APP_COMPACT_INPUT
        if (s_view.shop_focus_items) {
            uint8_t count =
                shop_tab_item_count((shop_tab_t)s_view.shop_tab);
            if (count > 0) {
                s_view.shop_index =
                    (uint8_t)((s_view.shop_index + 1u) % count);
            }
            audio_play(AUDIO_FX_CLICK);
            break;
        }
#endif
        s_view.shop_tab = (uint8_t)((s_view.shop_tab + 1u) %
                                    SHOP_TAB_COUNT);
        s_view.shop_index = 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_UP:
        {
            uint8_t count =
                shop_tab_item_count((shop_tab_t)s_view.shop_tab);
            s_view.shop_index = count == 0 ? 0 :
                s_view.shop_index == 0 ? count - 1
                                       : s_view.shop_index - 1;
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        {
            uint8_t count =
                shop_tab_item_count((shop_tab_t)s_view.shop_tab);
            if (count > 0) {
                s_view.shop_index = (uint8_t)((s_view.shop_index + 1u) %
                                              count);
            }
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
#if APP_COMPACT_INPUT
        if (!s_view.shop_focus_items) {
            s_view.shop_focus_items = true;
            s_view.shop_index = 0;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        }
#endif
        pet_shop_item_t item = shop_tab_item_at(
            (shop_tab_t)s_view.shop_tab, s_view.shop_index);
        pet_food_t food;
        pet_bedding_t bedding;
        pet_floor_decor_t floor_decor;
        pet_wall_decor_t wall_decor;
        bool food_item = pet_food_from_shop_item(item, &food);
        bool bedding_item = pet_bedding_from_shop_item(item, &bedding);
        bool floor_item =
            pet_floor_decor_from_shop_item(item, &floor_decor);
        bool wall_item =
            pet_wall_decor_from_shop_item(item, &wall_decor);
        pet_food_result_t food_result = PET_FOOD_RESULT_REFUSED;
        pet_shop_result_t item_result = PET_SHOP_OWNED;
        if (food_item) {
            food_result = pet_food_buy(&s_pet, &s_food, food);
        } else if (bedding_item) {
            item_result = pet_bedding_buy(&s_pet, &s_bedding, bedding);
        } else if (floor_item) {
            item_result =
                pet_floor_decor_buy(&s_pet, &s_floor_decor, floor_decor);
        } else if (wall_item) {
            item_result =
                pet_wall_decor_buy(&s_pet, &s_wall_decor, wall_decor);
        } else {
            item_result = pet_shop_buy(&s_pet, item);
        }
        bool success = food_item ? food_result == PET_FOOD_RESULT_OK
                                 : item_result == PET_SHOP_OK;
        if (success) {
            app_save_pet(false);
            app_show_toast(ui_shop_item_name(item), 1400);
            audio_play(AUDIO_FX_HAPPY);
        } else if ((food_item && food_result == PET_FOOD_RESULT_NOT_ENOUGH) ||
                   (!food_item && item_result == PET_SHOP_NOT_ENOUGH)) {
            app_show_toast(i18n_text(I18N_NOT_ENOUGH_COINS), 1500);
            audio_play(AUDIO_FX_CANCEL);
        } else if (food_item &&
                   food_result == PET_FOOD_RESULT_STOCK_FULL) {
            app_show_toast(i18n_text(I18N_FOOD_STOCK_FULL), 1200);
            audio_play(AUDIO_FX_CANCEL);
        } else if (!food_item && item_result == PET_SHOP_NO_NEED) {
            app_show_toast(i18n_text(I18N_FULL), 1200);
            audio_play(AUDIO_FX_CANCEL);
        } else {
            app_show_toast(i18n_text(I18N_OWNED), 1200);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
#if APP_COMPACT_INPUT
        if (s_view.shop_focus_items) {
            s_view.shop_focus_items = false;
            s_view.shop_index = 0;
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
#endif
        if (s_view.shop_return_home) {
            s_screen = APP_SCREEN_HOME;
        } else {
            open_system_menu(UI_MENU_SHOP);
        }
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_armory(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.weapon_index =
            s_view.weapon_index == 0 ? PET_WEAPON_COUNT - 2
                                     : s_view.weapon_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.weapon_index =
            (s_view.weapon_index + 1) % (PET_WEAPON_COUNT - 1);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        pet_weapon_t weapon = (pet_weapon_t)(s_view.weapon_index + 1);
#if APP_COMPACT_INPUT
        if (weapon_is_owned(&s_weapons, weapon) &&
            s_weapons.durability[weapon] == 0) {
            weapon_result_t repair =
                weapon_repair(&s_weapons, weapon, &s_pet.coins,
                              &s_pet.rpg.crystals);
            if (repair == WEAPON_RESULT_OK) {
                app_save_pet(false);
                app_show_toast(i18n_text(I18N_REPAIRED), 1600);
                audio_play(AUDIO_FX_HAPPY);
            } else if (repair == WEAPON_RESULT_NOT_ENOUGH ||
                       repair == WEAPON_RESULT_NO_MATERIAL) {
                app_show_toast(i18n_text(I18N_REPAIR_NEED), 1800);
                audio_play(AUDIO_FX_ALERT);
            } else {
                app_show_toast(i18n_text(I18N_NOT_DAMAGED), 1400);
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
#endif
        weapon_result_t result = weapon_is_owned(&s_weapons, weapon)
                                     ? weapon_equip(&s_weapons, weapon)
                                     : weapon_buy(&s_weapons, weapon, &s_pet.coins);
        if (result == WEAPON_RESULT_OK) {
            app_save_pet(false);
            app_show_toast(ui_weapon_name(weapon), 1500);
            audio_play(AUDIO_FX_HAPPY);
        } else if (result == WEAPON_RESULT_BROKEN) {
            app_show_toast(i18n_text(I18N_SPECIAL_BROKEN), 1800);
            audio_play(AUDIO_FX_ALERT);
        } else if (result == WEAPON_RESULT_NOT_ENOUGH) {
            app_show_toast(i18n_text(I18N_NOT_ENOUGH_COINS), 1500);
            audio_play(AUDIO_FX_CANCEL);
        } else {
            app_show_toast(i18n_text(I18N_LOCKED), 1500);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_SELECT: {
        pet_weapon_t weapon = (pet_weapon_t)(s_view.weapon_index + 1);
        weapon_result_t result =
            weapon_repair(&s_weapons, weapon, &s_pet.coins,
                          &s_pet.rpg.crystals);
        if (result == WEAPON_RESULT_OK) {
            app_save_pet(false);
            app_show_toast(i18n_text(I18N_REPAIRED), 1600);
            audio_play(AUDIO_FX_HAPPY);
        } else if (result == WEAPON_RESULT_NOT_ENOUGH ||
                   result == WEAPON_RESULT_NO_MATERIAL) {
            app_show_toast(i18n_text(I18N_REPAIR_NEED), 1800);
            audio_play(AUDIO_FX_ALERT);
        } else if (result == WEAPON_RESULT_NOT_DAMAGED) {
            app_show_toast(i18n_text(I18N_NOT_DAMAGED), 1400);
            audio_play(AUDIO_FX_CANCEL);
        } else {
            app_show_toast(i18n_text(I18N_SPECIAL_ONLY), 1500);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        if (s_view.armory_return_home) {
            s_screen = APP_SCREEN_HOME;
        } else {
            open_system_menu(UI_MENU_ARMORY);
        }
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void reset_empty_roster(void)
{
    /* Clear every per-pet sidecar store when the last pet is removed. */
    memset(&g_app.roster, 0, sizeof(g_app.roster));
    memset(&g_app.travels, 0, sizeof(g_app.travels));
    memset(&g_app.travel_reports, 0, sizeof(g_app.travel_reports));
    travel_daily_roster_default(&g_app.travel_daily);
    memset(&g_app.works, 0, sizeof(g_app.works));
    memset(&g_app.foods, 0, sizeof(g_app.foods));
    memset(&g_app.beddings, 0, sizeof(g_app.beddings));
    memset(&g_app.floor_decor, 0, sizeof(g_app.floor_decor));
    memset(&g_app.wall_decor, 0, sizeof(g_app.wall_decor));
    farm_state_default(&g_app.farm);
    pet_state_default(&g_app.roster.pets[0]);
    pet_profile_new(&g_app.roster.pets[0].profile, PET_PATH_BALANCED,
                    esp_random());
    weapon_state_default(&g_app.roster.weapons[0]);
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        travel_state_default(&g_app.travels.pets[i]);
        travel_report_state_default(&g_app.travel_reports.pets[i]);
        travel_daily_state_default(&g_app.travel_daily.pets[i]);
        work_state_default(&g_app.works.pets[i]);
        pet_food_state_default(&g_app.foods.pets[i]);
        pet_bedding_default(&g_app.beddings.pets[i]);
        pet_floor_decor_default(&g_app.floor_decor.pets[i]);
        pet_wall_decor_default(&g_app.wall_decor.pets[i]);
    }
    storage_delete_food_roster();
    storage_delete_bedding_roster();
    storage_delete_floor_decor_roster();
    storage_delete_wall_decor_roster();
    storage_delete_travel_daily_roster();
    app_reset_activity();
    s_has_saved_pet = false;
    s_can_cancel_generation = false;
    app_roster_reset();
}

static void delete_selected_pet(void)
{
    if (s_pet_count == 0 || s_view.roster_index >= s_pet_count) {
        return;
    }
    uint8_t index = s_view.roster_index;
    /* Keep main, travel, work, food and wardrobe rosters index-aligned. */
    for (uint8_t i = index; i + 1 < s_pet_count; ++i) {
        g_app.roster.pets[i] = g_app.roster.pets[i + 1];
        g_app.roster.weapons[i] = g_app.roster.weapons[i + 1];
        g_app.travels.pets[i] = g_app.travels.pets[i + 1];
        g_app.travel_daily.pets[i] = g_app.travel_daily.pets[i + 1];
        g_app.works.pets[i] = g_app.works.pets[i + 1];
        g_app.foods.pets[i] = g_app.foods.pets[i + 1];
        g_app.beddings.pets[i] = g_app.beddings.pets[i + 1];
        g_app.floor_decor.pets[i] = g_app.floor_decor.pets[i + 1];
        g_app.wall_decor.pets[i] = g_app.wall_decor.pets[i + 1];
    }
    --s_pet_count;
    memset(&g_app.roster.pets[s_pet_count], 0,
           sizeof(g_app.roster.pets[s_pet_count]));
    memset(&g_app.roster.weapons[s_pet_count], 0,
           sizeof(g_app.roster.weapons[s_pet_count]));
    memset(&g_app.travels.pets[s_pet_count], 0,
           sizeof(g_app.travels.pets[s_pet_count]));
    travel_daily_state_default(&g_app.travel_daily.pets[s_pet_count]);
    memset(&g_app.works.pets[s_pet_count], 0,
           sizeof(g_app.works.pets[s_pet_count]));
    memset(&g_app.foods.pets[s_pet_count], 0,
           sizeof(g_app.foods.pets[s_pet_count]));
    memset(&g_app.beddings.pets[s_pet_count], 0,
           sizeof(g_app.beddings.pets[s_pet_count]));
    memset(&g_app.floor_decor.pets[s_pet_count], 0,
           sizeof(g_app.floor_decor.pets[s_pet_count]));
    memset(&g_app.wall_decor.pets[s_pet_count], 0,
           sizeof(g_app.wall_decor.pets[s_pet_count]));

    if (s_pet_count == 0) {
        storage_delete_pet_roster();
        reset_empty_roster();
        s_screen = APP_SCREEN_EGG_SELECT;
        s_view.egg_index = PET_PATH_BALANCED;
    } else {
        if (s_pet_index > index) {
            --s_pet_index;
        } else if (s_pet_index >= s_pet_count) {
            s_pet_index = s_pet_count - 1;
        }
        if (s_view.roster_index >= s_pet_count) {
            s_view.roster_index = s_pet_count - 1;
        }
        s_has_saved_pet = true;
        app_roster_entry_removed(index);
        app_save_pet(false);
        s_screen = APP_SCREEN_PETS;
    }
    app_show_toast(i18n_text(I18N_DELETED), 1800);
}

static void handle_pets(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
        if (s_pet_count > 0) {
            s_view.roster_index = s_view.roster_index == 0
                                      ? s_pet_count - 1
                                      : s_view.roster_index - 1;
            audio_play(AUDIO_FX_CLICK);
        }
        break;
    case INPUT_KEY_DOWN:
        if (s_pet_count > 0) {
            s_view.roster_index = (s_view.roster_index + 1) % s_pet_count;
            audio_play(AUDIO_FX_CLICK);
        }
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (s_pet_count > 0) {
            s_pet_index = s_view.roster_index;
            app_roster_changed();
            app_save_pet(false);
            s_screen = APP_SCREEN_HOME;
            app_show_toast(i18n_text(I18N_PET_SWITCHED), 1500);
            s_view.home_speech_until_ms = app_now_ms() + 3600u;
            pet_audio_play(PET_VOICE_HELLO);
        }
        break;
    case INPUT_KEY_SELECT:
        if (s_pet_count > 0) {
            s_confirm_action = CONFIRM_DELETE_PET;
            s_view.confirm_index = 1;
            s_screen = APP_SCREEN_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        open_system_menu(UI_MENU_PETS);
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_confirm(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
        s_view.confirm_index = s_view.confirm_index == 0 ? 1 : 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (s_view.confirm_index != 0) {
            s_screen = s_confirm_action == CONFIRM_DELETE_PET
                           ? APP_SCREEN_PETS :
                       s_confirm_action == CONFIRM_CHANGE_CAREER
                           ? APP_SCREEN_CAREER : APP_SCREEN_SYSTEM_MENU;
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (s_confirm_action == CONFIRM_RESTORE_SD) {
            esp_err_t err = app_restore_sd_snapshot();
            s_restore_succeeded = err == ESP_OK;
            s_restore_restart_at_ms =
                err == ESP_OK ? app_now_ms() + RESTORE_RESTART_DELAY_MS : 0;
            s_toast_until_ms = 0;
            s_screen = APP_SCREEN_RESTORE_RESULT;
            audio_play(err == ESP_OK ? AUDIO_FX_HAPPY : AUDIO_FX_CANCEL);
        } else if (s_confirm_action == CONFIRM_DELETE_SAVE) {
            storage_delete_pet_roster();
            social_state_default(&s_social_state);
            reset_empty_roster();
            app_show_toast(i18n_text(I18N_DELETED), 1800);
            s_screen = APP_SCREEN_EGG_SELECT;
            s_view.egg_index = PET_PATH_BALANCED;
        } else if (s_confirm_action == CONFIRM_DELETE_PET) {
            delete_selected_pet();
        } else if (s_confirm_action == CONFIRM_CHANGE_CAREER) {
            pet_career_t selected =
                (pet_career_t)s_view.career_index;
            if (pet_career_assign(&s_pet, selected, true)) {
                s_work.career = (uint8_t)selected;
                s_work.auto_work = 0;
                work_dismiss_report(&s_work);
                app_save_pet(false);
                app_show_toast(ui_career_name(selected), 1600);
                s_screen = APP_SCREEN_CAREER;
            } else {
                s_screen = APP_SCREEN_CAREER;
            }
#if APP_COMPACT_INPUT
        } else if (s_confirm_action == CONFIRM_POWER_OFF) {
            app_software_power_off();
#endif
        } else {
            s_can_cancel_generation = s_has_saved_pet;
            s_view.egg_index = s_pet.path <= PET_PATH_BATTLE
                                   ? s_pet.path : PET_PATH_BALANCED;
            s_screen = APP_SCREEN_EGG_SELECT;
        }
        if (s_confirm_action != CONFIRM_RESTORE_SD &&
            s_screen != APP_SCREEN_SYSTEM_MENU) {
            audio_play(AUDIO_FX_CONFIRM);
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = s_confirm_action == CONFIRM_CHANGE_CAREER
                       ? APP_SCREEN_CAREER : APP_SCREEN_SYSTEM_MENU;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_restore_result(const input_event_t *event)
{
    if (s_restore_succeeded) {
        if (event->type == INPUT_EVENT_PRESS &&
            (event->key == INPUT_KEY_A ||
             event->key == INPUT_KEY_START)) {
            esp_restart();
        }
        return;
    }
    if (event->type == INPUT_EVENT_PRESS) {
        s_screen = APP_SCREEN_SYSTEM_MENU;
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_file_share(const input_event_t *event)
{
    if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
        file_server_stop();
        open_system_menu(UI_MENU_FILE_SHARE);
        audio_play(AUDIO_FX_CANCEL);
    }
}

static void handle_egg_select(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
        s_view.egg_index = s_view.egg_index == 0 ? 2 : s_view.egg_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        s_view.egg_index = (s_view.egg_index + 1) % 3;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (s_pet_count >= PET_ROSTER_MAX) {
            app_show_toast(i18n_text(I18N_ROSTER_FULL), 1600);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        s_pet_index = s_pet_count;
        pet_state_new(&s_pet, (pet_path_t)s_view.egg_index);
        weapon_state_default(&s_weapons);
        travel_state_default(&s_travel);
        travel_report_state_default(&s_travel_report);
        work_state_default(&s_work);
        pet_food_state_default(&s_food);
        pet_bedding_default(&s_bedding);
        pet_floor_decor_default(&s_floor_decor);
        pet_wall_decor_default(&s_wall_decor);
        s_travel.seed = esp_random();
        pet_profile_new(&s_pet.profile, (pet_path_t)s_view.egg_index,
                        esp_random());
        ++s_pet_count;
        s_has_saved_pet = true;
        s_can_cancel_generation = false;
        s_view.roster_index = s_pet_index;
        app_roster_entry_added(s_pet_index);
        app_save_pet(true);
        s_screen = APP_SCREEN_HOME;
        app_show_toast(i18n_text(I18N_HATCHED), 1800);
        audio_play(AUDIO_FX_HATCH);
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        if (s_can_cancel_generation) {
            s_screen = APP_SCREEN_HOME;
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    default:
        break;
    }
}

static void handle_world_event(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
        s_view.event_choice = s_view.event_choice == 0 ? 1 : 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (s_view.event_choice == 0) {
            app_accept_world_event();
        } else {
            app_reject_world_event();
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        app_reject_world_event();
        break;
    default:
        break;
    }
}

static void handle_event_result(const input_event_t *event)
{
    if (s_pending_event_accepted) {
        if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START) {
            app_start_pending_world_event_game();
            return;
        }
        if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            app_dismiss_event_result();
        }
        return;
    }
    if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_B ||
        event->key == INPUT_KEY_START || event->key == INPUT_KEY_MENU) {
        app_dismiss_event_result();
    }
}

static void open_travel_collection(void)
{
    s_view.travel_collection_tab = UI_TRAVEL_COLLECTION_PHOTO;
    s_view.travel_collection_index = 0;
    s_view.travel_collection_variant = 0;
    for (uint8_t i = 0; i < TRAVEL_DESTINATION_COUNT; ++i) {
        if ((s_travel.photo_variant_bits & (3u << (i * 2u))) != 0) {
            s_view.travel_collection_index = i;
            for (uint8_t variant = 0; variant < TRAVEL_VARIANT_COUNT;
                 ++variant) {
                if (travel_photo_variant_owned(&s_travel, i, variant)) {
                    s_view.travel_collection_variant = variant;
                    break;
                }
            }
            break;
        }
    }
    s_view.travel_collection_detail = 0;
    s_screen = APP_SCREEN_TRAVEL_COLLECTION;
    audio_play(AUDIO_FX_CONFIRM);
}

static void handle_travel(const input_event_t *event)
{
    if (event->key == INPUT_KEY_SELECT) {
        open_travel_collection();
        return;
    }
    if (s_travel.report_ready != TRAVEL_REPORT_NONE) {
        if (event->key == INPUT_KEY_A || event->key == INPUT_KEY_START ||
            event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            bool dismissed = app_dismiss_travel_report();
            s_screen = APP_SCREEN_TRAVEL;
            audio_play(dismissed ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
        }
        return;
    }
    if (s_travel.active) {
        if (event->key == INPUT_KEY_A &&
            travel_report_has_unread(&s_travel_report)) {
            app_open_travel_reports();
            return;
        }
#if TRAVEL_MANUAL_END_BUTTON_ENABLED
        if (event->key == INPUT_KEY_START) {
            bool ended = app_end_active_travel();
            s_screen = APP_SCREEN_HOME;
            app_show_toast(i18n_text(ended ? I18N_TRAVEL_ENDED
                                           : I18N_OPERATION_FAILED),
                           1600);
            audio_play(ended ? AUDIO_FX_CONFIRM : AUDIO_FX_CANCEL);
            return;
        }
#endif
        if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            s_screen = APP_SCREEN_HOME;
            audio_play(AUDIO_FX_CANCEL);
        }
        return;
    }

    switch (event->key) {
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (travel_report_has_unread(&s_travel_report)) {
            app_open_travel_reports();
        } else {
            app_show_toast(i18n_text(I18N_TRAVEL_REPORT_EMPTY), 1500);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_travel_collection(const input_event_t *event)
{
    if (s_view.travel_collection_detail) {
        if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT) {
            s_view.travel_collection_variant =
                event->key == INPUT_KEY_RIGHT
                    ? (uint8_t)((s_view.travel_collection_variant + 1u) %
                                TRAVEL_VARIANT_COUNT)
                    : (uint8_t)((s_view.travel_collection_variant +
                                 TRAVEL_VARIANT_COUNT - 1u) %
                                TRAVEL_VARIANT_COUNT);
            audio_play(AUDIO_FX_CLICK);
        } else if (event->key == INPUT_KEY_B ||
                   event->key == INPUT_KEY_MENU ||
                   event->key == INPUT_KEY_SELECT) {
            s_view.travel_collection_detail = 0;
            audio_play(AUDIO_FX_CANCEL);
        }
        return;
    }

    uint8_t index = s_view.travel_collection_index;
#if APP_COMPACT_INPUT
    if (event->key == INPUT_KEY_LEFT || event->key == INPUT_KEY_RIGHT) {
        if (event->key == INPUT_KEY_RIGHT &&
            index + 1u >= TRAVEL_DESTINATION_COUNT) {
            s_view.travel_collection_tab =
                s_view.travel_collection_tab == UI_TRAVEL_COLLECTION_PHOTO
                    ? UI_TRAVEL_COLLECTION_SOUVENIR
                    : UI_TRAVEL_COLLECTION_PHOTO;
            s_view.travel_collection_index = 0;
        } else if (event->key == INPUT_KEY_LEFT && index == 0) {
            s_view.travel_collection_tab =
                s_view.travel_collection_tab == UI_TRAVEL_COLLECTION_PHOTO
                    ? UI_TRAVEL_COLLECTION_SOUVENIR
                    : UI_TRAVEL_COLLECTION_PHOTO;
            s_view.travel_collection_index = TRAVEL_DESTINATION_COUNT - 1u;
        } else {
            s_view.travel_collection_index =
                event->key == INPUT_KEY_RIGHT ? index + 1u : index - 1u;
        }
        s_view.travel_collection_variant = 0;
        audio_play(AUDIO_FX_CLICK);
        return;
    }
#endif
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
        s_view.travel_collection_tab =
            s_view.travel_collection_tab == UI_TRAVEL_COLLECTION_PHOTO
                ? UI_TRAVEL_COLLECTION_SOUVENIR
                : UI_TRAVEL_COLLECTION_PHOTO;
        s_view.travel_collection_variant = 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_UP:
        s_view.travel_collection_index =
            index == 0 ? TRAVEL_DESTINATION_COUNT - 1 : index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.travel_collection_index =
            (uint8_t)((index + 1u) % TRAVEL_DESTINATION_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
        for (uint8_t variant = 0; variant < TRAVEL_VARIANT_COUNT; ++variant) {
            bool collected =
                s_view.travel_collection_tab == UI_TRAVEL_COLLECTION_PHOTO
                    ? travel_photo_variant_owned(&s_travel, index, variant)
                    : travel_souvenir_variant_owned(&s_travel, index, variant);
            if (collected) {
                s_view.travel_collection_variant = variant;
                break;
            }
        }
        if ((s_view.travel_collection_tab == UI_TRAVEL_COLLECTION_PHOTO
                 ? travel_photo_variant_owned(
                       &s_travel, index, s_view.travel_collection_variant)
                 : travel_souvenir_variant_owned(
                       &s_travel, index, s_view.travel_collection_variant))) {
            s_view.travel_collection_detail = 1;
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            app_show_toast(i18n_text(I18N_LOCKED), 1200);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    case INPUT_KEY_START:
        s_view.travel_shop_index = 0;
        s_screen = APP_SCREEN_TRAVEL_SHOP;
        audio_play(AUDIO_FX_CONFIRM);
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
    case INPUT_KEY_SELECT:
        s_screen = APP_SCREEN_TRAVEL;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_arcade(const input_event_t *event)
{
    uint8_t item_count = ui_arcade_supported_count();
    if (s_view.arcade_index >= item_count) {
        s_view.arcade_index = 0;
    }
    switch (event->key) {
#if APP_COMPACT_INPUT
    case INPUT_KEY_LEFT:
#else
    case INPUT_KEY_UP:
#endif
        s_view.arcade_index = s_view.arcade_index == 0 ? item_count - 1
                                                       : s_view.arcade_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
#if APP_COMPACT_INPUT
    case INPUT_KEY_RIGHT:
#else
    case INPUT_KEY_DOWN:
#endif
        s_view.arcade_index = (s_view.arcade_index + 1) % item_count;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        {
        ui_arcade_item_t item =
            ui_arcade_supported_at(s_view.arcade_index);
        if (item == UI_ARCADE_FARM) {
            if (ui_arcade_unlocked(&s_pet, UI_ARCADE_FARM)) {
                app_open_farm(true);
            } else {
                app_show_toast(i18n_text(I18N_FARM_LOCKED), 1600);
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
        if (item == UI_ARCADE_DIVINATION) {
            if (ui_arcade_unlocked(&s_pet, UI_ARCADE_DIVINATION)) {
                app_divination_open();
            } else {
                app_show_toast(i18n_text(I18N_GROW_MORE), 1600);
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
        game_kind_t kind = app_game_kind_for_arcade_item(item);
        if (kind != GAME_NONE) {
            app_start_game(kind);
        }
        break;
        }
    case INPUT_KEY_SELECT:
#if APP_GAME_TEST_UNLOCK
        app_start_world_boss_test();
#endif
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void app_dispatch_repeat_event(const input_event_t *event)
{
    switch (s_screen) {
    case APP_SCREEN_HOME:
        handle_home(event, false);
        break;
    case APP_SCREEN_FEED:
        app_care_handle_feed(event);
        break;
    case APP_SCREEN_CLEAN:
        app_care_handle_clean(event);
        break;
    case APP_SCREEN_INTERACTION:
        handle_interaction(event);
        break;
    case APP_SCREEN_STATUS:
        handle_status(event);
        break;
    case APP_SCREEN_PERSONALITY:
        handle_personality(event);
        break;
    case APP_SCREEN_CAREER:
        handle_career(event);
        break;
    case APP_SCREEN_WORK_CENTER:
        app_handle_work_center(event);
        break;
    case APP_SCREEN_CLINIC:
        handle_clinic(event);
        break;
    case APP_SCREEN_TRAVEL:
        handle_travel(event);
        break;
    case APP_SCREEN_TRAVEL_COLLECTION:
        handle_travel_collection(event);
        break;
    case APP_SCREEN_TRAVEL_SHOP:
        app_handle_travel_shop(event);
        break;
    case APP_SCREEN_TRAVEL_REPORTS:
        app_handle_travel_reports(event);
        break;
    case APP_SCREEN_SYSTEM_MENU:
        handle_system_menu(event);
        break;
    case APP_SCREEN_ARCADE:
        handle_arcade(event);
        break;
    case APP_SCREEN_GAME:
        if (s_game_kind == GAME_GOMOKU) {
            handle_game(event);
        }
        break;
    case APP_SCREEN_EGG_SELECT:
        handle_egg_select(event);
        break;
    case APP_SCREEN_SHOP:
        handle_shop(event);
        break;
    case APP_SCREEN_ARMORY:
        handle_armory(event);
        break;
    case APP_SCREEN_PETS:
        handle_pets(event);
        break;
    case APP_SCREEN_FARM:
        app_handle_farm(event);
        break;
    case APP_SCREEN_FILE_SHARE:
        handle_file_share(event);
        break;
    case APP_SCREEN_RESTORE_RESULT:
        handle_restore_result(event);
        break;
    case APP_SCREEN_DIARY:
        handle_diary(event);
        break;
    case APP_SCREEN_DIVINATION:
        app_divination_handle(event);
        break;
    default:
        break;
    }
}

static void handle_event(const input_event_t *event)
{
    app_note_activity();
    if (event->type == INPUT_EVENT_PRESS) {
        app_note_interaction();
    }
    if (s_file_share_connecting) {
        bool back = (event->type == INPUT_EVENT_PRESS &&
                     (event->key == INPUT_KEY_B ||
                      event->key == INPUT_KEY_MENU)) ||
                    (event->type == INPUT_EVENT_LONG_PRESS &&
                     event->source == INPUT_SOURCE_OK);
        if (back) {
            cancel_file_share_connect();
        }
        return;
    }
#if BOARD_COMPACT_INPUT
    if (event->type == INPUT_EVENT_EXTENDED_LONG_PRESS) {
        if (event->source == INPUT_SOURCE_OK &&
            s_screen == APP_SCREEN_GAME && !s_game_countdown_active) {
            open_compact_menu();
        }
        return;
    }
    if (g_app.compact_menu_active) {
        handle_compact_menu(event);
        return;
    }
    if (event->source == INPUT_SOURCE_CHORD) {
        return;
    }
    if (event->source == INPUT_SOURCE_OK &&
        event->type == INPUT_EVENT_LONG_PRESS) {
        if (s_screen == APP_SCREEN_HOME) {
            open_system_menu(UI_MENU_LANGUAGE);
            audio_play(AUDIO_FX_CONFIRM);
            return;
        }
        if (s_screen == APP_SCREEN_FARM) {
            input_event_t action = {
                .key = INPUT_KEY_B,
                .type = INPUT_EVENT_PRESS,
                .source = INPUT_SOURCE_OK,
            };
            app_handle_farm(&action);
            return;
        }
        if (s_screen == APP_SCREEN_GAME) {
            /* The extended hold opens the game menu without blocking charging. */
            return;
        }
        if (compact_menu_required()) {
            open_compact_menu();
            return;
        }
        input_event_t back = *event;
        back.key = INPUT_KEY_B;
        back.type = INPUT_EVENT_PRESS;
        back.source = INPUT_SOURCE_OK;
        handle_event(&back);
        return;
    }
    input_event_t compact = *event;
    switch (s_screen) {
    case APP_SCREEN_SYSTEM_MENU:
    case APP_SCREEN_PETS:
    case APP_SCREEN_STATUS:
    case APP_SCREEN_INTERACTION:
    case APP_SCREEN_CAREER:
    case APP_SCREEN_CLINIC:
    case APP_SCREEN_TRAVEL_SHOP:
    case APP_SCREEN_ARMORY:
        compact.key = compact_vertical_key(compact.key);
        break;
    default:
        break;
    }
    event = &compact;
#endif
    if (event->key == INPUT_KEY_OPTION &&
        event->type == INPUT_EVENT_PRESS &&
        s_screen != APP_SCREEN_RESTORE_RESULT) {
        s_settings.language = i18n_toggle_language();
        app_save_settings();
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    if (event->type == INPUT_EVENT_LONG_PRESS) {
        if (event->key == INPUT_KEY_MENU &&
            s_screen != APP_SCREEN_RESTORE_RESULT) {
            app_enter_deep_sleep();
            return;
        }
        if (event->key <= INPUT_KEY_RIGHT &&
            (s_screen == APP_SCREEN_SYSTEM_MENU ||
             s_screen == APP_SCREEN_PETS ||
             s_screen == APP_SCREEN_STATUS ||
             s_screen == APP_SCREEN_PERSONALITY ||
             s_screen == APP_SCREEN_CAREER ||
             s_screen == APP_SCREEN_WORK_CENTER ||
             s_screen == APP_SCREEN_CLINIC ||
             s_screen == APP_SCREEN_INTERACTION ||
             s_screen == APP_SCREEN_FEED ||
             s_screen == APP_SCREEN_CLEAN ||
             s_screen == APP_SCREEN_TRAVEL ||
             s_screen == APP_SCREEN_TRAVEL_COLLECTION ||
             s_screen == APP_SCREEN_TRAVEL_SHOP ||
             s_screen == APP_SCREEN_TRAVEL_REPORTS ||
             s_screen == APP_SCREEN_ARCADE ||
             s_screen == APP_SCREEN_SHOP ||
             s_screen == APP_SCREEN_ARMORY ||
             s_screen == APP_SCREEN_FARM ||
             s_screen == APP_SCREEN_EGG_SELECT ||
             s_screen == APP_SCREEN_DIVINATION ||
             (s_screen == APP_SCREEN_GAME &&
              s_game_kind == GAME_GOMOKU))) {
            app_dispatch_repeat_event(event);
            return;
        }
        if (s_screen == APP_SCREEN_HOME) {
            handle_home(event, true);
        }
        return;
    }
    if (event->type == INPUT_EVENT_REPEAT) {
        app_dispatch_repeat_event(event);
        return;
    }
    /*
     * MENU is the global settings key on ordinary pages. B remains the
     * page-specific back/exit key, while modal flows keep their own MENU
     * behavior so an accidental press cannot discard a pending decision.
     */
    if (event->key == INPUT_KEY_MENU &&
        s_screen != APP_SCREEN_SYSTEM_MENU &&
        s_screen != APP_SCREEN_CONFIRM &&
        s_screen != APP_SCREEN_EVENT &&
        s_screen != APP_SCREEN_EVENT_RESULT &&
        s_screen != APP_SCREEN_EGG_SELECT &&
        s_screen != APP_SCREEN_FILE_SHARE &&
        s_screen != APP_SCREEN_SOCIAL &&
        s_screen != APP_SCREEN_RESTORE_RESULT) {
        open_system_menu(UI_MENU_LANGUAGE);
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }

    switch (s_screen) {
    case APP_SCREEN_HOME:
        handle_home(event, false);
        break;
    case APP_SCREEN_FEED:
        app_care_handle_feed(event);
        break;
    case APP_SCREEN_CLEAN:
        app_care_handle_clean(event);
        break;
    case APP_SCREEN_INTERACTION:
        handle_interaction(event);
        break;
    case APP_SCREEN_STATUS:
        handle_status(event);
        break;
    case APP_SCREEN_PERSONALITY:
        handle_personality(event);
        break;
    case APP_SCREEN_CAREER:
        handle_career(event);
        break;
    case APP_SCREEN_WORK_CENTER:
        app_handle_work_center(event);
        break;
    case APP_SCREEN_CLINIC:
        handle_clinic(event);
        break;
    case APP_SCREEN_TRAVEL:
        handle_travel(event);
        break;
    case APP_SCREEN_TRAVEL_COLLECTION:
        handle_travel_collection(event);
        break;
    case APP_SCREEN_TRAVEL_SHOP:
        app_handle_travel_shop(event);
        break;
    case APP_SCREEN_TRAVEL_REPORTS:
        app_handle_travel_reports(event);
        break;
    case APP_SCREEN_SYSTEM_MENU:
        handle_system_menu(event);
        break;
    case APP_SCREEN_ARCADE:
        handle_arcade(event);
        break;
    case APP_SCREEN_GAME:
        handle_game(event);
        break;
    case APP_SCREEN_CONFIRM:
        handle_confirm(event);
        break;
    case APP_SCREEN_EGG_SELECT:
        handle_egg_select(event);
        break;
    case APP_SCREEN_EVENT:
        handle_world_event(event);
        break;
    case APP_SCREEN_EVENT_RESULT:
        handle_event_result(event);
        break;
    case APP_SCREEN_SHOP:
        handle_shop(event);
        break;
    case APP_SCREEN_ARMORY:
        handle_armory(event);
        break;
    case APP_SCREEN_PETS:
        handle_pets(event);
        break;
    case APP_SCREEN_FARM:
        app_handle_farm(event);
        break;
    case APP_SCREEN_FILE_SHARE:
        handle_file_share(event);
        break;
    case APP_SCREEN_SOCIAL:
        app_social_handle(event);
        break;
    case APP_SCREEN_RESTORE_RESULT:
        handle_restore_result(event);
        break;
    case APP_SCREEN_DIARY:
        handle_diary(event);
        break;
    case APP_SCREEN_DIVINATION:
        app_divination_handle(event);
        break;
    default:
        break;
    }
}

void app_handle_event(const input_event_t *event)
{
    handle_event(event);
}
