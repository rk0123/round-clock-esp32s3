#include "app_internal.h"

#include <string.h>
#include <time.h>

#include "audio.h"
#include "divination_ui.h"
#include "esp_log.h"
#include "esp_random.h"
#include "time_service.h"

static const char *TAG = "divination";
static app_screen_t s_return_screen = APP_SCREEN_HOME;

static bool animation_busy(uint32_t now_ms);

static bool divination_now(uint32_t *epoch, uint32_t *day_key)
{
    time_t current = 0;
    struct tm local_time;
    if (!time_service_get_epoch(&current) ||
        current < (time_t)1700000000 ||
        !time_service_get_local_tm(&local_time)) {
        return false;
    }
    *epoch = (uint32_t)current;
    *day_key = divination_day_key_from_tm(&local_time);
    return *day_key != 0;
}

static void refresh_day(divination_state_t *state)
{
    uint32_t epoch;
    uint32_t day_key;
    if (divination_now(&epoch, &day_key) &&
        divination_sync_day(state, epoch, day_key)) {
#if DIVINATION_UNLIMITED_MODE_ENABLED
        divination_state_t persistent;
        if (storage_load_divination(&persistent) != ESP_OK) {
            divination_state_default(&persistent);
            persistent.dice_day = state->dice_day;
            persistent.dice_epoch = state->dice_epoch;
            persistent.dice_free_used = state->dice_free_used;
            persistent.dice_count = state->dice_count;
            memcpy(persistent.dice_values, state->dice_values,
                   sizeof(persistent.dice_values));
            persistent.clock_high_water = state->dice_epoch;
        } else {
            persistent.dice_day = state->dice_day;
            persistent.dice_epoch = state->dice_epoch;
            persistent.dice_free_used = state->dice_free_used;
            persistent.dice_count = state->dice_count;
            memcpy(persistent.dice_values, state->dice_values,
                   sizeof(persistent.dice_values));
            if (state->dice_epoch > persistent.clock_high_water) {
                persistent.clock_high_water = state->dice_epoch;
            }
        }
        storage_save_divination(&persistent);
#else
        storage_save_divination(state);
#endif
    }
}

static void save_dice_state(void)
{
#if DIVINATION_UNLIMITED_MODE_ENABLED
    divination_state_t persistent;
    if (storage_load_divination(&persistent) != ESP_OK) {
        divination_state_default(&persistent);
        persistent.dice_day = g_app.divination.dice_day;
        persistent.dice_epoch = g_app.divination.dice_epoch;
        persistent.dice_free_used = g_app.divination.dice_free_used;
        persistent.dice_count = g_app.divination.dice_count;
        memcpy(persistent.dice_values, g_app.divination.dice_values,
               sizeof(persistent.dice_values));
        persistent.clock_high_water = g_app.divination.dice_epoch;
    } else {
        persistent.dice_day = g_app.divination.dice_day;
        persistent.dice_epoch = g_app.divination.dice_epoch;
        persistent.dice_free_used = g_app.divination.dice_free_used;
        persistent.dice_count = g_app.divination.dice_count;
        memcpy(persistent.dice_values, g_app.divination.dice_values,
               sizeof(persistent.dice_values));
        if (g_app.divination.dice_epoch >
            persistent.clock_high_water) {
            persistent.clock_high_water =
                g_app.divination.dice_epoch;
        }
    }
    storage_save_divination(&persistent);
#else
    storage_save_divination(&g_app.divination);
#endif
}

static void save_official_result(void)
{
#if !DIVINATION_UNLIMITED_MODE_ENABLED
    storage_save_divination(&g_app.divination);
#endif
}

static void show_time_error(void)
{
    app_show_toast(i18n_text(I18N_DIVINATION_NEED_TIME), 1800);
    audio_play(AUDIO_FX_CANCEL);
}

