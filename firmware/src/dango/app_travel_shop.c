#include "app_internal.h"

#include "audio.h"
#include "travel_shop.h"

void app_handle_travel_shop(const input_event_t *event)
{
    switch (event->key) {
    case INPUT_KEY_UP:
        s_view.travel_shop_index =
            s_view.travel_shop_index == 0
                ? TRAVEL_SHOP_ITEM_COUNT - 1 : s_view.travel_shop_index - 1;
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_DOWN:
        s_view.travel_shop_index =
            (uint8_t)((s_view.travel_shop_index + 1u) %
                      TRAVEL_SHOP_ITEM_COUNT);
        audio_play(AUDIO_FX_CLICK);
        break;
    case INPUT_KEY_A:
    case INPUT_KEY_START: {
        travel_shop_item_t item =
            (travel_shop_item_t)s_view.travel_shop_index;
        bool was_owned = travel_shop_owned(&s_travel, item);
        travel_shop_result_t result =
            travel_shop_buy(&s_travel, &s_pet, item);
        if (result == TRAVEL_SHOP_OK) {
            app_save_pet(false);
            app_show_toast(i18n_text(was_owned ? I18N_IN_USE
                                               : I18N_OBTAINED), 1400);
            audio_play(AUDIO_FX_HAPPY);
        } else {
            app_show_toast(i18n_text(result == TRAVEL_SHOP_OWNED
                                         ? I18N_OWNED : I18N_NOT_ENOUGH),
                           1400);
            audio_play(AUDIO_FX_CANCEL);
        }
        break;
    }
    case INPUT_KEY_B:
    case INPUT_KEY_MENU:
    case INPUT_KEY_SELECT:
        s_screen = APP_SCREEN_TRAVEL_COLLECTION;
        audio_play(AUDIO_FX_CANCEL);
        break;
    default:
        break;
    }
}
