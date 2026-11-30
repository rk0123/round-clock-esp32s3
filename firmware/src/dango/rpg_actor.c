#include "rpg_actor.h"

#include <stdlib.h>

#include "display.h"
#include "sprites.h"

static uint16_t trail_color(uint8_t map)
{
    static const uint16_t colors[RPG_MAP_COUNT] = {
        DISPLAY_MINT, DISPLAY_SKY, DISPLAY_WHITE,
        DISPLAY_ORANGE, DISPLAY_YELLOW, DISPLAY_MINT,
        DISPLAY_GREEN, DISPLAY_YELLOW, DISPLAY_WHITE,
        DISPLAY_SKY, DISPLAY_PURPLE, DISPLAY_YELLOW,
        DISPLAY_PINK, DISPLAY_PURPLE, DISPLAY_SKY,
        DISPLAY_PURPLE,
    };
    return colors[map < RPG_MAP_COUNT ? map : 0];
}

static void draw_motion_trail(const rpg_actor_view_t *view,
                              int center_x, int sprite_y)
{
    if (!view->moving) {
        return;
    }

    int dir_x = view->facing_x;
    int dir_y = view->facing_y;
    if (dir_x == 0 && dir_y == 0) {
        dir_x = 1;
    }
    uint16_t color = trail_color(view->map);
    uint32_t phase = view->motion_ms / 70u;

    for (int i = 0; i < 3; ++i) {
        int spread = (int)((phase + (uint32_t)i * 2u) % 6u);
        int x = center_x - dir_x * (19 + spread * 3);
        int y = view->baseline + 7 - dir_y * (5 + spread);
        if (dir_y == 0) {
            y += (spread & 1) ? -2 : 2;
        }
        display_fill_circle(x, y, spread < 2 ? 2 : 3, color);
        if (spread < 3) {
            display_fill_circle(x - dir_x * 4,
                                y - dir_y * 3,
                                1, DISPLAY_WHITE);
        }
    }

    int line_x = center_x - dir_x * 27;
    int line_y = sprite_y + 39 - dir_y * 12;
    for (int i = -1; i <= 1; ++i) {
        int x = line_x + (dir_y != 0 ? i * 7 : abs(i) * 3);
        int y = line_y + (dir_x != 0 ? i * 7 : abs(i) * 3);
        display_line(x, y, x - dir_x * 12, y - dir_y * 12,
                     i == 0 ? DISPLAY_WHITE : color);
    }
}

void rpg_actor_draw_face(const pet_state_t *pet, int x, int sprite_y,
                         int8_t facing_x, int8_t facing_y, uint32_t now_ms)
{
    if (pet->asleep) {
        int y = sprite_y + 35;
        display_fill_rect(x - 10, y, 7, 1, DISPLAY_NAVY);
        display_fill_rect(x + 3, y, 7, 1, DISPLAY_NAVY);
        return;
    }

    static const int8_t idle_gaze[] = {0, 0, 1, 2, 2, 1, 0, -1, -2, -2, -1, 0};
    int gaze_x = facing_x * 3;
    int gaze_y = facing_y * 2;
    if (facing_x == 0) {
        gaze_x = idle_gaze[(now_ms / 900u) %
                           (sizeof(idle_gaze) / sizeof(idle_gaze[0]))];
    }

    uint32_t blink_phase = now_ms % 4200u;
    uint8_t height = blink_phase < 80u ? 1u :
                     blink_phase < 145u ? 5u : 13u;
    int eye_y = sprite_y + 29 + gaze_y;
    int left_x = x - 10 + gaze_x;
    int right_x = x + 8 + gaze_x;
    if (height == 1u) {
        eye_y += 6;
    } else if (height == 5u) {
        eye_y += 4;
    }
    display_fill_rect(left_x, eye_y, 2, height, DISPLAY_NAVY);
    display_fill_rect(right_x, eye_y, 2, height, DISPLAY_NAVY);
}

void rpg_actor_draw(const rpg_actor_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }

    uint8_t path = view->pet->path <= PET_PATH_BATTLE
                       ? view->pet->path : PET_PATH_BALANCED;
    uint8_t stage =
        view->pet->stage >= PET_STAGE_BABY &&
                view->pet->stage <= PET_STAGE_ADULT
            ? (uint8_t)(view->pet->stage - PET_STAGE_BABY) : 0;
    const sprite_image_t *sprite = &g_sprites_dino[path][stage];
    int bob = view->moving
                  ? (int)((view->motion_ms / 95u) & 1u) * -2
                  : (int)((view->now_ms / 420u) & 1u);
    int sprite_y = view->baseline - sprite->height + bob;

    display_fill_circle(view->x, view->baseline + 9, 10,
                        DISPLAY_RGB565(35, 60, 48));
    if (view->moving) {
        display_fill_rect(view->x - 13, view->baseline + 8, 26, 2,
                          DISPLAY_RGB565(52, 77, 59));
    }
    draw_motion_trail(view, view->x, sprite_y);
    display_sprite(sprite, view->x - sprite->width / 2, sprite_y, 1);
    rpg_actor_draw_face(view->pet, view->x, sprite_y, view->facing_x,
                        view->facing_y, view->now_ms);
}
