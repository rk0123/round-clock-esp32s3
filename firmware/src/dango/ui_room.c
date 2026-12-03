#include "ui_internal.h"

#include <math.h>

#include "display.h"
#include "sprites.h"
#include "time_service.h"
#include "travel_shop.h"

static void fill_home_wall(uint16_t color)
{
    /*
     * Recolor only open wall. The window, shelf, plant, bed, and floor are
     * baked into room_bg.png, so their footprints must remain untouched.
     */
    display_fill_rect(0, HOME_WALL_TOP, DISPLAY_WIDTH, 12, color);
    display_fill_rect(0, HOME_WALL_TOP + 12, 7, 20, color);
    display_fill_rect(80, HOME_WALL_TOP + 12, 110, 20, color);
    display_fill_rect(231, HOME_WALL_TOP + 12, 9, 20, color);
    display_fill_rect(0, HOME_WALL_TOP + 32, 7, 35, color);
    display_fill_rect(80, HOME_WALL_TOP + 32, 160, 35, color);
    display_fill_rect(0, HOME_WALL_TOP + 67, DISPLAY_WIDTH, 7, color);
    display_fill_rect(0, HOME_WALL_TOP + 74, 201, 13, color);
    display_fill_rect(226, HOME_WALL_TOP + 74, 14, 13, color);
    display_fill_rect(14, HOME_WALL_TOP + 87, 187, 12, color);
    display_fill_rect(226, HOME_WALL_TOP + 87, 14, 12, color);
    display_fill_rect(86, HOME_WALL_TOP + 99, 115, 5, color);
    display_fill_rect(226, HOME_WALL_TOP + 99, 14, 5, color);
}

static void draw_wall_cloud(int center_x, int center_y)
{
    uint16_t color = DISPLAY_RGB565(255, 252, 244);
    display_fill_circle(center_x - 8, center_y, 5, color);
    display_fill_circle(center_x, center_y - 4, 8, color);
    display_fill_circle(center_x + 8, center_y + 1, 5, color);
    display_fill_rect(center_x - 12, center_y + 1, 25, 5, color);
}

