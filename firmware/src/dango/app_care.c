#include "app_care.h"

#include <stddef.h>

#include "app_internal.h"
#include "audio.h"
#include "career.h"
#include "food.h"
#include "i18n.h"
#include "pet_audio.h"

#define FEED_ANIMATION_MS   2200u
#define CLEAN_ANIMATION_MS  2400u

/* Feeding and bathing use the same non-blocking animation timer state machine. */
static bool care_ready(uint32_t ready_ms)
{
    uint32_t current = app_now_ms();
    if ((int32_t)(ready_ms - current) <= 0) {
        return true;
    }
    app_show_toast(i18n_text(I18N_COOLDOWN), 1100);
    audio_play(AUDIO_FX_CANCEL);
    return false;
}

static bool care_blocked(i18n_key_t asleep_message)
{
    if (pet_is_hospitalized(&s_pet)) {
        app_show_toast(i18n_text(I18N_HOSPITAL), 1600);
        audio_play(AUDIO_FX_ALERT);
        return true;
    }
    if (s_pet.asleep) {
        app_show_toast(i18n_text(asleep_message), 1600);
        audio_play(AUDIO_FX_CANCEL);
        return true;
    }
    if (s_pet.stage == PET_STAGE_EGG) {
        app_show_toast(i18n_text(I18N_REFUSED), 1400);
        audio_play(AUDIO_FX_CANCEL);
        return true;
    }
    if (s_travel.active) {
        app_show_toast(i18n_text(I18N_TRAVELING), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return true;
    }
    if (s_work.status == WORK_STATUS_WORKING) {
        app_show_toast(i18n_text(I18N_WORKING), 1500);
        audio_play(AUDIO_FX_CANCEL);
        return true;
    }
    return false;
}

static const char *food_result_text(pet_food_result_t result)
{
    switch (result) {
    case PET_FOOD_RESULT_NO_STOCK:
        return i18n_text(I18N_NO_FOOD_STOCK);
    case PET_FOOD_RESULT_FULL:
        return i18n_text(I18N_FULL);
    case PET_FOOD_RESULT_ASLEEP:
        return i18n_text(I18N_GOOD_NIGHT);
    case PET_FOOD_RESULT_HOSPITALIZED:
        return i18n_text(I18N_HOSPITAL);
    case PET_FOOD_RESULT_STOCK_FULL:
        return i18n_text(I18N_FOOD_STOCK_FULL);
    case PET_FOOD_RESULT_NOT_ENOUGH:
        return i18n_text(I18N_NOT_ENOUGH_COINS);
    default:
        return i18n_text(I18N_REFUSED);
    }
}

static uint8_t food_position(pet_food_category_t category, pet_food_t food,
                             pet_food_t preferred)
{
    uint8_t count = pet_food_category_count(category);
    for (uint8_t i = 0; i < count; ++i) {
        if (pet_food_category_item_sorted(&s_food, category, i,
                                          preferred) == food) {
            return i;
        }
    }
    return 0;
}

bool app_care_open_feed(void)
{
    if (care_blocked(I18N_WAKE_TO_FEED) ||
        !care_ready(s_feed_ready_ms)) {
        return false;
    }
    pet_food_t desired = pet_food_desired(&s_pet);
    s_view.feed_category = (uint8_t)pet_food_category(desired);
    s_view.food_index =
        pet_food_stock(&s_food, desired) > 0
            ? (uint8_t)desired
            : (uint8_t)pet_food_category_item_sorted(
                  &s_food, (pet_food_category_t)s_view.feed_category, 0,
                  desired);
    s_view.feed_focus_items = false;
    s_view.food_last_preferred = 0;
    s_view.care_anim_until = 0;
    s_screen = APP_SCREEN_FEED;
    audio_play(AUDIO_FX_CONFIRM);
    return true;
}

bool app_care_open_clean(void)
{
    if (care_blocked(I18N_WAKE_TO_CLEAN) ||
        !care_ready(s_clean_ready_ms)) {
        return false;
    }
    s_view.care_anim_until = 0;
    s_view.clean_poop_count = 0;
    s_view.clean_start_dirt_percent = 0;
    s_screen = APP_SCREEN_CLEAN;
    audio_play(AUDIO_FX_CONFIRM);
    return true;
}

void app_care_handle_feed(const input_event_t *event)
{
    if ((int32_t)(s_view.care_anim_until - app_now_ms()) > 0) {
        return;
    }
    switch (event->key) {
#if APP_COMPACT_INPUT
    case INPUT_KEY_LEFT:
    case INPUT_KEY_RIGHT: {
        pet_food_category_t category =
            (pet_food_category_t)s_view.feed_category;
        uint8_t count = pet_food_category_count(category);
        uint8_t position = food_position(
            category, (pet_food_t)s_view.food_index,
            pet_food_desired(&s_pet));
        if (!s_view.feed_focus_items) {
            s_view.feed_category =
                event->key == INPUT_KEY_RIGHT
                    ? (uint8_t)((category + 1u) %
                                PET_FOOD_CATEGORY_COUNT)
                    : (uint8_t)(category == 0
                                    ? PET_FOOD_CATEGORY_COUNT - 1
                                    : category - 1u);
            position = 0;
        } else {
            position = event->key == INPUT_KEY_RIGHT
                           ? (uint8_t)((position + 1u) % count)
                           : (uint8_t)(position == 0
                                           ? count - 1u : position - 1u);
        }
        s_view.food_index = (uint8_t)pet_food_category_item_sorted(
            &s_food, (pet_food_category_t)s_view.feed_category, position,
            pet_food_desired(&s_pet));
        audio_play(AUDIO_FX_CLICK);
        break;
    }
#endif
#if !APP_COMPACT_INPUT
    case INPUT_KEY_UP:
        {
            pet_food_category_t category =
                (pet_food_category_t)s_view.feed_category;
            uint8_t count = pet_food_category_count(category);
            uint8_t position = food_position(
                category, (pet_food_t)s_view.food_index,
                pet_food_desired(&s_pet));
            position = position == 0 ? count - 1 : position - 1;
            s_view.food_index =
                (uint8_t)pet_food_category_item_sorted(
                    &s_food, category, position, pet_food_desired(&s_pet));
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        {
            pet_food_category_t category =
                (pet_food_category_t)s_view.feed_category;
            uint8_t count = pet_food_category_count(category);
            uint8_t position = food_position(
                category, (pet_food_t)s_view.food_index,
                pet_food_desired(&s_pet));
            position = (uint8_t)((position + 1u) % count);
            s_view.food_index =
                (uint8_t)pet_food_category_item_sorted(
                    &s_food, category, position, pet_food_desired(&s_pet));
        }
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_LEFT:
        s_view.feed_category =
            s_view.feed_category == 0 ? PET_FOOD_CATEGORY_COUNT - 1
                                      : s_view.feed_category - 1;
        s_view.food_index = (uint8_t)pet_food_category_item_sorted(
            &s_food, (pet_food_category_t)s_view.feed_category, 0,
            pet_food_desired(&s_pet));
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_RIGHT:
        s_view.feed_category =
            (uint8_t)((s_view.feed_category + 1u) %
                      PET_FOOD_CATEGORY_COUNT);
        s_view.food_index = (uint8_t)pet_food_category_item_sorted(
            &s_food, (pet_food_category_t)s_view.feed_category, 0,
            pet_food_desired(&s_pet));
        audio_play(AUDIO_FX_CLICK);
        break;
#endif
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
#if APP_COMPACT_INPUT
        if (!s_view.feed_focus_items) {
            s_view.feed_focus_items = true;
            s_view.food_index = (uint8_t)pet_food_category_item_sorted(
                &s_food, (pet_food_category_t)s_view.feed_category, 0,
                pet_food_desired(&s_pet));
            audio_play(AUDIO_FX_CONFIRM);
            break;
        }
#endif
        bool preferred = false;
        pet_food_result_t result =
            pet_food_feed(&s_pet, &s_food, (pet_food_t)s_view.food_index,
                          &preferred);
        if (result != PET_FOOD_RESULT_OK) {
            app_show_toast(food_result_text(result), 1500);
            audio_play(result == PET_FOOD_RESULT_NO_STOCK
                           ? AUDIO_FX_ALERT : AUDIO_FX_CANCEL);
            break;
        }
        app_record_food(preferred);
        if (pet_career_get(&s_pet) == PET_CAREER_CHEF) {
            app_add_career_mastery(s_pet_index, 1);
        }
        uint32_t care_discount =
            (uint32_t)(pet_profile_care_level(&s_profile) - 1u) * 500u;
        s_feed_ready_ms =
            app_now_ms() + (5000u > care_discount
                                ? 5000u - care_discount : 1000u);
        s_view.food_last_preferred = preferred ? 1u : 0u;
        s_view.care_anim_until = app_now_ms() + FEED_ANIMATION_MS;
        app_save_pet(false);
        pet_audio_play(PET_VOICE_EAT);
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
#if APP_COMPACT_INPUT
        if (s_view.feed_focus_items) {
            s_view.feed_focus_items = false;
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
#endif
        s_view.care_anim_until = 0;
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

void app_care_handle_clean(const input_event_t *event)
{
    if ((int32_t)(s_view.care_anim_until - app_now_ms()) > 0) {
        return;
    }
    switch (event->key) {
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        uint8_t poop_count =
            s_pet.poops > 3 ? 3 : (uint8_t)s_pet.poops;
        uint8_t dirt_percent = pet_dirt_percent(s_pet.hygiene);
        pet_action_result_t result = pet_clean(&s_pet);
        if (result != PET_ACTION_OK) {
            app_show_toast(
                result == PET_ACTION_ALREADY_CLEAN
                    ? i18n_text(I18N_ALREADY_CLEAN)
                    : result == PET_ACTION_ASLEEP
                          ? i18n_text(I18N_GOOD_NIGHT)
                          : i18n_text(I18N_REFUSED),
                1500);
            audio_play(AUDIO_FX_CANCEL);
            break;
        }
        app_record_care(PET_PROFILE_CARE_CLEAN);
        uint32_t care_discount =
            (uint32_t)(pet_profile_care_level(&s_profile) - 1u) * 500u;
        s_clean_ready_ms =
            app_now_ms() + (10000u > care_discount
                                ? 10000u - care_discount : 1000u);
        s_view.clean_poop_count = poop_count;
        s_view.clean_start_dirt_percent = dirt_percent;
        s_view.care_anim_until = app_now_ms() + CLEAN_ANIMATION_MS;
        app_save_pet(false);
        pet_audio_play(PET_VOICE_CLEAN);
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
        s_view.care_anim_until = 0;
        s_view.clean_poop_count = 0;
        s_view.clean_start_dirt_percent = 0;
        s_screen = APP_SCREEN_HOME;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}

void app_care_update_animation(void)
{
    if ((s_screen != APP_SCREEN_FEED && s_screen != APP_SCREEN_CLEAN) ||
        s_view.care_anim_until == 0 ||
        (int32_t)(s_view.care_anim_until - app_now_ms()) > 0) {
        return;
    }
    bool cleaning = s_screen == APP_SCREEN_CLEAN;
    bool poop_cleaned = cleaning && s_view.clean_poop_count > 0;
    bool preferred = s_view.food_last_preferred != 0;
    s_view.care_anim_until = 0;
    s_view.clean_poop_count = 0;
    s_view.clean_start_dirt_percent = 0;
    s_screen = APP_SCREEN_HOME;
    pet_audio_play(cleaning ? PET_VOICE_HAPPY :
                   preferred ? PET_VOICE_LOVE : PET_VOICE_HELLO);
    app_show_toast(
        poop_cleaned ? i18n_text(I18N_CLEAN_POOP_MSG)
                 : cleaning ? i18n_text(I18N_CLEAN_MSG)
                 : preferred ? i18n_text(I18N_FOOD_FAVORITE_MSG)
                             : i18n_text(I18N_FOOD_NOT_FAVORITE_MSG),
        1800);
}
