#include "weather_ui.h"

#include <stdio.h>

#include "display.h"
#include "i18n.h"

#define HOME_WINDOW_X       16
#define HOME_WINDOW_Y       45
#define HOME_WINDOW_WIDTH   55
#define HOME_WINDOW_HEIGHT  44
#define HOME_WEATHER_CARD_Y 63
#define DANGO_WEATHER_CARD_X 147
#define DANGO_WEATHER_CARD_Y 61
/* Reserved below the shelf and above the lowered tree canopy. */
#define DANGO_WEATHER_CARD_WIDTH 84

static void window_pane_bounds(uint8_t pane, int *x, int *y,
                               int *width, int *height)
{
    static const int pane_x[4] = {16, 33, 16, 33};
    static const int pane_y[4] = {45, 45, 69, 69};
    static const int pane_width[4] = {14, 38, 14, 38};
    static const int pane_height[4] = {21, 21, 19, 19};
    *x = pane_x[pane & 3u];
    *y = pane_y[pane & 3u];
    *width = pane_width[pane & 3u];
    *height = pane_height[pane & 3u];
}

static void draw_window_cloud(int x, int y, uint16_t color)
{
    display_fill_circle(x - 5, y, 3, color);
    display_fill_circle(x, y - 3, 4, color);
    display_fill_circle(x + 6, y, 3, color);
    display_fill_rect(x - 6, y, 14, 4, color);
}

static void draw_window_weather(weather_condition_t condition, uint32_t now_ms,
                                bool clock_synced)
{
    uint16_t sky =
        condition == WEATHER_CLEAR ? DISPLAY_RGB565(105, 202, 241) :
        condition == WEATHER_CLOUDY ? DISPLAY_RGB565(159, 202, 220) :
        condition == WEATHER_RAIN ? DISPLAY_RGB565(104, 151, 190) :
        condition == WEATHER_STORM ? DISPLAY_RGB565(53, 67, 101) :
        DISPLAY_RGB565(210, 239, 249);
    display_fill_rect(HOME_WINDOW_X, HOME_WINDOW_Y,
                      HOME_WINDOW_WIDTH, HOME_WINDOW_HEIGHT, sky);

    if (condition == WEATHER_CLEAR) {
        int sun_x = clock_synced ? 58 : 54;
        display_fill_circle(sun_x, 55, 6, DISPLAY_YELLOW);
        display_circle(sun_x, 55, 8, DISPLAY_ORANGE);
        if (now_ms % 1900u < 1250u) {
            display_line(sun_x - 11, 55, sun_x - 9, 55, DISPLAY_YELLOW);
            display_line(sun_x + 9, 55, sun_x + 11, 55, DISPLAY_YELLOW);
            display_line(sun_x, 44, sun_x, 46, DISPLAY_YELLOW);
            display_line(sun_x, 64, sun_x, 65, DISPLAY_YELLOW);
        }
    } else if (condition == WEATHER_CLOUDY) {
        int drift = (int)((now_ms / 850u) % 4u);
        draw_window_cloud(52 + drift, 52, DISPLAY_WHITE);
        draw_window_cloud(24, 76, DISPLAY_RGB565(220, 234, 240));
    } else if (condition == WEATHER_RAIN ||
               condition == WEATHER_STORM) {
        uint16_t cloud = condition == WEATHER_STORM
                             ? DISPLAY_RGB565(92, 104, 126) : DISPLAY_WHITE;
        draw_window_cloud(50, 51, cloud);
        for (int i = 0; i < 14; ++i) {
            uint8_t pane = (uint8_t)(i & 3u);
            int x;
            int y;
            int width;
            int height;
            window_pane_bounds(pane, &x, &y, &width, &height);
            int drop_x = x + 2 + (int)((i * 7u) % (uint32_t)(width - 3));
            int drop_y = y + 3 +
                         (int)((i * 5u + now_ms / 34u) %
                               (uint32_t)(height - 7));
            display_line(drop_x, drop_y, drop_x - 1, drop_y + 4,
                         DISPLAY_SKY);
        }
        if (condition == WEATHER_STORM && now_ms % 3200u < 180u) {
            display_line(53, 71, 47, 79, DISPLAY_WHITE);
            display_line(47, 79, 54, 78, DISPLAY_YELLOW);
            display_line(54, 78, 49, 86, DISPLAY_YELLOW);
        }
    } else if (condition == WEATHER_SNOW) {
        draw_window_cloud(51, 51, DISPLAY_WHITE);
        for (int i = 0; i < 16; ++i) {
            uint8_t pane = (uint8_t)(i & 3u);
            int x;
            int y;
            int width;
            int height;
            window_pane_bounds(pane, &x, &y, &width, &height);
            int snow_x = x + 2 + (int)((i * 5u + now_ms / 110u) %
                                       (uint32_t)(width - 3));
            int snow_y = y + 3 + (int)((i * 7u + now_ms / 58u) %
                                       (uint32_t)(height - 6));
            display_fill_circle(snow_x, snow_y, i % 4 == 0 ? 2 : 1,
                                DISPLAY_WHITE);
        }
    }

    display_fill_rect(30, HOME_WINDOW_Y, 3, HOME_WINDOW_HEIGHT, DISPLAY_WHITE);
    display_fill_rect(HOME_WINDOW_X, 66, HOME_WINDOW_WIDTH, 3, DISPLAY_WHITE);
}

