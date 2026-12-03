#pragma once

#include <stddef.h>

#include "display.h"
#include "ui.h"

#define HEADER_HEIGHT  28
#define HOME_ROOM_END  164
#define ICON_Y         205
#define HOME_FLOOR_BASELINE 159
#define HOME_BED_BASELINE   139
#define HOME_BED_CENTER_X   48
#define HOME_FLOOR_CENTER_X 168
#define HOME_BED_SQUASH     92
#define HOME_BED_TRANSITION_MS 1250u
#define HOME_BED_BLANKET_X  18
#define HOME_BED_BLANKET_Y  120
#define HOME_BED_BLANKET_WIDTH  64
#define HOME_BED_BLANKET_HEIGHT 19
#define HOME_CABINET_X      164
#define HOME_CABINET_Y      102
#define HOME_CABINET_WIDTH  35
#define HOME_CABINET_HEIGHT 42
#define HOME_FLOOR_DECOR_X  86
#define HOME_FLOOR_DECOR_Y  132
#define HOME_FLOOR_DECOR_END 164
#define HOME_FLOOR_DECOR_WIDTH \
    (DISPLAY_WIDTH - HOME_FLOOR_DECOR_X)
#define HOME_WALL_TOP        HEADER_HEIGHT
#define HOME_WALL_BOTTOM     (HEADER_HEIGHT + 104)

typedef enum {
    UI_PET_REACTION_NONE = 0,
    UI_PET_REACTION_HEAD,
    UI_PET_REACTION_CHIN,
    UI_PET_REACTION_BELLY,
    UI_PET_REACTION_TOY,
    UI_PET_REACTION_HUG,
} ui_pet_reaction_t;

void ui_draw_focus_frame(int x, int y, int width, int height,
                         uint32_t now_ms);
void ui_draw_heart(int x, int y, uint16_t color);
void ui_draw_battery(int x, int y, uint8_t percent, bool charging);
void ui_draw_wifi_status(int x, int y, uint8_t state, uint32_t now_ms);
void ui_draw_weapon_glow(int x, int y, pet_weapon_t weapon,
                         uint32_t now_ms);
void ui_draw_weapon_icon(pet_weapon_t weapon, int x, int y);
void ui_draw_blanket_swatch(int x, int y, int width, int height,
                            pet_bedding_t color);
const char *ui_short_age(const pet_state_t *pet, char *buffer, size_t size);
const char *ui_pet_stage_name(const pet_state_t *pet);
void ui_format_clock(uint32_t seconds, char *buffer, size_t size);
void ui_draw_toast_at_y(const char *text, int y);

void ui_draw_pet(const pet_state_t *pet, const weapon_state_t *weapons,
                 int x, int baseline, uint32_t now_ms, bool grumpy,
                 bool bed_pose, bool sleeping_pose,
                 ui_pet_reaction_t reaction, uint8_t height_percent,
                 uint8_t dirt_percent);
uint8_t ui_view_pet_dirt_percent(const ui_view_t *view);
void ui_draw_egg(const pet_state_t *pet, int x, int baseline,
                 uint32_t now_ms);
void ui_draw_poop_alert(const pet_state_t *pet, int pet_x,
                        uint32_t now_ms);

void ui_draw_room(const ui_view_t *view);
void ui_draw_selected_wall_decor(const ui_view_t *view);
const char *ui_network_state_text(uint8_t state);
