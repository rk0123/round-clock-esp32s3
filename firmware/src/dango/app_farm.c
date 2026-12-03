#include "app_internal.h"

#include <stdio.h>

#include "audio.h"
#include "farm_ai.h"
#include "farm_kitchen.h"
#include "farm_ui.h"

#define FARM_BROWSER_LOAD_MS 2200u

static uint32_t s_loading_started_ms;
static uint8_t s_selected_plot;
static uint8_t s_selected_crop = FARM_CROP_CLOVER;
static farm_crop_t s_ai_recommended_crop = FARM_CROP_NONE;
static uint8_t s_selected_fertilizer;
static uint8_t s_selected_recipe;
static uint8_t s_cook_quantity = 1;
static uint8_t s_remove_choice;
static uint8_t s_selected_action;
static farm_ui_mode_t s_mode;
static bool s_from_arcade;

static bool loading_complete(void)
{
    return s_loading_started_ms != 0 &&
           app_now_ms() - s_loading_started_ms >= FARM_BROWSER_LOAD_MS;
}

static const char *farm_result_text(farm_result_t result)
{
    switch (result) {
    case FARM_RESULT_OK:
        return i18n_text(I18N_SAVED);
    case FARM_RESULT_LOCKED:
        return i18n_text(I18N_FARM_LOCKED);
    case FARM_RESULT_NO_COINS:
        return i18n_text(I18N_FARM_NO_COINS);
    case FARM_RESULT_ALREADY_WATERED:
        return i18n_text(I18N_FARM_ALREADY_WATERED);
    case FARM_RESULT_ALREADY_FERTILIZED:
        return i18n_text(I18N_FARM_ALREADY_FERTILIZED);
    case FARM_RESULT_NEEDS_CARE:
        return i18n_text(I18N_FARM_NEEDS_CARE);
    case FARM_RESULT_NOT_READY:
        return i18n_text(I18N_FARM_GROWING);
    case FARM_RESULT_EMPTY:
        return i18n_text(I18N_FARM_EMPTY);
    case FARM_RESULT_NO_FERTILIZER:
        return i18n_text(I18N_FARM_NO_FERTILIZER);
    default:
        return i18n_text(I18N_REFUSED);
    }
}

static void leave_farm(void)
{
    app_save_pet(false);
    s_screen = s_from_arcade ? APP_SCREEN_ARCADE : APP_SCREEN_HOME;
    audio_play(AUDIO_FX_CANCEL);
}

static void select_first_unlocked_crop(void)
{
    s_ai_recommended_crop =
        farm_ai_recommend_crop(&s_farm, &s_food, s_pet.stage,
                               s_pet.coins, s_profile.favorite_food,
                               &s_activity);
    if (s_ai_recommended_crop != FARM_CROP_NONE) {
        s_selected_crop = (uint8_t)s_ai_recommended_crop;
        return;
    }
    uint8_t count = 0;
    const farm_crop_t *order = farm_crop_order(&count);
    for (uint8_t i = 0; i < count; ++i) {
        if (farm_crop_unlocked(order[i], s_pet.stage)) {
            s_selected_crop = order[i];
            return;
        }
    }
    s_selected_crop = FARM_CROP_CLOVER;
}

bool app_farm_available(const pet_state_t *pet)
{
    return pet != NULL && pet->stage >= PET_STAGE_BABY;
}