static void draw_compact_weather_icon(weather_condition_t condition,
                                      int x, int y, uint32_t now_ms)
{
    switch (condition) {
    case WEATHER_CLEAR:
        display_fill_circle(x, y + 3, 4, DISPLAY_YELLOW);
        if (now_ms % 1800u < 1300u) {
            display_line(x + 6, y + 3, x + 9, y + 3, DISPLAY_YELLOW);
            display_line(x - 9, y + 3, x - 6, y + 3, DISPLAY_YELLOW);
            display_line(x, y - 6, x, y - 3, DISPLAY_YELLOW);
            display_line(x, y + 7, x, y + 10, DISPLAY_YELLOW);
        }
        break;
    case WEATHER_CLOUDY:
        display_fill_circle(x - 3, y + 4, 3, DISPLAY_WHITE);
        display_fill_circle(x + 2, y + 1, 4, DISPLAY_WHITE);
        display_fill_circle(x + 7, y + 4, 3, DISPLAY_WHITE);
        display_fill_rect(x - 5, y + 3, 15, 4, DISPLAY_WHITE);
        break;
    case WEATHER_RAIN:
        display_fill_circle(x - 2, y, 3, DISPLAY_SKY);
        display_fill_circle(x + 3, y - 2, 4, DISPLAY_SKY);
        display_fill_rect(x - 5, y, 13, 4, DISPLAY_SKY);
        display_line(x - 3, y + 6, x - 5, y + 11, DISPLAY_BLUE);
        display_line(x + 3, y + 6, x + 1, y + 11, DISPLAY_BLUE);
        break;
    case WEATHER_STORM:
        display_fill_circle(x - 2, y - 1, 3, DISPLAY_GRAY);
        display_fill_circle(x + 3, y - 3, 4, DISPLAY_GRAY);
        display_fill_rect(x - 5, y - 1, 13, 4, DISPLAY_GRAY);
        display_line(x + 2, y + 3, x - 2, y + 8, DISPLAY_YELLOW);
        display_line(x - 2, y + 8, x + 2, y + 8, DISPLAY_YELLOW);
        display_line(x + 2, y + 8, x - 1, y + 13, DISPLAY_YELLOW);
        break;
    case WEATHER_SNOW:
        display_fill_circle(x - 2, y, 3, DISPLAY_WHITE);
        display_fill_circle(x + 3, y - 2, 4, DISPLAY_WHITE);
        display_fill_rect(x - 5, y, 13, 4, DISPLAY_WHITE);
        display_fill_circle(x - 2, y + 8, 1, DISPLAY_SKY);
        display_fill_circle(x + 3, y + 8, 1, DISPLAY_SKY);
        break;
    default:
        break;
    }
}

static uint16_t season_particle_color(weather_season_t season)
{
    switch (season) {
    case WEATHER_SEASON_SPRING:
        return DISPLAY_PINK;
    case WEATHER_SEASON_SUMMER:
        return DISPLAY_YELLOW;
    case WEATHER_SEASON_AUTUMN:
        return DISPLAY_ORANGE;
    default:
        return DISPLAY_WHITE;
    }
}

#if APP_BOARD_DANGO_BOY
static const char *dango_season_label(weather_season_t season)
{
    static const char *const english[WEATHER_SEASON_COUNT] = {
        "SPR", "SUM", "AUT", "WIN",
    };
    if (i18n_language() == APP_LANGUAGE_EN &&
        season < WEATHER_SEASON_COUNT) {
        return english[season];
    }
    return i18n_text(i18n_season_name(season));
}
#endif