static void draw_wall_background(
    const pet_wall_decor_state_t *wall_decor)
{
    if (wall_decor == NULL || !pet_wall_decor_valid(wall_decor) ||
        wall_decor->active == PET_WALL_DECOR_MINT) {
        return;
    }

    switch ((pet_wall_decor_t)wall_decor->active) {
    case PET_WALL_DECOR_SAKURA:
        fill_home_wall(DISPLAY_RGB565(255, 225, 231));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4,
                          DISPLAY_RGB565(196, 116, 139));
        for (int y = HOME_WALL_TOP + 11; y < HOME_WALL_BOTTOM; y += 18) {
            for (int x = 86; x < 184; x += 24) {
                display_fill_circle(x + (y % 7), y, 2, DISPLAY_PINK);
                display_fill_circle(x + (y % 7) + 5, y + 4, 1,
                                    DISPLAY_WHITE);
            }
        }
        break;
    case PET_WALL_DECOR_OCEAN:
        fill_home_wall(DISPLAY_RGB565(191, 236, 247));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4, DISPLAY_SKY);
        for (int y = HOME_WALL_TOP + 12; y < HOME_WALL_BOTTOM; y += 19) {
            for (int x = 82; x < 184; x += 28) {
                display_line(x, y, x + 9, y, DISPLAY_WHITE);
                display_line(x + 9, y, x + 13, y + 3, DISPLAY_WHITE);
            }
        }
        break;
    case PET_WALL_DECOR_FOREST:
        fill_home_wall(DISPLAY_RGB565(204, 235, 197));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4,
                          DISPLAY_DARK_GREEN);
        for (int x = 88; x < 180; x += 22) {
            display_line(x, HOME_WALL_TOP + 8, x, HOME_WALL_BOTTOM - 3,
                         DISPLAY_RGB565(164, 211, 154));
            display_fill_circle(x + 4, HOME_WALL_TOP + 24, 3, DISPLAY_GREEN);
            display_fill_circle(x - 2, HOME_WALL_TOP + 46, 2, DISPLAY_GREEN);
            display_fill_circle(x + 5, HOME_WALL_TOP + 71, 3, DISPLAY_GREEN);
        }
        break;
    case PET_WALL_DECOR_GALAXY:
        fill_home_wall(DISPLAY_RGB565(54, 41, 103));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4, DISPLAY_PURPLE);
        for (int y = HOME_WALL_TOP + 12; y < HOME_WALL_BOTTOM - 3;
             y += 17) {
            for (int x = 84; x < 184; x += 23) {
                display_fill_circle(x + (y % 9), y, 1, DISPLAY_YELLOW);
            }
        }
        display_fill_circle(101, HOME_WALL_TOP + 31, 2, DISPLAY_WHITE);
        display_fill_circle(158, HOME_WALL_TOP + 57, 2, DISPLAY_BLUE);
        break;
    case PET_WALL_DECOR_CLOUD:
        fill_home_wall(DISPLAY_RGB565(185, 230, 248));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4, DISPLAY_SKY);
        draw_wall_cloud(112, HOME_WALL_TOP + 25);
        draw_wall_cloud(157, HOME_WALL_TOP + 50);
        draw_wall_cloud(107, HOME_WALL_TOP + 78);
        break;
    case PET_WALL_DECOR_PEACH_STRIPE:
        fill_home_wall(DISPLAY_RGB565(255, 238, 220));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4,
                          DISPLAY_RGB565(231, 143, 123));
        for (int x = 91; x < 184; x += 18) {
            display_fill_rect(x, HOME_WALL_TOP + 8, 8,
                              HOME_WALL_BOTTOM - HOME_WALL_TOP - 12,
                              DISPLAY_RGB565(250, 196, 174));
        }
        break;
    case PET_WALL_DECOR_LATTE_BRICK:
        fill_home_wall(DISPLAY_RGB565(239, 214, 187));
        display_fill_rect(76, HOME_WALL_TOP, 111, 4,
                          DISPLAY_RGB565(145, 96, 77));
        for (int row = 0; row < 8; ++row) {
            int row_y = HOME_WALL_TOP + 8 + row * 12;
            display_fill_rect(88, row_y, 98, 1,
                              DISPLAY_RGB565(176, 125, 104));
            for (int x = 88 + (row & 1 ? 10 : 0); x < 186; x += 20) {
                display_fill_rect(x, row_y, 1, 12,
                                  DISPLAY_RGB565(176, 125, 104));
            }
        }
        break;
    default:
        return;
    }
}