void app_open_farm(bool from_arcade)
{
    if (!app_farm_available(&s_pet)) {
        app_show_toast(i18n_text(I18N_FARM_LOCKED), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    s_from_arcade = from_arcade;
    s_loading_started_ms = app_now_ms();
    s_selected_plot = 0;
    s_selected_fertilizer = FARM_FERTILIZER_SPROUT;
    s_selected_action = 0;
    s_mode = FARM_UI_GRID;
    select_first_unlocked_crop();
    s_screen = APP_SCREEN_FARM;
    audio_play(AUDIO_FX_CONFIRM);
}

static void handle_farm_grid(const input_event_t *event)
{
    farm_plot_t *active_plot = &s_farm.plots[s_selected_plot];
    if (event->key == INPUT_KEY_START && active_plot->crop != FARM_CROP_NONE) {
        s_remove_choice = 1;
        s_mode = FARM_UI_REMOVE_CONFIRM;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
#if APP_COMPACT_INPUT
        s_selected_plot =
            event->key == INPUT_KEY_RIGHT
                ? (uint8_t)((s_selected_plot + 1u) % FARM_PLOT_COUNT)
                : (uint8_t)((s_selected_plot + FARM_PLOT_COUNT - 1u) %
                            FARM_PLOT_COUNT);
#else
        s_selected_plot ^= 1u;
#endif
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_UP:
        s_selected_plot = (uint8_t)((s_selected_plot + FARM_PLOT_COUNT - 2u) %
                                    FARM_PLOT_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_selected_plot =
            (uint8_t)((s_selected_plot + 2u) % FARM_PLOT_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        farm_plot_t *plot = &s_farm.plots[s_selected_plot];
        if (s_selected_plot >= farm_plot_limit(s_pet.stage) &&
            plot->crop == FARM_CROP_NONE) {
            app_show_toast(i18n_text(I18N_FARM_LOCKED), 1500);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        if (plot->flags & FARM_PLOT_FLAG_WEEDS) {
            farm_result_t result =
                farm_clear_weeds(&s_farm, s_selected_plot, &s_pet.coins);
            if (result == FARM_RESULT_OK) {
                char toast[48];
                snprintf(toast, sizeof(toast), "%s +%u", 
                         i18n_text(I18N_FARM_WEEDS_CLEARED),
                         FARM_WEED_REWARD_COINS);
                app_show_toast(toast, 1400);
                app_save_pet(false);
                audio_play(AUDIO_FX_CONFIRM);
            } else {
                app_show_toast(farm_result_text(result), 1400);
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
        if (plot->flags & FARM_PLOT_FLAG_PESTS) {
            farm_result_t result =
                farm_clear_pests(&s_farm, s_selected_plot, &s_pet.coins);
            if (result == FARM_RESULT_OK) {
                char toast[48];
                snprintf(toast, sizeof(toast), "%s +%u",
                         i18n_text(I18N_FARM_PESTS_CLEARED),
                         FARM_PEST_REWARD_COINS);
                app_show_toast(toast, 1400);
                app_save_pet(false);
                audio_play(AUDIO_FX_CONFIRM);
            } else {
                app_show_toast(farm_result_text(result), 1400);
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
        if (plot->crop == FARM_CROP_NONE) {
            s_mode = FARM_UI_CROP_SELECT;
            select_first_unlocked_crop();
            audio_play(AUDIO_FX_CONFIRM);
            break;
        }
        if (farm_plot_ready(plot)) {
            uint16_t harvest_coins = farm_plot_harvest_coins(plot);
            farm_result_t result =
                farm_harvest(&s_farm, s_selected_plot, s_pet.stage,
                             &s_pet.coins);
            char harvest_message[48];
            if (result == FARM_RESULT_OK) {
                snprintf(harvest_message, sizeof(harvest_message),
                         "%s +%u %s",
                         i18n_text(I18N_FARM_HARVESTED), harvest_coins,
                         i18n_text(I18N_COINS));
                app_show_toast(harvest_message, 1800);
            } else {
                app_show_toast(farm_result_text(result), 1800);
            }
            if (result == FARM_RESULT_OK) {
                app_save_pet(false);
                audio_play(AUDIO_FX_HAPPY);
            } else {
                audio_play(AUDIO_FX_CANCEL);
            }
            break;
        }
        farm_result_t result;
        const char *success_text;
        if ((plot->flags & FARM_PLOT_FLAG_WATERED) == 0) {
            result = farm_water(&s_farm, s_selected_plot, s_pet.stage,
                                &s_pet.coins);
            success_text = i18n_text(I18N_FARM_WATERED);
        } else if ((plot->flags & FARM_PLOT_FLAG_FERTILIZED) == 0) {
            s_mode = FARM_UI_FERTILIZER;
            s_selected_fertilizer = FARM_FERTILIZER_SPROUT;
            audio_play(AUDIO_FX_CONFIRM);
            break;
        } else {
            result = FARM_RESULT_NOT_READY;
            success_text = i18n_text(I18N_FARM_GROWING);
        }
        char toast[48];
        if (result == FARM_RESULT_OK &&
            (plot->flags & FARM_PLOT_FLAG_WATERED) != 0 &&
            (plot->flags & FARM_PLOT_FLAG_FERTILIZED) == 0) {
            snprintf(toast, sizeof(toast), "%s +%u", success_text,
                     FARM_WATER_REWARD_COINS);
            app_show_toast(toast, 1400);
        } else {
            app_show_toast(result == FARM_RESULT_OK
                               ? success_text : farm_result_text(result),
                           1400);
        }
        if (result == FARM_RESULT_OK) {
            app_save_pet(false);
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        leave_farm();
        break;
    case INPUT_KEY_SELECT:
        s_mode = FARM_UI_KITCHEN;
        s_selected_recipe = 0;
        audio_play(AUDIO_FX_CONFIRM);
        break;
    default:
        break;
    }
}

static void handle_remove_confirm(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
        s_remove_choice = s_remove_choice == 0 ? 1 : 0;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START:
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        if (s_remove_choice == 0) {
            farm_result_t result = farm_remove_crop(&s_farm, s_selected_plot);
            app_show_toast(result == FARM_RESULT_OK
                               ? i18n_text(I18N_FARM_REMOVED)
                               : farm_result_text(result),
                           1600);
            if (result == FARM_RESULT_OK) {
                app_save_pet(false);
                audio_play(AUDIO_FX_CONFIRM);
            } else {
                audio_play(AUDIO_FX_CANCEL);
            }
        } else {
            audio_play(AUDIO_FX_CANCEL);
        }
        s_mode = FARM_UI_GRID;
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_GRID;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_farm_fertilizer(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
    case INPUT_KEY_LEFT:
        s_selected_fertilizer =
            s_selected_fertilizer == 0
                ? FARM_FERTILIZER_COUNT - 1u : s_selected_fertilizer - 1u;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
    case INPUT_KEY_RIGHT:
        s_selected_fertilizer =
            (uint8_t)((s_selected_fertilizer + 1u) %
                      FARM_FERTILIZER_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        {
            bool purchased = false;
            if (s_farm.fertilizer_stock[s_selected_fertilizer] == 0) {
                farm_result_t result = farm_buy_fertilizer(
                    &s_farm, (farm_fertilizer_t)s_selected_fertilizer,
                    &s_pet.coins);
                if (result != FARM_RESULT_OK) {
                    app_show_toast(farm_result_text(result), 1500);
                    audio_play(AUDIO_FX_CANCEL);
                    break;
                }
                purchased = true;
            }
            farm_result_t result = farm_fertilize(
                &s_farm, s_selected_plot,
                (farm_fertilizer_t)s_selected_fertilizer);
            app_show_toast(result == FARM_RESULT_OK
                               ? i18n_text(purchased
                                               ? I18N_FARM_FERTILIZER_BOUGHT_AND_USED
                                               : I18N_FARM_FERTILIZED)
                               : farm_result_text(result),
                           1500);
            if (result == FARM_RESULT_OK) {
                app_save_pet(false);
                s_mode = FARM_UI_GRID;
                audio_play(AUDIO_FX_HAPPY);
            } else {
                audio_play(AUDIO_FX_CANCEL);
            }
        }
        break;
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_GRID;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_farm_crop_select(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_UP: {
        uint8_t count = 0;
        farm_crop_order(&count);
        uint8_t pos = farm_crop_position((farm_crop_t)s_selected_crop);
        pos = pos == 0 ? count - 1u : pos - 1u;
        s_selected_crop = (uint8_t)farm_crop_at(pos);
        audio_play(AUDIO_FX_CLICK);
        break;
    }
    case INPUT_KEY_RIGHT:
    case INPUT_KEY_DOWN: {
        uint8_t count = 0;
        farm_crop_order(&count);
        uint8_t pos = farm_crop_position((farm_crop_t)s_selected_crop);
        pos = (uint8_t)((pos + 1u) % count);
        s_selected_crop = (uint8_t)farm_crop_at(pos);
        audio_play(AUDIO_FX_CLICK);
        break;
    }
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        farm_result_t result =
            farm_plant(&s_farm, s_selected_plot,
                       (farm_crop_t)s_selected_crop, s_pet.stage,
                       &s_pet.coins);
        if (result == FARM_RESULT_OK) {
            app_show_toast(i18n_text(I18N_FARM_PLANTED), 1600);
            app_save_pet(false);
            s_mode = FARM_UI_GRID;
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            app_show_toast(farm_result_text(result), 1600);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_GRID;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static const char *cook_result_text(farm_cook_result_t result)
{
    switch (result) {
    case FARM_COOK_OK:
        return i18n_text(I18N_FARM_COOKED);
    case FARM_COOK_NO_INGREDIENTS:
        return i18n_text(I18N_FARM_NOT_ENOUGH_INGREDIENTS);
    case FARM_COOK_FOOD_FULL:
        return i18n_text(I18N_FARM_FOOD_FULL);
    default:
        return i18n_text(I18N_REFUSED);
    }
}

static uint8_t selected_recipe_max(void)
{
    return farm_recipe_max_crafts(&s_farm, &s_food, s_selected_recipe);
}

static void handle_farm_kitchen(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
    case INPUT_KEY_LEFT:
        s_selected_recipe =
            s_selected_recipe == 0
                ? FARM_RECIPE_COUNT - 1u : s_selected_recipe - 1u;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
    case INPUT_KEY_RIGHT:
        s_selected_recipe =
            (uint8_t)((s_selected_recipe + 1u) % FARM_RECIPE_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        uint8_t maximum = selected_recipe_max();
        if (maximum == 0) {
            farm_cook_result_t result =
                farm_recipe_available(&s_farm, s_selected_recipe)
                    ? FARM_COOK_FOOD_FULL : FARM_COOK_NO_INGREDIENTS;
            app_show_toast(cook_result_text(result), 1600);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        s_cook_quantity = 1;
        s_mode = FARM_UI_COOK_QUANTITY;
        audio_play(AUDIO_FX_CONFIRM);
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_GRID;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_cook_quantity(const input_event_t *event)
{
    uint8_t maximum = selected_recipe_max();
    if (maximum == 0) {
        s_mode = FARM_UI_KITCHEN;
        audio_play(AUDIO_FX_CANCEL);
        return;
    }
    if (s_cook_quantity == 0 || s_cook_quantity > maximum) {
        s_cook_quantity = maximum;
    }
    switch (event->key) {
    case INPUT_KEY_LEFT:
        if (s_cook_quantity > 1) {
            --s_cook_quantity;
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        if (s_cook_quantity < maximum) {
            ++s_cook_quantity;
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_UP:
        s_cook_quantity =
            s_cook_quantity > maximum - 5u
                ? maximum : (uint8_t)(s_cook_quantity + 5u);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_cook_quantity =
            s_cook_quantity > 5u
                ? (uint8_t)(s_cook_quantity - 5u) : 1u;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        farm_cook_result_t result =
            farm_recipe_cook(&s_farm, &s_food, s_selected_recipe,
                             s_cook_quantity);
        if (result == FARM_COOK_OK) {
            char toast[48];
            snprintf(toast, sizeof(toast), "%s x%u",
                     i18n_text(I18N_FARM_COOKED), s_cook_quantity);
            app_show_toast(toast, 1600);
            app_save_pet(false);
            s_mode = FARM_UI_KITCHEN;
            audio_play(AUDIO_FX_HAPPY);
        } else {
            app_show_toast(cook_result_text(result), 1600);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_KITCHEN;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

static void handle_farm_action_menu(const input_event_t *event)
{
    enum { FARM_ACTION_COUNT = 4 };
    switch (event->key) {
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT:
        s_selected_action =
            event->key == INPUT_KEY_RIGHT
                ? (uint8_t)((s_selected_action + 1u) % FARM_ACTION_COUNT)
                : (uint8_t)((s_selected_action + FARM_ACTION_COUNT - 1u) %
                            FARM_ACTION_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        if (event->type == INPUT_EVENT_REPEAT) {
            break;
        }
        farm_plot_t *plot = &s_farm.plots[s_selected_plot];
        s_mode = FARM_UI_GRID;
        if (s_selected_action == 0) {
            if (plot->crop == FARM_CROP_NONE) {
                app_show_toast(i18n_text(I18N_FARM_EMPTY), 1400);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            if (plot->flags & FARM_PLOT_FLAG_FERTILIZED) {
                app_show_toast(i18n_text(I18N_FARM_ALREADY_FERTILIZED), 1400);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            if (plot->flags & (FARM_PLOT_FLAG_WEEDS | FARM_PLOT_FLAG_PESTS)) {
                app_show_toast(i18n_text(I18N_FARM_NEEDS_CARE), 1400);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            s_selected_fertilizer = FARM_FERTILIZER_SPROUT;
            s_mode = FARM_UI_FERTILIZER;
            audio_play(AUDIO_FX_CONFIRM);
        } else if (s_selected_action == 1) {
            if (plot->crop == FARM_CROP_NONE) {
                app_show_toast(i18n_text(I18N_FARM_EMPTY), 1400);
                audio_play(AUDIO_FX_CANCEL);
                break;
            }
            s_remove_choice = 1;
            s_mode = FARM_UI_REMOVE_CONFIRM;
            audio_play(AUDIO_FX_CONFIRM);
        } else if (s_selected_action == 2) {
            s_selected_recipe = 0;
            s_mode = FARM_UI_KITCHEN;
            audio_play(AUDIO_FX_CONFIRM);
        } else {
            leave_farm();
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_mode = FARM_UI_GRID;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

void app_handle_farm(const input_event_t *event)
{
    if (event == NULL) {
        return;
    }
    if (!loading_complete()) {
        if (event->key == INPUT_KEY_B || event->key == INPUT_KEY_MENU) {
            leave_farm();
        }
        return;
    }
#if APP_COMPACT_INPUT
    if (event->source == INPUT_SOURCE_OK &&
        event->key == INPUT_KEY_B &&
        s_mode == FARM_UI_GRID) {
        s_selected_action = 0;
        s_mode = FARM_UI_ACTION_MENU;
        audio_play(AUDIO_FX_CONFIRM);
        return;
    }
#endif
    if (s_mode == FARM_UI_CROP_SELECT) {
        handle_farm_crop_select(event);
    } else if (s_mode == FARM_UI_FERTILIZER) {
        handle_farm_fertilizer(event);
    } else if (s_mode == FARM_UI_KITCHEN) {
        handle_farm_kitchen(event);
    } else if (s_mode == FARM_UI_COOK_QUANTITY) {
        handle_cook_quantity(event);
    } else if (s_mode == FARM_UI_REMOVE_CONFIRM) {
        handle_remove_confirm(event);
    } else if (s_mode == FARM_UI_ACTION_MENU) {
        handle_farm_action_menu(event);
    } else {
        handle_farm_grid(event);
    }
}

void app_farm_render(void)
{
    uint32_t elapsed = s_loading_started_ms == 0
                           ? 0 : app_now_ms() - s_loading_started_ms;
    farm_ui_view_t view = {
        .farm = &s_farm,
        .stage = s_pet.stage,
        .coins = s_pet.coins,
        .now_ms = app_now_ms(),
        .loading_elapsed_ms = elapsed,
        .loading_duration_ms = FARM_BROWSER_LOAD_MS,
        .ai_target_minutes =
            (uint16_t)(player_activity_recommended_crop_seconds(
                           &s_activity) / 60u),
        .selected_plot = s_selected_plot,
        .selected_crop = s_selected_crop,
        .recommended_crop = (uint8_t)s_ai_recommended_crop,
        .selected_fertilizer = s_selected_fertilizer,
        .selected_recipe = s_selected_recipe,
        .cook_quantity = s_cook_quantity,
        .remove_choice = s_remove_choice,
        .selected_action = s_selected_action,
        .food = &s_food,
        .mode = s_mode,
    };
    farm_ui_draw(&view);
}