static void draw_weather_card(const ui_view_t *view)
{
#if APP_BOARD_DANGO_BOY
    const barometer_reading_t *barometer = view->barometer;
    bool barometer_valid = barometer != NULL && barometer->valid;
    char temperature[40];
    char pressure[24];
    if (barometer_valid) {
        int temperature_c =
            (int)(barometer->temperature_c +
                  (barometer->temperature_c >= 0.0f ? 0.5f : -0.5f));
        unsigned pressure_hpa =
            (unsigned)(barometer->pressure_pa / 100.0f + 0.5f);
        snprintf(temperature, sizeof(temperature), "%s %dC",
                 dango_season_label(view->weather->season), temperature_c);
        snprintf(pressure, sizeof(pressure), "%u hPa", pressure_hpa);
    } else {
        snprintf(temperature, sizeof(temperature), "%s --C",
                 dango_season_label(view->weather->season));
        snprintf(pressure, sizeof(pressure), "---- hPa");
    }

    int label_width = DANGO_WEATHER_CARD_WIDTH;
    int label_x = DANGO_WEATHER_CARD_X;
    int label_y = DANGO_WEATHER_CARD_Y;
    int label_height = 40;
    display_round_rect(label_x, label_y, label_width, label_height, 6,
                       DISPLAY_NAVY);
    display_rect(label_x + 1, label_y + 1, label_width - 2, label_height - 2,
                 DISPLAY_SKY);
    display_text_center(label_x + label_width / 2, label_y + 3,
                        temperature, DISPLAY_WHITE, 1);
    display_fill_rect(label_x + 8, label_y + 19, label_width - 16, 1,
                      DISPLAY_SKY);
    display_text_center(label_x + label_width / 2, label_y + 21,
                        pressure, DISPLAY_MINT, 1);
#else
    const weather_state_t *weather = view->weather;
    char label[28];
    snprintf(label, sizeof(label), "%s %dC",
             i18n_text(i18n_season_name(weather->season)),
             weather->temperature_c);
    int label_width = display_text_width(label, 1) + 12;
    if (label_width > 136) {
        label_width = 136;
    }
    int label_x = 231 - label_width;
    int label_y = HOME_WEATHER_CARD_Y;
    int label_height = 22;
    display_round_rect(label_x, label_y, label_width, label_height, 6,
                       DISPLAY_NAVY);
    display_rect(label_x + 1, label_y + 1, label_width - 2, label_height - 2,
                 DISPLAY_SKY);
    display_text(label_x + 6,
                 label_y + (label_height - display_text_height(1)) / 2,
                 label, DISPLAY_WHITE, 1);
#endif
}

void weather_ui_draw_overlay(const ui_view_t *view, bool room_visible)
{
    if (view == NULL || view->weather == NULL || !view->weather->valid ||
        !room_visible) {
        return;
    }

    const weather_state_t *weather = view->weather;
    uint32_t now = view->now_ms;

    draw_window_weather(weather->condition, now, weather->clock_synced);

    if (weather->season != WEATHER_SEASON_WINTER) {
        uint16_t color = season_particle_color(weather->season);
        for (int i = 0; i < 7; ++i) {
            int pane_x;
            int pane_y;
            int pane_width;
            int pane_height;
            window_pane_bounds((uint8_t)i, &pane_x, &pane_y,
                               &pane_width, &pane_height);
            int x = pane_x + 3 +
                    (int)((i * 7u + now / 130u) %
                          (uint32_t)(pane_width - 6));
            int y = pane_y + 3 +
                    (int)((i * 11u + now / 90u) %
                          (uint32_t)(pane_height - 7));
            if (weather->season == WEATHER_SEASON_SPRING) {
                display_fill_circle(x, y, 1, color);
            } else if (weather->season == WEATHER_SEASON_SUMMER &&
                       now % 1700u < 900u) {
                display_fill_circle(x, y, 1, color);
            } else if (weather->season == WEATHER_SEASON_AUTUMN) {
                display_line(x - 2, y, x + 2, y + 2, color);
                display_line(x + 2, y + 2, x, y + 4, color);
            }
        }
    }
    draw_weather_card(view);
}

void weather_ui_draw_home_badge(const ui_view_t *view)
{
    if (view == NULL || view->weather == NULL || !view->weather->valid) {
        return;
    }
    draw_compact_weather_icon(view->weather->condition, 89, 10, view->now_ms);
}