static void begin_draw(void)
{
    uint32_t epoch;
    uint32_t day_key;
    if (!divination_now(&epoch, &day_key)) {
        show_time_error();
        return;
    }
    if (!divination_draw_available(&g_app.divination, epoch, day_key)) {
        return;
    }
    uint32_t seed = divination_result_seed(
        s_profile.seed ^ esp_random(), epoch, day_key, 1);
    if (!divination_perform_draw_focused(
            &g_app.divination, seed,
            g_app.divination_session.draw_selected_focus,
            epoch, day_key)) {
        return;
    }
    save_official_result();
    g_app.divination_session.draw_result_visible = 1;
    g_app.divination_session.draw_result_page = DIVINATION_DRAW_PAGE_SIGN;
    g_app.divination_session.animation_kind = DIVINATION_ANIM_DRAW;
    g_app.divination_session.animation_reveal_played = 0;
    g_app.divination_session.animation_started_ms = app_now_ms();
    audio_play(AUDIO_FX_DIVINATION_SHAKE);
}

static void begin_hexagram_line(void)
{
    uint32_t epoch;
    uint32_t day_key;
    if (!divination_now(&epoch, &day_key)) {
        show_time_error();
        return;
    }
    if (!divination_hex_available(&g_app.divination, epoch, day_key) ||
        g_app.divination_session.hex_toss_count >= DIVINATION_HEX_LINES) {
        return;
    }
    uint8_t index = g_app.divination_session.hex_toss_count;
    g_app.divination_session.hex_values[index] =
        (uint8_t)(6u + esp_random() % 4u);
    ++g_app.divination_session.hex_toss_count;
    g_app.divination_session.animation_kind = DIVINATION_ANIM_HEX_LINE;
    g_app.divination_session.animation_reveal_played = 0;
    g_app.divination_session.animation_started_ms = app_now_ms();
    audio_play(AUDIO_FX_DIVINATION_COIN);

    if (g_app.divination_session.hex_toss_count ==
        DIVINATION_HEX_LINES) {
        divination_commit_hexagram(
            &g_app.divination, g_app.divination_session.hex_values,
            g_app.divination_session.hex_focus, epoch, day_key);
        save_official_result();
        g_app.divination_session.hex_result_visible = 1;
        g_app.divination_session.hex_result_page =
            DIVINATION_HEX_PAGE_CHART;
        uint8_t changing_line = divination_first_changing_line(
            g_app.divination_session.hex_values);
        g_app.divination_session.hex_selected_line =
            changing_line == UINT8_MAX ? 0 : changing_line;
        g_app.divination_session.hex_line_show_translation = 0;
        g_app.divination_session.hex_line_scroll = 0;
        g_app.divination_session.hex_reading_index = 0;
        g_app.divination_session.hex_reading_show_changed = 0;
        g_app.divination_session.hex_reading_show_translation = 0;
    }
}