static void draw_floor_decor(const pet_floor_decor_state_t *floor_decor)
{
    if (floor_decor == NULL || !pet_floor_decor_valid(floor_decor) ||
        floor_decor->active == PET_FLOOR_DECOR_WOOD) {
        return;
    }

    int x = HOME_FLOOR_DECOR_X;
    int y = HOME_FLOOR_DECOR_Y;
    int width = HOME_FLOOR_DECOR_WIDTH;
    int height = HOME_FLOOR_DECOR_END - HOME_FLOOR_DECOR_Y;
    switch ((pet_floor_decor_t)floor_decor->active) {
    case PET_FLOOR_DECOR_SAKURA:
        display_fill_rect(x, y, width, height, DISPLAY_RGB565(255, 218, 213));
        display_fill_rect(x, y, width, 4, DISPLAY_RGB565(168, 92, 104));
        for (int seam_y = y + 8; seam_y < HOME_FLOOR_DECOR_END;
             seam_y += 8) {
            display_fill_rect(x, seam_y, width, 1, DISPLAY_PINK);
        }
        for (int row = 0; row < 3; ++row) {
            int joint_x = 118 + row * 42;
            display_fill_rect(joint_x, y + 9 + row * 8, 1, 7,
                              DISPLAY_RGB565(232, 158, 166));
        }
        break;
    case PET_FLOOR_DECOR_OCEAN_TILE:
        display_fill_rect(x, y, width, height, DISPLAY_RGB565(132, 211, 226));
        display_fill_rect(x, y, width, 4, DISPLAY_NAVY);
        for (int seam_y = y + 8; seam_y < HOME_FLOOR_DECOR_END;
             seam_y += 8) {
            display_fill_rect(x, seam_y, width, 1, DISPLAY_WHITE);
        }
        for (int seam_x = x + 18; seam_x < DISPLAY_WIDTH; seam_x += 24) {
            display_fill_rect(seam_x, y + 4, 1,
                              height - 4, DISPLAY_WHITE);
        }
        break;
    case PET_FLOOR_DECOR_MEADOW_TILE:
        display_fill_rect(x, y, width, height, DISPLAY_RGB565(185, 226, 160));
        display_fill_rect(x, y, width, 4, DISPLAY_DARK_GREEN);
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 8; ++column) {
                if ((row + column) % 2 == 0) {
                    display_fill_rect(x + column * 20, y + 4 + row * 7,
                                      19, 6, DISPLAY_RGB565(165, 213, 142));
                }
            }
        }
        display_fill_circle(x + 32, y + 16, 1, DISPLAY_WHITE);
        display_fill_circle(x + 92, y + 25, 1, DISPLAY_YELLOW);
        display_fill_circle(x + 137, y + 14, 1, DISPLAY_WHITE);
        break;
    case PET_FLOOR_DECOR_GALAXY_STONE:
        display_fill_rect(x, y, width, height, DISPLAY_RGB565(73, 66, 88));
        display_fill_rect(x, y, width, 4, DISPLAY_PURPLE);
        for (int seam_y = y + 9; seam_y < HOME_FLOOR_DECOR_END;
             seam_y += 9) {
            display_fill_rect(x, seam_y, width, 1, DISPLAY_BLUE);
        }
        for (int star_x = x + 12; star_x < DISPLAY_WIDTH; star_x += 31) {
            display_fill_circle(star_x, y + 14 + (star_x % 11),
                                1, DISPLAY_YELLOW);
        }
        break;
    case PET_FLOOR_DECOR_CREAM_CHECKER:
        display_fill_rect(x, y, width, height,
                          DISPLAY_RGB565(255, 241, 220));
        display_fill_rect(x, y, width, 4, DISPLAY_BROWN);
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 8; ++column) {
                if ((row + column) % 2 == 0) {
                    display_fill_rect(x + column * 20, y + 4 + row * 7,
                                      19, 6, DISPLAY_RGB565(247, 188, 164));
                }
            }
        }
        break;
    case PET_FLOOR_DECOR_WARM_BRICK:
        display_fill_rect(x, y, width, height,
                          DISPLAY_RGB565(211, 119, 88));
        display_fill_rect(x, y, width, 4, DISPLAY_RGB565(116, 63, 65));
        for (int row = 0; row < 4; ++row) {
            int row_y = y + 4 + row * 7;
            display_fill_rect(x, row_y, width, 1,
                              DISPLAY_RGB565(244, 183, 139));
            for (int joint_x = x + (row & 1 ? 11 : 1);
                 joint_x < DISPLAY_WIDTH; joint_x += 22) {
                display_fill_rect(joint_x, row_y, 1, 7,
                                  DISPLAY_RGB565(244, 183, 139));
            }
        }
        break;
    case PET_FLOOR_DECOR_MOON_MARBLE:
        display_fill_rect(x, y, width, height,
                          DISPLAY_RGB565(232, 231, 226));
        display_fill_rect(x, y, width, 4, DISPLAY_RGB565(98, 103, 124));
        for (int seam_y = y + 10; seam_y < HOME_FLOOR_DECOR_END;
             seam_y += 9) {
            display_fill_rect(x, seam_y, width, 1, DISPLAY_WHITE);
        }
        for (int vein = 0; vein < 6; ++vein) {
            int vein_x = x + 8 + vein * 28;
            display_line(vein_x, y + 5, vein_x + 10, y + height - 2,
                         DISPLAY_RGB565(169, 174, 188));
            display_line(vein_x + 2, y + 6, vein_x + 11, y + height - 4,
                         DISPLAY_WHITE);
        }
        break;
    default:
        return;
    }

    /* Restore baked floor props that sit above the decorative surface. */
    display_fill_rect(201, y, 21, 5, DISPLAY_ORANGE);
    display_fill_circle(137, 152, 5, DISPLAY_SKY);
    display_fill_circle(136, 151, 2, DISPLAY_WHITE);
}

