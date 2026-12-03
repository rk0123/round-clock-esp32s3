#include "app_motion.h"

#include "app_internal.h"
#include "audio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "pet_audio.h"

static const char *TAG = "motion-ui";

static const char *motion_result_text(pet_interaction_result_t result)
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

static bool home_motion_enabled(void)
{
    return s_screen == APP_SCREEN_HOME && s_pet_count > 0 &&
           s_pet.stage != PET_STAGE_EGG && !s_travel.active &&
           s_work.status == WORK_STATUS_IDLE &&
           !pet_is_hospitalized(&s_pet);
}

static void set_home_effect(ui_home_motion_effect_t effect, uint32_t duration_ms)
{
    s_view.home_motion_effect = (uint8_t)effect;
    s_view.home_motion_until_ms = app_now_ms() + duration_ms;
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

static void handle_pickup(void)
{
    if (!home_motion_enabled()) {
        return;
    }
    if (s_pet.asleep) {
        set_home_effect(UI_HOME_MOTION_PICKUP, 1000);
        app_show_toast(i18n_text(I18N_IMU_PICKUP_SLEEP), 1600);
        pet_audio_play(PET_VOICE_SLEEP);
        return;
    }
    set_home_effect(UI_HOME_MOTION_PICKUP, 1100);
    app_show_toast(i18n_text(I18N_IMU_PICKUP), 1600);
    pet_audio_play(PET_VOICE_HELLO);
}

static void handle_shake(void)
{
    if (!home_motion_enabled()) {
        return;
    }
    if (s_pet.asleep) {
        set_home_effect(UI_HOME_MOTION_SHAKE, 1000);
        app_show_toast(i18n_text(I18N_GOOD_NIGHT), 1400);
        pet_audio_play(PET_VOICE_SLEEP);
        return;
    }
    if (app_pet_grumpy_active()) {
        set_home_effect(UI_HOME_MOTION_SHAKE, 1300);
        uint8_t soothe_result = app_soothe_pet_grumpy();
        if (soothe_result == 1) {
            app_show_toast(i18n_text(I18N_SOOTHED), 1400);
            pet_audio_play(PET_VOICE_LOVE);
        } else {
            app_show_toast(random_grumpy_message(), 1400);
            pet_audio_play(PET_VOICE_GRUMPY);
        }
        if (soothe_result > 0) {
            app_record_care(PET_PROFILE_CARE_PET);
            app_save_pet(false);
        }
        return;
    }

    pet_interaction_result_t result =
        pet_interaction_apply(&s_pet, PET_INTERACTION_TOY,
                              &s_interaction_runtime,
                              app_now_ms());
    bool care_applied = result == PET_INTERACTION_OK;
    bool throttled = result == PET_INTERACTION_COOLDOWN ||
                     result == PET_INTERACTION_OVERSTIMULATED;
    bool show_action_feedback = care_applied || throttled;

    set_home_effect(UI_HOME_MOTION_SHAKE, 1300);
    app_show_toast(show_action_feedback
                       ? i18n_text(I18N_IMU_SHAKE)
                       : motion_result_text(result),
                   1600);
    pet_audio_play(PET_VOICE_INTERACT_TOY);
    if (care_applied) {
        app_record_care(PET_PROFILE_CARE_PET);
        app_save_pet(false);
    } else if (!throttled) {
        audio_play(AUDIO_FX_CANCEL);
    }
}

void app_handle_imu_event(imu_event_t event)
{
    ESP_LOGI(TAG,
             "event=%d screen=%d enabled=%d asleep=%d travel=%d work=%d "
             "hospital=%d",
             event, s_screen, home_motion_enabled(), s_pet.asleep,
             s_travel.active, s_work.status,
             pet_is_hospitalized(&s_pet));
    if (s_screen == APP_SCREEN_DIVINATION) {
        if (event == IMU_EVENT_SHAKE) {
            app_divination_motion_roll();
            return;
        }
    }
    if (event == IMU_EVENT_PICKUP) {
        handle_pickup();
    } else {
        handle_shake();
    }
}