static bool begin_dice_roll(void)
{
    uint32_t epoch;
    uint32_t day_key;
    if (!divination_now(&epoch, &day_key)) {
        show_time_error();
        return false;
    }
    refresh_day(&g_app.divination);
    if (!divination_dice_can_roll(&g_app.divination, epoch, day_key)) {
        show_time_error();
        return false;
    }
    bool paid =
        !divination_dice_reroll_pending(&g_app.divination, day_key) &&
        divination_dice_free_remaining(&g_app.divination, epoch, day_key) == 0;
    if (paid && s_pet.coins < DIVINATION_DICE_PAID_COST) {
        app_show_toast(i18n_text(I18N_DIVINATION_NO_COINS), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return false;
    }
    uint32_t seed = divination_result_seed(
        esp_random(), epoch, day_key,
        (uint8_t)(3u + g_app.divination.dice_count));
    bool charged = false;
    if (!divination_roll_dice(&g_app.divination, seed, epoch, day_key,
                              &charged)) {
        show_time_error();
        return false;
    }
    if (charged) {
        s_pet.coins =
            s_pet.coins >= DIVINATION_DICE_PAID_COST
                ? (uint16_t)(s_pet.coins - DIVINATION_DICE_PAID_COST)
                : 0;
        app_save_pet(true);
    }
    save_dice_state();
    g_app.divination_session.dice_result_visible = 1;
    g_app.divination_session.animation_kind = DIVINATION_ANIM_DICE;
    g_app.divination_session.animation_reveal_played = 0;
    g_app.divination_session.animation_started_ms = app_now_ms();
    audio_play(AUDIO_FX_DIVINATION_DICE);
    return true;
}

void app_divination_open(void)
{
    s_return_screen =
        s_screen == APP_SCREEN_ARCADE ? APP_SCREEN_ARCADE : APP_SCREEN_HOME;
    divination_session_reset(&g_app.divination_session);
    g_app.divination_session.page = DIVINATION_PAGE_MENU;
    g_app.divination_session.hex_focus = 0;
    refresh_day(&g_app.divination);
    s_screen = APP_SCREEN_DIVINATION;
    audio_play(AUDIO_FX_CONFIRM);
}

bool app_divination_motion_roll(void)
{
    if (s_screen != APP_SCREEN_DIVINATION) {
        ESP_LOGI(TAG, "motion roll ignored: screen=%d", s_screen);
        return false;
    }
    if (g_app.divination_session.page != DIVINATION_PAGE_DICE) {
        ESP_LOGI(TAG, "motion roll ignored: page=%d",
                 g_app.divination_session.page);
        return false;
    }
    if (animation_busy(app_now_ms())) {
        ESP_LOGI(TAG, "motion roll ignored: animation busy");
        app_show_toast(i18n_text(I18N_DIVINATION_DICE_ROLLING), 900);
        return false;
    }
    bool rolled = begin_dice_roll();
    ESP_LOGI(TAG, "motion roll %s", rolled ? "started" : "rejected");
    return rolled;
}

void app_divination_update(uint32_t now_ms)
{
    divination_session_t *session = &g_app.divination_session;
    if (session->animation_kind == DIVINATION_ANIM_NONE ||
        session->animation_reveal_played) {
        return;
    }
    uint32_t threshold =
        session->animation_kind == DIVINATION_ANIM_DRAW ? 760u :
        session->animation_kind == DIVINATION_ANIM_HEX_LINE ? 340u : 700u;
    if (now_ms - session->animation_started_ms >= threshold) {
        session->animation_reveal_played = 1;
        audio_play(AUDIO_FX_DIVINATION_REVEAL);
    }
}

static bool animation_busy(uint32_t now_ms)
{
    const divination_session_t *session = &g_app.divination_session;
    uint32_t duration =
        session->animation_kind == DIVINATION_ANIM_DRAW ? 840u :
        session->animation_kind == DIVINATION_ANIM_HEX_LINE ? 420u :
        session->animation_kind == DIVINATION_ANIM_DICE ? 780u : 0u;
    return session->animation_kind != DIVINATION_ANIM_NONE &&
           now_ms - session->animation_started_ms < duration;
}

static void handle_menu(const input_event_t *event)
{
    divination_session_t *session = &g_app.divination_session;
    switch (event->key) {
    case INPUT_KEY_UP:
    case INPUT_KEY_LEFT:
        session->menu_index =
            session->menu_index == 0 ? 2u : session->menu_index - 1u;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
    case INPUT_KEY_RIGHT:
        session->menu_index = (uint8_t)((session->menu_index + 1u) % 3u);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        session->page = (uint8_t)(DIVINATION_PAGE_DRAW +
                                  session->menu_index);
        session->animation_kind = DIVINATION_ANIM_NONE;
        session->hex_toss_count = 0;
        session->hex_focus = 0;
        session->draw_selected_focus = 0;
        session->draw_result_page = DIVINATION_DRAW_PAGE_SIGN;
        session->dice_result_visible = 0;
        uint32_t epoch;
        uint32_t day_key;
        bool has_time = divination_now(&epoch, &day_key);
        session->draw_result_visible =
            has_time && g_app.divination.draw_day == day_key;
        session->hex_result_visible =
            has_time && g_app.divination.hex_day == day_key;
        session->hex_result_page = DIVINATION_HEX_PAGE_CHART;
        if (session->hex_result_visible) {
            uint8_t changing_line = divination_first_changing_line(
                g_app.divination.hex_values);
            session->hex_selected_line =
                changing_line == UINT8_MAX ? 0 : changing_line;
            session->hex_line_show_translation = 0;
            session->hex_line_scroll = 0;
            session->hex_reading_index = 0;
            session->hex_reading_show_changed = 0;
            session->hex_reading_show_translation = 0;
        }
        audio_play(AUDIO_FX_CONFIRM);
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_screen = s_return_screen;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_page(const input_event_t *event, uint32_t now_ms)
{
    divination_session_t *session = &g_app.divination_session;
    bool hex_committed = false;
    if (session->page == DIVINATION_PAGE_HEXAGRAM &&
        session->hex_result_visible) {
        uint32_t epoch;
        uint32_t day_key;
        hex_committed =
            divination_now(&epoch, &day_key) &&
            g_app.divination.hex_day == day_key &&
            g_app.divination.hex_number > 0;
    }
    if (hex_committed) {
        switch (event->key) {
        case INPUT_KEY_B:
        case INPUT_KEY_MENU:
            if (session->hex_result_page == DIVINATION_HEX_PAGE_LINES &&
                session->hex_line_show_translation) {
                session->hex_line_show_translation = 0;
                session->hex_line_scroll = 0;
                audio_play(AUDIO_FX_CANCEL);
                return;
            }
            if (session->hex_result_page == DIVINATION_HEX_PAGE_READING &&
                session->hex_reading_show_translation) {
                session->hex_reading_show_translation = 0;
                audio_play(AUDIO_FX_CANCEL);
                return;
            }
            if (session->hex_result_page == DIVINATION_HEX_PAGE_CHART) {
                session->page = DIVINATION_PAGE_MENU;
                session->animation_kind = DIVINATION_ANIM_NONE;
            } else if (session->hex_result_page > 0) {
                --session->hex_result_page;
            }
            audio_play(AUDIO_FX_CANCEL);
            return;
        case INPUT_KEY_LEFT:
            session->hex_line_show_translation = 0;
            session->hex_line_scroll = 0;
            session->hex_reading_index = 0;
            session->hex_reading_show_translation = 0;
#if APP_COMPACT_INPUT
            if (session->hex_result_page == DIVINATION_HEX_PAGE_READING &&
                session->hex_reading_show_changed) {
                session->hex_reading_show_changed = 0;
                audio_play(AUDIO_FX_CLICK);
                return;
            }
#endif
            session->hex_result_page =
                session->hex_result_page == DIVINATION_HEX_PAGE_CHART
                    ? DIVINATION_HEX_PAGE_READING
                    : (uint8_t)(session->hex_result_page - 1u);
            session->hex_reading_show_changed = 0;
            audio_play(AUDIO_FX_CLICK);
            return;
        case INPUT_KEY_RIGHT:
        case INPUT_KEY_START:
            session->hex_line_show_translation = 0;
            session->hex_line_scroll = 0;
            session->hex_reading_index = 0;
            session->hex_reading_show_translation = 0;
#if APP_COMPACT_INPUT
            if (session->hex_result_page == DIVINATION_HEX_PAGE_READING &&
                !session->hex_reading_show_changed) {
                session->hex_reading_show_changed = 1;
                audio_play(AUDIO_FX_CLICK);
                return;
            }
#endif
            session->hex_result_page =
                (uint8_t)((session->hex_result_page + 1u) %
                          DIVINATION_HEX_PAGE_COUNT);
            session->hex_reading_show_changed = 0;
            audio_play(AUDIO_FX_CLICK);
            return;
        case INPUT_KEY_A:
            if (session->hex_result_page == DIVINATION_HEX_PAGE_LINES) {
                uint8_t line =
                    session->hex_selected_line < DIVINATION_HEX_LINES
                        ? session->hex_selected_line : 0;
                const char *translation =
                    divination_hexagram_line_translation(
                        g_app.divination.hex_number, line);
                uint8_t total_lines =
                    divination_ui_wrapped_line_count(translation, 214);
                if (!session->hex_line_show_translation) {
                    session->hex_line_show_translation = 1;
                    session->hex_line_scroll = 0;
                } else if (session->hex_line_scroll + 8u < total_lines) {
                    session->hex_line_scroll =
                        (uint8_t)(session->hex_line_scroll + 8u);
                } else {
                    session->hex_line_show_translation = 0;
                    session->hex_line_scroll = 0;
                }
            } else if (
                session->hex_result_page == DIVINATION_HEX_PAGE_READING) {
                session->hex_reading_show_translation =
                    session->hex_reading_show_translation ? 0 : 1;
            } else {
                session->hex_result_page =
                    (uint8_t)((session->hex_result_page + 1u) %
                              DIVINATION_HEX_PAGE_COUNT);
            }
            audio_play(AUDIO_FX_CLICK);
            return;
        case INPUT_KEY_UP:
            if (session->hex_result_page == DIVINATION_HEX_PAGE_LINES) {
                session->hex_selected_line =
                    session->hex_selected_line >= DIVINATION_HEX_LINES - 1u
                        ? 0
                        : (uint8_t)(session->hex_selected_line + 1u);
                session->hex_line_show_translation = 0;
                session->hex_line_scroll = 0;
                audio_play(AUDIO_FX_CLICK);
            } else if (
                session->hex_result_page == DIVINATION_HEX_PAGE_READING) {
                divination_reading_plan_t plan;
                divination_reading_plan(
                    g_app.divination.hex_values, &plan);
#if APP_COMPACT_INPUT
                uint8_t reference_count =
                    divination_reading_side_reference_count(
                        &plan, session->hex_reading_show_changed != 0);
                if (reference_count > 1) {
                    session->hex_reading_index =
                        (uint8_t)((session->hex_reading_index + 1u) %
                                  reference_count);
                    session->hex_reading_show_translation = 0;
                    audio_play(AUDIO_FX_CLICK);
                }
#else
                if (plan.reference_count > 0) {
                    session->hex_reading_index =
                        (uint8_t)((session->hex_reading_index + 1u) %
                                  plan.reference_count);
                    session->hex_reading_show_translation = 0;
                    audio_play(AUDIO_FX_CLICK);
                }
#endif
            }
            return;
        case INPUT_KEY_DOWN:
            if (session->hex_result_page == DIVINATION_HEX_PAGE_LINES) {
                session->hex_selected_line =
                    session->hex_selected_line == 0
                        ? DIVINATION_HEX_LINES - 1u
                        : (uint8_t)(session->hex_selected_line - 1u);
                session->hex_line_show_translation = 0;
                session->hex_line_scroll = 0;
                audio_play(AUDIO_FX_CLICK);
            } else if (
                session->hex_result_page == DIVINATION_HEX_PAGE_READING) {
                divination_reading_plan_t plan;
                divination_reading_plan(
                    g_app.divination.hex_values, &plan);
#if APP_COMPACT_INPUT
                uint8_t reference_count =
                    divination_reading_side_reference_count(
                        &plan, session->hex_reading_show_changed != 0);
                if (reference_count > 1) {
                    session->hex_reading_index =
                        session->hex_reading_index == 0
                            ? (uint8_t)(reference_count - 1u)
                            : (uint8_t)(session->hex_reading_index - 1u);
                    session->hex_reading_show_translation = 0;
                    audio_play(AUDIO_FX_CLICK);
                }
#else
                if (plan.reference_count > 0) {
                    session->hex_reading_index =
                        session->hex_reading_index == 0
                            ? (uint8_t)(plan.reference_count - 1u)
                            : (uint8_t)(session->hex_reading_index - 1u);
                    session->hex_reading_show_translation = 0;
                    audio_play(AUDIO_FX_CLICK);
                }
#endif
            }
            return;
#if DIVINATION_UNLIMITED_MODE_ENABLED
        case INPUT_KEY_SELECT:
            session->hex_toss_count = 0;
            session->hex_result_visible = 0;
            session->hex_result_page = DIVINATION_HEX_PAGE_CHART;
            session->hex_line_show_translation = 0;
            session->hex_line_scroll = 0;
            session->hex_reading_index = 0;
            session->hex_reading_show_changed = 0;
            session->hex_reading_show_translation = 0;
            session->animation_kind = DIVINATION_ANIM_NONE;
            audio_play(AUDIO_FX_CLICK);
            return;
#endif
        default:
            return;
        }
    }
    if (event->key == INPUT_KEY_B) {
        session->page = DIVINATION_PAGE_MENU;
        session->animation_kind = DIVINATION_ANIM_NONE;
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (animation_busy(now_ms)) {
        return;
    }
    if (session->page == DIVINATION_PAGE_DRAW) {
        uint32_t epoch;
        uint32_t day_key;
        bool has_time = divination_now(&epoch, &day_key);
        bool has_result =
            has_time && session->draw_result_visible &&
            g_app.divination.draw_day == day_key;
        if (has_result) {
            if (event->key == INPUT_KEY_LEFT ||
                event->key == INPUT_KEY_RIGHT) {
                session->draw_result_page =
                    (uint8_t)((session->draw_result_page + 1u) %
                              DIVINATION_DRAW_PAGE_COUNT);
                audio_play(AUDIO_FX_CLICK);
#if DIVINATION_UNLIMITED_MODE_ENABLED
            } else if (event->key == INPUT_KEY_A) {
                session->draw_result_visible = 0;
                session->draw_result_page = DIVINATION_DRAW_PAGE_SIGN;
                begin_draw();
#endif
            }
        } else if (
            event->key == INPUT_KEY_LEFT ||
            event->key == INPUT_KEY_RIGHT) {
            int8_t direction =
                event->key == INPUT_KEY_LEFT ? -1 : 1;
            int8_t focus =
                (int8_t)session->draw_selected_focus + direction;
            if (focus < 0) {
                focus = DIVINATION_FOCUS_COUNT - 1;
            } else if (focus >= DIVINATION_FOCUS_COUNT) {
                focus = 0;
            }
            session->draw_selected_focus = (uint8_t)focus;
            audio_play(AUDIO_FX_CLICK);
        } else if (event->key == INPUT_KEY_A) {
            begin_draw();
        }
    } else if (session->page == DIVINATION_PAGE_HEXAGRAM) {
        bool can_choose_focus =
            session->hex_toss_count == 0 ||
#if DIVINATION_UNLIMITED_MODE_ENABLED
            session->hex_result_visible;
#else
            false;
#endif
        if (can_choose_focus &&
            (event->key == INPUT_KEY_LEFT ||
             event->key == INPUT_KEY_RIGHT)) {
            session->hex_toss_count = 0;
            session->hex_result_visible = 0;
            int8_t direction = event->key == INPUT_KEY_LEFT ? -1 : 1;
            int8_t focus = (int8_t)session->hex_focus + direction;
            if (focus < 0) {
                focus = DIVINATION_FOCUS_COUNT - 1;
            } else if (focus >= DIVINATION_FOCUS_COUNT) {
                focus = 0;
            }
            session->hex_focus = (uint8_t)focus;
            audio_play(AUDIO_FX_CLICK);
        } else if (event->key == INPUT_KEY_A) {
#if DIVINATION_UNLIMITED_MODE_ENABLED
            if (session->hex_result_visible) {
                session->hex_toss_count = 0;
                session->hex_result_visible = 0;
            }
#endif
            begin_hexagram_line();
        }
    } else if (session->page == DIVINATION_PAGE_DICE &&
               event->key == INPUT_KEY_A) {
        (void)begin_dice_roll();
    }
}

void app_divination_handle(const input_event_t *event)
{
    if (event == NULL) {
        return;
    }
    uint32_t now_ms = app_now_ms();
    if (g_app.divination_session.page == DIVINATION_PAGE_MENU) {
        handle_menu(event);
    } else {
        handle_page(event, now_ms);
    }
}

void app_divination_render(void)
{
    uint32_t epoch = 0;
    uint32_t day_key = 0;
    divination_now(&epoch, &day_key);
    divination_ui_draw(&g_app.divination, &g_app.divination_session,
                       &s_pet, epoch, day_key, app_now_ms());
}

void app_divination_persist(void)
{
    divination_state_t persistent;
#if DIVINATION_UNLIMITED_MODE_ENABLED
    if (storage_load_divination(&persistent) != ESP_OK) {
        divination_state_default(&persistent);
    }
#else
    persistent = g_app.divination;
#endif
    storage_save_divination(&persistent);
}

void app_divination_copy_persistent(divination_state_t *state)
{
    if (state == NULL) {
        return;
    }
#if DIVINATION_UNLIMITED_MODE_ENABLED
    if (storage_load_divination(state) != ESP_OK) {
        divination_state_default(state);
    }
#else
    *state = g_app.divination;
#endif
}
