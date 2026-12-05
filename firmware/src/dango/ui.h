#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "barometer_service.h"
#include "bedding.h"
#include "career.h"
#include "farm.h"
#include "floor_decor.h"
#include "food.h"
#include "i18n.h"
#include "dango_pet.h"
#include "pet_interaction.h"
#include "travel.h"
#include "wall_decor.h"
#include "weather.h"
#include "weapon.h"
#include "work.h"

typedef enum {
    UI_ACTION_FEED = 0,
    UI_ACTION_CLEAN,
    UI_ACTION_PLAY,
    UI_ACTION_FARM,
    UI_ACTION_TRAVEL,
    UI_ACTION_STATUS,
    UI_ACTION_SHOP,
#if APP_BOARD_DANGO_BOY
    UI_ACTION_PETS,
#else
    UI_ACTION_ARMORY,
#endif
#if APP_COMPACT_INPUT
    UI_ACTION_INTERACT,
#endif
    UI_ACTION_SOCIAL,
    UI_ACTION_SLEEP,
    UI_ACTION_COUNT,
} ui_action_t;

typedef enum {
    UI_STATS_MEDICINE = 0,
    UI_STATS_DISCIPLINE,
    UI_STATS_CLAIM,
    UI_STATS_DIARY,
    UI_STATS_PERSONALITY,
    UI_STATS_CAREER,
    UI_STATS_ACTION_COUNT,
} ui_stats_action_t;

typedef enum {
    UI_HOME_SHORTCUT_WORK_CENTER = 0,
    UI_HOME_SHORTCUT_PETS,
    UI_HOME_SHORTCUT_DIVINATION,
    UI_HOME_SHORTCUT_HIBERNATE,
    UI_HOME_SHORTCUT_COUNT,
} ui_home_shortcut_t;

typedef enum {
    UI_TRAVEL_COLLECTION_PHOTO = 0,
    UI_TRAVEL_COLLECTION_SOUVENIR,
} ui_travel_collection_tab_t;

typedef enum {
    UI_HOME_MOTION_NONE = 0,
    UI_HOME_MOTION_PICKUP,
    UI_HOME_MOTION_SHAKE,
    UI_HOME_MOTION_PLAY,
} ui_home_motion_effect_t;

typedef enum {
    UI_COMPACT_MENU_PAGE = 0,
    UI_COMPACT_MENU_GAME,
    UI_COMPACT_MENU_TRAVEL,
    UI_COMPACT_MENU_TRAVEL_ACTIVE,
    UI_COMPACT_MENU_TRAVEL_COLLECTION,
    UI_COMPACT_MENU_WORK_CENTER,
} ui_compact_menu_context_t;

typedef enum {
    UI_MENU_LANGUAGE = 0,
    UI_MENU_SOUND,
    UI_MENU_VOLUME,
    UI_MENU_BACKLIGHT,
#if APP_COMPACT_INPUT
    UI_MENU_WORK_CENTER,
    UI_MENU_DIVINATION,
#endif
    UI_MENU_SHOP,
    UI_MENU_ARMORY,
    UI_MENU_PETS,
    UI_MENU_SAVE,
#if !APP_COMPACT_INPUT
    UI_MENU_SD_SAVE,
    UI_MENU_SD_LOAD,
#endif
    UI_MENU_SCREENSHOT,
    UI_MENU_FILE_SHARE,
    UI_MENU_SOCIAL,
    UI_MENU_NEW_PET,
    UI_MENU_DELETE_SAVE,
    UI_MENU_WIFI,
    UI_MENU_SLEEP_TIMER,
    UI_MENU_SLEEP,
#if APP_COMPACT_INPUT
    UI_MENU_POWER_OFF,
#endif
    UI_MENU_BACK,
    UI_MENU_COUNT,
} ui_menu_item_t;

typedef enum {
    UI_ARCADE_DINO = 0,
    UI_ARCADE_TRAIN,
    UI_ARCADE_BATTLE,
    UI_ARCADE_MEMORY,
    UI_ARCADE_RHYTHM,
    UI_ARCADE_JUMP,
    UI_ARCADE_FISH,
    UI_ARCADE_DIG,
    UI_ARCADE_SNACK,
    UI_ARCADE_SIMON,
    UI_ARCADE_EXPLORE,
    UI_ARCADE_GOMOKU,
    UI_ARCADE_RPG,
    UI_ARCADE_FARM,
    UI_ARCADE_PARKOUR,
    UI_ARCADE_PINBALL,
    UI_ARCADE_FLAPPY,
    UI_ARCADE_DIVINATION,
    UI_ARCADE_SURVIVOR,
    UI_ARCADE_COUNT,
} ui_arcade_item_t;