void ui_draw_room_shell(const ui_view_t *view, bool show_cabinet)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }
    display_sprite(&g_sprite_room, 0, HEADER_HEIGHT, 1);
    draw_wall_background(view->wall_decor);
    draw_floor_decor(view->floor_decor);
    pet_bedding_t bedding =
        view->bedding != NULL ? (pet_bedding_t)view->bedding->active
                              : (pet_bedding_t)pet_blanket_color(view->pet);
    ui_draw_blanket_swatch(36, 131, 44, 17, bedding);
    for (int i = 0; i < 5; ++i) {
        int x = (int)((view->now_ms / 35u + i * 47u) % 238u);
        int y = 45 + (i * 19 + (int)(view->now_ms / 120u + i * 7u)) % 90;
        display_fill_rect(x, y, 2, 2, DISPLAY_WHITE);
    }

    if (show_cabinet) {
        display_round_rect(HOME_CABINET_X, HOME_CABINET_Y,
                           HOME_CABINET_WIDTH, HOME_CABINET_HEIGHT, 4,
                           DISPLAY_BROWN);
        display_line(HOME_CABINET_X + 3,
                     HOME_CABINET_Y + HOME_CABINET_HEIGHT / 2,
                     HOME_CABINET_X + HOME_CABINET_WIDTH - 3,
                     HOME_CABINET_Y + HOME_CABINET_HEIGHT / 2,
                     DISPLAY_CREAM);
        display_line(HOME_CABINET_X + 10, HOME_CABINET_Y,
                     HOME_CABINET_X + 10,
                     HOME_CABINET_Y + HOME_CABINET_HEIGHT - 1,
                     DISPLAY_YELLOW);
    }
}

void ui_draw_room(const ui_view_t *view)
{
    bool show_cabinet =
        view->travel != NULL &&
        travel_shop_owned(view->travel, TRAVEL_SHOP_CABINET);
    ui_draw_room_shell(view, show_cabinet);

    if (view->pet->poops > 0) {
        int poop_count = view->pet->poops > 3 ? 3 : view->pet->poops;
        for (int i = 0; i < poop_count; ++i) {
            int x = 75 + i * 42;
            display_fill_circle(x, 148, 6, DISPLAY_BROWN);
            display_fill_circle(x + 4, 144, 4, DISPLAY_BROWN);
        }
    }
}


static void draw_analog_hand(int center_x, int center_y, int length,
                             float angle, uint16_t color)
{
    int end_x = center_x + (int)(cosf(angle) * length);
    int end_y = center_y + (int)(sinf(angle) * length);
    display_line(center_x, center_y, end_x, end_y, color);
}

static void draw_travel_clock(const ui_view_t *view)
{
    static struct tm clock_time;
    static uint32_t clock_sample_ms;
    static bool clock_valid;

    uint32_t now_ms = view->now_ms;
    if (clock_sample_ms == 0 || now_ms < clock_sample_ms ||
        now_ms - clock_sample_ms >= 1000u) {
        clock_sample_ms = now_ms;
        clock_valid = time_service_get_local_tm(&clock_time);
    }

    int hour = clock_valid ? clock_time.tm_hour : 12;
    int minute = clock_valid ? clock_time.tm_min : 0;
    int second = clock_valid ? clock_time.tm_sec : 0;
    int center_x = 114;//104;
    int center_y = 71;//91;
    const float pi = 3.14159265f;

    /* Larger dial sits higher on the wall while clearing the window and pet. */
    // display_line(center_x, center_y - 30, center_x, center_y - 23,
    //              DISPLAY_NAVY);
    // display_fill_circle(center_x, center_y - 31, 3, DISPLAY_BROWN);
    display_fill_circle(center_x + 2, center_y + 2, 23, DISPLAY_NAVY);
    display_fill_circle(center_x, center_y, 22, DISPLAY_NAVY);
    display_fill_circle(center_x, center_y, 19, DISPLAY_CREAM);

    for (int tick = 0; tick < 12; ++tick) {
        float angle = (float)tick * pi / 6.0f;
        int outer_x = center_x + (int)(cosf(angle) * 17.0f);
        int outer_y = center_y + (int)(sinf(angle) * 17.0f);
        int inner_x = center_x + (int)(cosf(angle) *
                                       (tick % 3 == 0 ? 11.5f : 14.0f));
        int inner_y = center_y + (int)(sinf(angle) *
                                       (tick % 3 == 0 ? 11.5f : 14.0f));
        display_line(inner_x, inner_y, outer_x, outer_y,
                     tick % 3 == 0 ? DISPLAY_CORAL : DISPLAY_NAVY);
    }

    float hour_angle =
        ((float)(hour % 12) + (float)minute / 60.0f) * pi / 6.0f - pi / 2.0f;
    float minute_angle =
        ((float)minute + (float)second / 60.0f) * pi / 30.0f - pi / 2.0f;
    float second_angle = (float)second * pi / 30.0f - pi / 2.0f;
    draw_analog_hand(center_x, center_y, 10, hour_angle, DISPLAY_NAVY);
    draw_analog_hand(center_x, center_y, 14, minute_angle, DISPLAY_BLUE);
    draw_analog_hand(center_x, center_y, 17, second_angle, DISPLAY_CORAL);
    display_fill_circle(center_x, center_y, 3,
                        clock_valid ? DISPLAY_YELLOW : DISPLAY_CORAL);
}

