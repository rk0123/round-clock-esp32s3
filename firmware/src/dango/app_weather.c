#include "app_weather.h"

#include <stdio.h>

#include "app_internal.h"
#include "i18n.h"
#include "time_service.h"

static weather_pet_effect_t s_effect;

static void refresh_effect(void)
{
    weather_state_effect(&g_app.weather, &s_effect);
}

void app_weather_init(void)
{
    weather_state_init(&g_app.weather);
    app_weather_refresh(false);
}

void app_weather_refresh(bool announce)
{
    struct tm local_time;
    bool changed;
    if (time_service_get_local_tm(&local_time)) {
        changed = weather_state_update(&g_app.weather, &local_time);
    } else {
        changed = weather_state_update_offline(&g_app.weather, app_now_ms());
    }
    if (!changed) {
        return;
    }
    refresh_effect();
    if (announce && s_screen != APP_SCREEN_GAME &&
        s_screen != APP_SCREEN_EVENT && s_screen != APP_SCREEN_EVENT_RESULT) {
        char message[48];
        snprintf(message, sizeof(message), "%s %s %dC",
                 i18n_text(I18N_WEATHER_CHANGED),
                 i18n_text(i18n_weather_name(g_app.weather.condition)),
                 g_app.weather.temperature_c);
        app_show_toast(message, 1800);
    }
}

const weather_state_t *app_weather_current(void)
{
    return &g_app.weather;
}

const weather_pet_effect_t *app_weather_pet_effect(void)
{
    if (!g_app.weather.valid) {
        refresh_effect();
    }
    return &s_effect;
}

bool app_weather_blocks_travel(void)
{
    return weather_blocks_travel(&g_app.weather);
}

void app_weather_adjust_travel_reward(pet_game_reward_t *reward)
{
    if (reward == NULL || !g_app.weather.valid) {
        return;
    }

    switch (g_app.weather.condition) {
    case WEATHER_CLEAR:
        reward->happiness += 10;
        reward->coins += 3;
        break;
    case WEATHER_CLOUDY:
        reward->happiness += 5;
        break;
    case WEATHER_RAIN:
        reward->coins += 8;
        reward->happiness -= 12;
        break;
    case WEATHER_STORM:
        reward->coins += 15;
        reward->strength += 8;
        reward->happiness -= 28;
        reward->health -= 8;
        break;
    case WEATHER_SNOW:
        reward->strength += 10;
        reward->energy -= 15;
        reward->happiness += 4;
        break;
    default:
        break;
    }

    if (g_app.weather.season == WEATHER_SEASON_SUMMER &&
        g_app.weather.condition == WEATHER_CLEAR) {
        reward->energy -= 10;
    } else if (g_app.weather.season == WEATHER_SEASON_WINTER &&
               g_app.weather.condition == WEATHER_SNOW) {
        reward->happiness += 6;
    }
}