typedef struct {
    const pet_state_t *pet;
    const pet_food_state_t *food;
    const pet_bedding_state_t *bedding;
    const pet_floor_decor_state_t *floor_decor;
    const pet_wall_decor_state_t *wall_decor;
    const travel_state_t *travel;
    const travel_daily_state_t *travel_daily;
    const travel_report_state_t *travel_report;
    const work_state_t *work;
    const farm_state_t *farm;
    const travel_state_t *roster_travels;
    const travel_report_state_t *roster_travel_reports;
    const work_state_t *roster_works;
    const weapon_state_t *weapons;
    const weather_state_t *weather;
    const barometer_reading_t *barometer;
    const pet_state_t *roster_pets;
    uint8_t battery_percent;
    bool charging;
    uint8_t volume_percent;
    uint8_t backlight_percent;
    uint8_t auto_sleep_value;
    uint8_t network_state;
    bool sound_enabled;
    bool sd_ready;
    bool storage_ready;
    bool grumpy;
    bool home_shortcut_focus;
    bool shop_return_home;
    bool armory_return_home;
    uint8_t action_index;
    uint8_t home_shortcut_index;
    uint8_t stats_index;
    uint8_t menu_index;
    uint8_t arcade_index;
    uint8_t shop_index;
    uint8_t shop_tab;
    bool shop_focus_items;
    uint8_t feed_category;
    bool feed_focus_items;
    uint8_t weapon_index;
    uint8_t roster_count;
    uint8_t active_pet_index;
    uint8_t roster_index;
    uint8_t egg_index;
    uint8_t confirm_index;
    uint8_t event_type;
    uint8_t event_outcome;
    uint8_t event_choice;
    uint8_t clinic_index;
    uint8_t career_index;
    uint8_t travel_collection_tab;
    uint8_t travel_collection_index;
    uint8_t travel_collection_variant;
    uint8_t travel_collection_detail;
    uint8_t travel_shop_index;
    uint8_t travel_report_page;
    uint8_t compact_menu_context;
    uint8_t compact_menu_index;
    uint8_t interaction_index;
    uint8_t interaction_anim_type;
    uint8_t interaction_result;
    uint8_t interaction_combo;
    uint8_t food_index;
    uint8_t food_last_preferred;
    uint8_t clean_poop_count;
    uint8_t clean_start_dirt_percent;
    uint8_t pet_dirt_percent_override;
    bool pet_dirt_override_active;
    uint8_t home_motion_effect;
    uint32_t interaction_anim_until;
    uint32_t care_anim_until;
    uint32_t home_pet_anim_until_ms;
    uint32_t home_motion_until_ms;
    uint32_t home_speech_until_ms;
    uint32_t event_remaining_ms;
    uint32_t now_ms;
    char clock_text[6];
    const char *toast;
} ui_view_t;

void ui_draw_home(const ui_view_t *view);
void ui_draw_interaction(const ui_view_t *view);
void ui_draw_feed(const ui_view_t *view);
void ui_draw_clean(const ui_view_t *view);
void ui_draw_status(const ui_view_t *view);
void ui_draw_personality(const ui_view_t *view);
void ui_draw_career(const ui_view_t *view);
void ui_draw_work_center(const ui_view_t *view, uint8_t page);
void ui_draw_work_home(const ui_view_t *view);
void ui_draw_clinic(const ui_view_t *view);
void ui_draw_travel(const ui_view_t *view);
void ui_draw_travel_reports(const ui_view_t *view);
void ui_draw_compact_menu(const ui_view_t *view);
void ui_draw_travel_collection(const ui_view_t *view);
void ui_draw_travel_shop(const ui_view_t *view);
void ui_draw_system_menu(const ui_view_t *view);
void ui_draw_arcade(const ui_view_t *view);
void ui_draw_egg_select(const ui_view_t *view);
void ui_draw_confirm(const ui_view_t *view, i18n_key_t action_name);
void ui_draw_event(const ui_view_t *view);
void ui_draw_event_result(const ui_view_t *view, bool accepted);
void ui_draw_shop(const ui_view_t *view);
void ui_draw_armory(const ui_view_t *view);
void ui_draw_pets(const ui_view_t *view);
void ui_draw_toast(const char *text);
void ui_reset_home_animation(void);
void ui_draw_restore_result(const ui_view_t *view, bool success,
                            uint8_t seconds);

const char *ui_action_name(ui_action_t action);
const char *ui_arcade_name(ui_arcade_item_t item);
const char *ui_compact_menu_title(ui_compact_menu_context_t context);
const char *ui_compact_menu_option(ui_compact_menu_context_t context,
                                   uint8_t index);
uint8_t ui_compact_menu_option_count(ui_compact_menu_context_t context);
bool ui_arcade_unlocked(const pet_state_t *pet, ui_arcade_item_t item);
bool ui_arcade_supported(ui_arcade_item_t item);
uint8_t ui_arcade_supported_count(void);
ui_arcade_item_t ui_arcade_supported_at(uint8_t visible_index);
uint8_t ui_arcade_visible_index(ui_arcade_item_t item);
const char *ui_career_name(pet_career_t career);
const char *ui_career_description(pet_career_t career);
const char *ui_shop_item_name(pet_shop_item_t item);
const char *ui_shop_item_description(pet_shop_item_t item);
const char *ui_weapon_name(pet_weapon_t weapon);
const char *ui_weapon_description(pet_weapon_t weapon);
const char *ui_food_name(pet_food_t food);
const char *ui_travel_region_name(uint8_t destination);
void ui_format_food_effects(pet_food_t food, char *text, size_t size);
void ui_format_food_effects_extra(pet_food_t food, char *text, size_t size);
void ui_draw_food_icon(pet_food_t food, int x, int y);
void ui_draw_pet_preview(const ui_view_t *view, int x, int baseline);
void ui_draw_pet_motion(const ui_view_t *view, int x, int baseline,
                        int x_offset, int y_offset,
                        uint8_t height_percent);
void ui_draw_pet_reaction(const ui_view_t *view, int x, int baseline,
                          pet_interaction_type_t type);
void ui_draw_room_shell(const ui_view_t *view, bool show_cabinet);
void ui_draw_room_wall_decor(const ui_view_t *view, uint8_t wall_decor);