static void draw_travel_calendar(const ui_view_t *view)
{
    static struct tm calendar_time;
    static uint32_t calendar_sample_ms;
    static bool calendar_valid;

    uint32_t now_ms = view->now_ms;
    if (calendar_sample_ms == 0 || now_ms < calendar_sample_ms ||
        now_ms - calendar_sample_ms >= 1000u) {
        calendar_sample_ms = now_ms;
        calendar_valid = time_service_get_local_tm(&calendar_time);
    }

    static const char *const weekday[] = {
        "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT",
    };
    char year_text[16] = "----";
    char date_text[24] = "--/--";
    const char *weekday_text = "---";
    int year = calendar_time.tm_year + 1900;
    int month = calendar_time.tm_mon + 1;
    int day = calendar_time.tm_mday;
    if (calendar_valid && year >= 2000 && year <= 9999 &&
        month >= 1 && month <= 12 && day >= 1 && day <= 31) {
        snprintf(year_text, sizeof(year_text), "%04d",
                 year);
        snprintf(date_text, sizeof(date_text), "%02d/%02d",
                 month, day);
        if (calendar_time.tm_wday >= 0 && calendar_time.tm_wday < 7) {
            weekday_text = weekday[calendar_time.tm_wday];
        }
    }

    int center_x = 114;
    int left = 89;
    int top = 47;
    int width = 50;
    int height = 52;
    uint16_t accent = calendar_valid ? DISPLAY_CORAL : DISPLAY_ORANGE;

    display_fill_rect(left + 3, top + 3, width, height, DISPLAY_NAVY);
    display_round_rect(left, top, width, height, 5, DISPLAY_NAVY);
    display_round_rect(left + 2, top + 1, width - 4, 16, 3, accent);
    display_fill_circle(left + 11, top + 1, 2, DISPLAY_YELLOW);
    display_fill_circle(left + width - 11, top + 1, 2, DISPLAY_YELLOW);
    display_text_center(center_x, top + 1, year_text, DISPLAY_WHITE, 1);
    display_round_rect(left + 2, top + 17, width - 4, height - 19, 3,
                       DISPLAY_CREAM);
    display_text_center(center_x, top + 17, date_text, DISPLAY_NAVY, 1);
    display_text_center(center_x, top + 33, weekday_text, DISPLAY_BLUE, 1);
}

void ui_draw_room_wall_decor(const ui_view_t *view, uint8_t wall_decor)
{
    if (view == NULL || wall_decor == 0 ||
        wall_decor > TRAVEL_SHOP_ITEM_COUNT) {
        return;
    }
    travel_shop_item_t item = (travel_shop_item_t)(wall_decor - 1u);
    switch (item) {
    case TRAVEL_SHOP_CLOCK:
        draw_travel_clock(view);
        break;
    case TRAVEL_SHOP_CALENDAR:
        draw_travel_calendar(view);
        break;
    default:
        break;
    }
}

void ui_draw_selected_wall_decor(const ui_view_t *view)
{
    travel_shop_item_t item =
        travel_shop_selected_wall_decor(view->travel);
    if (item < TRAVEL_SHOP_ITEM_COUNT) {
        ui_draw_room_wall_decor(view, (uint8_t)(item + 1u));
    }
}
