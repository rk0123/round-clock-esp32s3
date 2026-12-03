#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "sprites.h"
#include "weapon.h"
#include "world_event.h"

static const char *event_outcome_name(uint8_t outcome);

const char *ui_action_name(ui_action_t action)
{
    static const i18n_key_t keys[UI_ACTION_COUNT] = {
        I18N_FEED, I18N_CLEAN, I18N_PLAY, I18N_FARM,
        I18N_TRAVEL, I18N_STATUS, I18N_SHOP,
#if APP_BOARD_DANGO_BOY
        I18N_PETS,
#else
        I18N_ARMORY,
#endif
#if APP_COMPACT_INPUT
        I18N_INTERACTION,
#endif
        I18N_SOCIAL,
        I18N_SLEEP,
    };
    return action < UI_ACTION_COUNT ? i18n_text(keys[action]) : "";
}

const char *ui_arcade_name(ui_arcade_item_t item)
{
    static const i18n_key_t keys[UI_ARCADE_COUNT] = {
        I18N_DINO_DASH, I18N_TRAINING, I18N_BATTLE, I18N_MEMORY, I18N_RHYTHM,
        I18N_JUMP_PUZZLE, I18N_FISHING, I18N_TREASURE_DIG, I18N_SNACK_CATCH,
        I18N_SIMON, I18N_EXPLORE, I18N_GOMOKU, I18N_ADVENTURE, I18N_FARM,
        I18N_PARKOUR, I18N_PINBALL, I18N_FLAPPY, I18N_DIVINATION,
        I18N_SURVIVOR,
    };
    return item < UI_ARCADE_COUNT ? i18n_text(keys[item]) : "";
}

const char *ui_compact_menu_title(ui_compact_menu_context_t context)
{
    return i18n_text(context == UI_COMPACT_MENU_GAME
                         ? I18N_GAME_PAUSED
                         : I18N_COMPACT_MENU_TITLE);
}

uint8_t ui_compact_menu_option_count(ui_compact_menu_context_t context)
{
    return context == UI_COMPACT_MENU_TRAVEL_ACTIVE ? 4u :
           context == UI_COMPACT_MENU_TRAVEL ||
                   context == UI_COMPACT_MENU_TRAVEL_COLLECTION ||
                   context == UI_COMPACT_MENU_WORK_CENTER
               ? 3u : 2u;
}

const char *ui_compact_menu_option(ui_compact_menu_context_t context,
                                   uint8_t index)
{
    uint8_t count = ui_compact_menu_option_count(context);
    if (index >= count) {
        return "";
    }
    if (index == 0) {
        return i18n_text(context == UI_COMPACT_MENU_GAME
                             ? I18N_RESUME_GAME
                             : I18N_COMPACT_CONTINUE);
    }
    if (count >= 3u && index == 1) {
        if (context == UI_COMPACT_MENU_TRAVEL ||
            context == UI_COMPACT_MENU_TRAVEL_ACTIVE) {
            return i18n_text(I18N_TRAVEL_COLLECTION);
        }
        if (context == UI_COMPACT_MENU_TRAVEL_COLLECTION) {
            return i18n_text(I18N_TRAVEL_SHOP);
        }
        return i18n_text(I18N_COMPACT_TOGGLE_WORK);
    }
    if (count == 4u && index == 2) {
        return i18n_text(I18N_END_TRAVEL);
    }
    return i18n_text(context == UI_COMPACT_MENU_GAME
                         ? I18N_EXIT_GAME
                         : I18N_COMPACT_EXIT_PAGE);
}

bool ui_arcade_supported(ui_arcade_item_t item)
{
#if APP_BOARD_DANGO_BOY
    if (item == UI_ARCADE_MEMORY || item == UI_ARCADE_DIG ||
        item == UI_ARCADE_SIMON || item == UI_ARCADE_EXPLORE ||
        item == UI_ARCADE_GOMOKU || item == UI_ARCADE_RPG) {
        return false;
    }
#endif
    return item < UI_ARCADE_COUNT;
}

uint8_t ui_arcade_supported_count(void)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < UI_ARCADE_COUNT; ++i) {
        count += ui_arcade_supported((ui_arcade_item_t)i);
    }
    return count;
}

ui_arcade_item_t ui_arcade_supported_at(uint8_t visible_index)
{
    for (uint8_t i = 0; i < UI_ARCADE_COUNT; ++i) {
        if (!ui_arcade_supported((ui_arcade_item_t)i)) {
            continue;
        }
        if (visible_index == 0) {
            return (ui_arcade_item_t)i;
        }
        --visible_index;
    }
    return UI_ARCADE_DINO;
}

uint8_t ui_arcade_visible_index(ui_arcade_item_t item)
{
    uint8_t index = 0;
    for (uint8_t i = 0; i < UI_ARCADE_COUNT; ++i) {
        if (!ui_arcade_supported((ui_arcade_item_t)i)) {
            continue;
        }
        if ((ui_arcade_item_t)i == item) {
            return index;
        }
        ++index;
    }
    return 0;
}

bool ui_arcade_unlocked(const pet_state_t *pet, ui_arcade_item_t item)
{
#if APP_GAME_TEST_UNLOCK
    if (item == UI_ARCADE_TRAIN || item == UI_ARCADE_BATTLE ||
        item == UI_ARCADE_JUMP) {
        return true;
    }
#endif
    if (pet == NULL || pet->stage == PET_STAGE_EGG) {
        return false;
    }
    switch (item) {
    case UI_ARCADE_DINO:
    case UI_ARCADE_MEMORY:
    case UI_ARCADE_FISH:
    case UI_ARCADE_SNACK:
    case UI_ARCADE_FLAPPY:
    case UI_ARCADE_GOMOKU:
    case UI_ARCADE_RPG:
    case UI_ARCADE_SURVIVOR:
    case UI_ARCADE_FARM:
    case UI_ARCADE_DIVINATION:
        return pet->stage >= PET_STAGE_BABY;
    case UI_ARCADE_RHYTHM:
    case UI_ARCADE_DIG:
    case UI_ARCADE_SIMON:
    case UI_ARCADE_EXPLORE:
    case UI_ARCADE_PARKOUR:
    case UI_ARCADE_PINBALL:
        return pet->stage >= PET_STAGE_CHILD;
    case UI_ARCADE_TRAIN:
    case UI_ARCADE_BATTLE:
    case UI_ARCADE_JUMP:
        return pet->stage >= PET_STAGE_TEEN;
    default:
        return false;
    }
}

void ui_draw_system_menu(const ui_view_t *view)
{
    enum { VISIBLE_MENU_ROWS = 6 };
    if (view == NULL || view->pet == NULL) {
        return;
    }
    uint8_t selected_index = view->menu_index % UI_MENU_COUNT;
    display_clear(DISPLAY_RGB565(113, 205, 255));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_MENU), DISPLAY_YELLOW, 1);
    ui_draw_wifi_status(177, 8, view->network_state, view->now_ms);
    ui_draw_battery(209, 8, view->battery_percent, view->charging);
    if (view->clock_text[0] != '\0') {
        display_text_center(120, 6, view->clock_text, DISPLAY_WHITE, 1);
    }

    static const uint16_t colors[UI_MENU_COUNT] = {
        DISPLAY_BLUE, DISPLAY_PINK, DISPLAY_YELLOW, DISPLAY_SKY,
#if APP_COMPACT_INPUT
        DISPLAY_ORANGE, DISPLAY_PURPLE,
#endif
        DISPLAY_YELLOW, DISPLAY_ORANGE, DISPLAY_MINT, DISPLAY_GREEN,
#if !APP_COMPACT_INPUT
        DISPLAY_SKY, DISPLAY_PURPLE,
#endif
        DISPLAY_PINK, DISPLAY_GREEN,
        DISPLAY_MINT, DISPLAY_CORAL, DISPLAY_SKY, DISPLAY_PINK,
        DISPLAY_BLUE,
        DISPLAY_PURPLE,
#if APP_COMPACT_INPUT
        DISPLAY_CORAL,
#endif
        DISPLAY_PINK,
    };
    char volume_value[8];
    char backlight_value[8];
    char sleep_timer_value[12];
    char roster_value[8];
    snprintf(volume_value, sizeof(volume_value), "%u%%", view->volume_percent);
    snprintf(backlight_value, sizeof(backlight_value), "%u%%", view->backlight_percent);
    if (view->auto_sleep_value == 0) {
        snprintf(sleep_timer_value, sizeof(sleep_timer_value), "%s",
                 i18n_text(I18N_OFF));
#if APP_BOARD_DANGO_BOY
    } else if (view->auto_sleep_value < 60) {
        snprintf(sleep_timer_value, sizeof(sleep_timer_value), "%u%s",
                 view->auto_sleep_value,
                 i18n_text(I18N_SECOND_SHORT));
#endif
    } else {
#if APP_BOARD_DANGO_BOY
        snprintf(sleep_timer_value, sizeof(sleep_timer_value), "%u%s",
                 view->auto_sleep_value / 60u,
                 i18n_text(I18N_MINUTE_SHORT));
#else
        snprintf(sleep_timer_value, sizeof(sleep_timer_value), "%u%s",
                 view->auto_sleep_value,
                 i18n_text(I18N_MINUTE_SHORT));
#endif
    }
    snprintf(roster_value, sizeof(roster_value), "%u/%u",
             view->roster_count, PET_ROSTER_MAX);
    const char *values[UI_MENU_COUNT] = {
        i18n_text(i18n_language() == APP_LANGUAGE_ZH ? I18N_CHINESE : I18N_ENGLISH),
        i18n_text(view->sound_enabled ? I18N_ON : I18N_OFF),
        volume_value,
        backlight_value,
#if APP_COMPACT_INPUT
        "",
        "",
#endif
        "",
        "",
        roster_value,
        "",
#if !APP_COMPACT_INPUT
        "SD",
        "SD",
#endif
#if APP_COMPACT_INPUT
        "FS",
#else
        "SD",
#endif
        "WiFi",
        "ESP-NOW",
        "",
        "",
        ui_network_state_text(view->network_state),
        sleep_timer_value,
        "",
#if APP_COMPACT_INPUT
        "",
#endif
        "",
    };
    const char *labels[UI_MENU_COUNT] = {
        i18n_text(I18N_LANGUAGE),
        i18n_text(I18N_SOUND),
        i18n_text(I18N_VOLUME),
        i18n_text(I18N_BACKLIGHT),
#if APP_COMPACT_INPUT
        i18n_text(I18N_WORK_CENTER),
        i18n_text(I18N_DIVINATION),
#endif
        i18n_text(I18N_SHOP),
        i18n_text(I18N_ARMORY),
        i18n_text(I18N_PETS),
        i18n_text(I18N_SAVE),
#if !APP_COMPACT_INPUT
        i18n_text(I18N_SD_SAVE),
        i18n_text(I18N_SD_LOAD),
#endif
        i18n_text(I18N_SCREENSHOT),
        i18n_text(I18N_FILE_SHARE),
        i18n_text(I18N_SOCIAL),
        i18n_text(I18N_NEW_PET),
        i18n_text(I18N_DELETE_SAVE),
        i18n_text(I18N_WIFI_SYNC),
        i18n_text(I18N_AUTO_SLEEP_TIMER),
        i18n_text(I18N_DEEP_SLEEP),
#if APP_COMPACT_INPUT
        i18n_text(I18N_SOFT_POWER_OFF),
#endif
        i18n_text(I18N_BACK),
    };

    int first = selected_index < VISIBLE_MENU_ROWS / 2
                    ? 0 : selected_index - VISIBLE_MENU_ROWS / 2;
    if (first > UI_MENU_COUNT - VISIBLE_MENU_ROWS) {
        first = UI_MENU_COUNT - VISIBLE_MENU_ROWS;
    }
    for (int row = 0; row < VISIBLE_MENU_ROWS; ++row) {
        int i = first + row;
        int y = 34 + row * 28;
        bool selected = i == selected_index;
        if (selected) {
            ui_draw_focus_frame(15, y, 210, 25, view->now_ms);
        }
        display_round_rect(15, y, 210, 25, 5, selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_round_rect(18, y + 3, 19, 19, 3, colors[i]);
        display_fill_rect(27, y + 12, 3, 1, DISPLAY_WHITE);
        display_text(45, y + 5, labels[i] != NULL ? labels[i] : "", DISPLAY_NAVY, 1);
        if (values[i] != NULL && values[i][0] != '\0') {
            display_text_right(214, y + 5, values[i], DISPLAY_NAVY, 1);
        }
        if (i == UI_MENU_SAVE && view->sd_ready) {
            display_text_right(214, y + 3, "SD", DISPLAY_DARK_GREEN, 1);
        } else if (i == UI_MENU_SAVE && view->storage_ready) {
            display_text_right(214, y + 3, "FS", DISPLAY_DARK_GREEN, 1);
        }
    }

    char version_text[24];
    snprintf(version_text, sizeof(version_text), "%s %s",
             i18n_text(I18N_VERSION), APP_VERSION);
    display_text(8, 211, version_text, DISPLAY_NAVY, 1);
    display_text_right(231, 211,
                       i18n_text(view->sd_ready ? I18N_SD_READY :
                                 view->storage_ready ? I18N_FLASH_READY
                                                     : I18N_NO_SD),
                       view->sd_ready || view->storage_ready
                           ? DISPLAY_DARK_GREEN : DISPLAY_CORAL,
                       1);
    display_text_center(
        120, 225,
        i18n_text(APP_COMPACT_INPUT ? I18N_MENU_HINT_COMPACT
                                    : I18N_MENU_HINT),
        DISPLAY_NAVY, 1);
}

void ui_draw_pets(const ui_view_t *view)
{
    if (view == NULL || view->roster_pets == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(217, 244, 255));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_PETS), DISPLAY_YELLOW, 1);
    char count[12];
    snprintf(count, sizeof(count), "%u/%u", view->roster_count, PET_ROSTER_MAX);
    display_text_right(231, 6, count, DISPLAY_WHITE, 1);

    uint8_t selected = view->roster_count > 0
                           ? view->roster_index % view->roster_count : 0;
    for (uint8_t i = 0; i < PET_ROSTER_MAX; ++i) {
        int y = 31 + i * 35;
        bool has_pet = i < view->roster_count;
        bool is_selected = has_pet && i == selected;
        bool is_active = has_pet && i == view->active_pet_index;
        if (is_selected) {
            ui_draw_focus_frame(9, y, 222, 30, view->now_ms);
        }
        display_round_rect(9, y, 222, 30, 6,
                           is_selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_fill_circle(25, y + 15, 9,
                            is_active ? DISPLAY_CORAL : DISPLAY_SKY);
        char slot[4];
        snprintf(slot, sizeof(slot), "%u", (unsigned)(i + 1));
        display_text_center(25, y + 7, slot, DISPLAY_WHITE, 1);

        if (!has_pet) {
            display_text(44, y + 7, i18n_text(I18N_UNKNOWN), DISPLAY_GRAY, 1);
            continue;
        }

        const pet_state_t *pet = &view->roster_pets[i];
        const travel_state_t *travel =
            view->roster_travels != NULL ? &view->roster_travels[i] : NULL;
        const travel_report_state_t *report =
            view->roster_travel_reports != NULL
                ? &view->roster_travel_reports[i] : NULL;
        const work_state_t *work =
            view->roster_works != NULL ? &view->roster_works[i] : NULL;
        const char *activity;
        uint16_t activity_color;
        if (pet_is_hospitalized(pet)) {
            activity = i18n_text(I18N_HOSPITAL);
            activity_color = DISPLAY_CORAL;
        } else if (pet->sick) {
            activity = i18n_text(I18N_SICK);
            activity_color = DISPLAY_ORANGE;
        } else if (work != NULL && work->status == WORK_STATUS_WORKING) {
            activity = i18n_text(I18N_WORKING);
            activity_color = DISPLAY_CORAL;
        } else if (travel != NULL && travel->active) {
            activity = i18n_text(I18N_TRAVELING);
            activity_color = DISPLAY_MINT;
        } else if (work != NULL && work->status == WORK_STATUS_REPORT) {
            activity = i18n_text(I18N_STATUS_REPORT);
            activity_color = DISPLAY_YELLOW;
        } else if ((travel != NULL &&
                    travel->report_ready != TRAVEL_REPORT_NONE) ||
                   travel_report_has_unread(report)) {
            activity = i18n_text(I18N_STATUS_REPORT);
            activity_color = DISPLAY_YELLOW;
        } else if (pet->asleep) {
            activity = i18n_text(I18N_SLEEP);
            activity_color = DISPLAY_PURPLE;
        } else {
            activity = i18n_text(I18N_WAKE);
            activity_color = DISPLAY_DARK_GREEN;
        }

        char age[20];
        char line[48];
        snprintf(line, sizeof(line), "%s%s", is_active ? "> " : "",
                 ui_pet_stage_name(pet));
        display_text(44, y + 3, line, DISPLAY_NAVY, 1);
        int activity_width = display_text_width(activity, 1) + 10;
        if (activity_width > 76) {
            activity_width = 76;
        }
        int activity_x = 220 - activity_width;
        display_round_rect(activity_x, y + 1, activity_width, 15, 4,
                           activity_color);
        display_text_center(activity_x + activity_width / 2, y + 1,
                            activity, DISPLAY_WHITE, 1);
        const char *path = i18n_text(
            pet->path == PET_PATH_CARING ? I18N_CARE_PATH :
            pet->path == PET_PATH_BATTLE ? I18N_BATTLE_PATH :
            I18N_BALANCED_PATH);
        snprintf(line, sizeof(line), "%s  %s", path,
                 ui_short_age(pet, age, sizeof(age)));
        display_text(44, y + 18, line, DISPLAY_NAVY, 1);
    }
    display_text_center(120, 221,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_PET_HINT_COMPACT
                                      : I18N_PET_HINT),
                        DISPLAY_NAVY, 1);
}

const char *ui_shop_item_name(pet_shop_item_t item)
{
    pet_food_t food;
    if (pet_food_from_shop_item(item, &food)) {
        return ui_food_name(food);
    }
    switch (item) {
    case PET_SHOP_PROTEIN:
        return i18n_text(I18N_PROTEIN);
    case PET_SHOP_SOAP:
        return i18n_text(I18N_SOAP_KIT);
    case PET_SHOP_RIBBON:
        return i18n_text(I18N_RIBBON);
    case PET_SHOP_CROWN:
        return i18n_text(I18N_CROWN);
    case PET_SHOP_BLANKET_CORAL:
        return i18n_text(I18N_BLANKET_CORAL);
    case PET_SHOP_BLANKET_MINT:
        return i18n_text(I18N_BLANKET_MINT);
    case PET_SHOP_BLANKET_LAVENDER:
        return i18n_text(I18N_BLANKET_LAVENDER);
    case PET_SHOP_BLANKET_LEMON:
        return i18n_text(I18N_BLANKET_LEMON);
    case PET_SHOP_BLANKET_SKY:
        return i18n_text(I18N_BLANKET_SKY);
    case PET_SHOP_BLANKET_CHERRY:
        return i18n_text(I18N_BLANKET_CHERRY);
    case PET_SHOP_BLANKET_OCEAN:
        return i18n_text(I18N_BLANKET_OCEAN);
    case PET_SHOP_BLANKET_FOREST:
        return i18n_text(I18N_BLANKET_FOREST);
    case PET_SHOP_BLANKET_GALAXY:
        return i18n_text(I18N_BLANKET_GALAXY);
    case PET_SHOP_BLANKET_RAINBOW:
        return i18n_text(I18N_BLANKET_RAINBOW);
    case PET_SHOP_FLOOR_WOOD:
        return i18n_text(I18N_FLOOR_WOOD);
    case PET_SHOP_FLOOR_SAKURA:
        return i18n_text(I18N_FLOOR_SAKURA);
    case PET_SHOP_FLOOR_OCEAN_TILE:
        return i18n_text(I18N_FLOOR_OCEAN_TILE);
    case PET_SHOP_FLOOR_MEADOW_TILE:
        return i18n_text(I18N_FLOOR_MEADOW_TILE);
    case PET_SHOP_FLOOR_GALAXY_STONE:
        return i18n_text(I18N_FLOOR_GALAXY_STONE);
    case PET_SHOP_FLOOR_CREAM_CHECKER:
        return i18n_text(I18N_FLOOR_CREAM_CHECKER);
    case PET_SHOP_FLOOR_WARM_BRICK:
        return i18n_text(I18N_FLOOR_WARM_BRICK);
    case PET_SHOP_FLOOR_MOON_MARBLE:
        return i18n_text(I18N_FLOOR_MOON_MARBLE);
    case PET_SHOP_WALL_MINT:
        return i18n_text(I18N_WALL_MINT);
    case PET_SHOP_WALL_SAKURA:
        return i18n_text(I18N_WALL_SAKURA);
    case PET_SHOP_WALL_OCEAN:
        return i18n_text(I18N_WALL_OCEAN);
    case PET_SHOP_WALL_FOREST:
        return i18n_text(I18N_WALL_FOREST);
    case PET_SHOP_WALL_GALAXY:
        return i18n_text(I18N_WALL_GALAXY);
    case PET_SHOP_WALL_CLOUD:
        return i18n_text(I18N_WALL_CLOUD);
    case PET_SHOP_WALL_PEACH_STRIPE:
        return i18n_text(I18N_WALL_PEACH_STRIPE);
    case PET_SHOP_WALL_LATTE_BRICK:
        return i18n_text(I18N_WALL_LATTE_BRICK);
    default:
        return "";
    }
}

const char *ui_shop_item_description(pet_shop_item_t item)
{
    pet_food_t food;
    if (pet_food_from_shop_item(item, &food)) {
        return "";
    }
    switch (item) {
    case PET_SHOP_PROTEIN:
        return i18n_text(I18N_DESC_PROTEIN);
    case PET_SHOP_SOAP:
        return i18n_text(I18N_DESC_SOAP_KIT);
    case PET_SHOP_RIBBON:
        return i18n_text(I18N_DESC_RIBBON);
    case PET_SHOP_CROWN:
        return i18n_text(I18N_DESC_CROWN);
    case PET_SHOP_BLANKET_CORAL:
    case PET_SHOP_BLANKET_MINT:
    case PET_SHOP_BLANKET_LAVENDER:
    case PET_SHOP_BLANKET_LEMON:
    case PET_SHOP_BLANKET_SKY:
    case PET_SHOP_BLANKET_CHERRY:
    case PET_SHOP_BLANKET_OCEAN:
    case PET_SHOP_BLANKET_FOREST:
    case PET_SHOP_BLANKET_GALAXY:
    case PET_SHOP_BLANKET_RAINBOW:
        return i18n_text(I18N_DESC_BLANKET);
    case PET_SHOP_FLOOR_WOOD:
    case PET_SHOP_FLOOR_SAKURA:
    case PET_SHOP_FLOOR_OCEAN_TILE:
    case PET_SHOP_FLOOR_MEADOW_TILE:
    case PET_SHOP_FLOOR_GALAXY_STONE:
    case PET_SHOP_FLOOR_CREAM_CHECKER:
    case PET_SHOP_FLOOR_WARM_BRICK:
    case PET_SHOP_FLOOR_MOON_MARBLE:
        return i18n_text(I18N_DESC_FLOOR_DECOR);
    case PET_SHOP_WALL_MINT:
    case PET_SHOP_WALL_SAKURA:
    case PET_SHOP_WALL_OCEAN:
    case PET_SHOP_WALL_FOREST:
    case PET_SHOP_WALL_GALAXY:
    case PET_SHOP_WALL_CLOUD:
    case PET_SHOP_WALL_PEACH_STRIPE:
    case PET_SHOP_WALL_LATTE_BRICK:
        return i18n_text(I18N_DESC_WALL_DECOR);
    default:
        return "";
    }
}

const char *ui_weapon_name(pet_weapon_t weapon)
{
    static const i18n_key_t keys[PET_WEAPON_COUNT] = {
        I18N_UNKNOWN, I18N_BUBBLE_WAND, I18N_STAR_HAMMER,
        I18N_RAINBOW_BLADE, I18N_ANCIENT_FANG,
    };
    return weapon < PET_WEAPON_COUNT ? i18n_text(keys[weapon]) : "";
}

const char *ui_weapon_description(pet_weapon_t weapon)
{
    static const i18n_key_t keys[PET_WEAPON_COUNT] = {
        I18N_UNKNOWN, I18N_WPN_DESC_BUBBLE, I18N_WPN_DESC_STAR,
        I18N_WPN_DESC_RAINBOW, I18N_WPN_DESC_ANCIENT,
    };
    return weapon < PET_WEAPON_COUNT ? i18n_text(keys[weapon]) : "";
}

void ui_draw_armory(const ui_view_t *view)
{
    /* Each row combines ownership, equip state, durability and repair status. */
    if (view == NULL || view->weapons == NULL) {
        return;
    }
    display_clear(DISPLAY_RGB565(64, 91, 138));
    for (int i = 0; i < 16; ++i) {
        int x = (i * 53 + (int)(view->now_ms / 90u)) % 240;
        int y = 34 + (i * 31) % 190;
        display_fill_rect(x, y, 2, 2, DISPLAY_YELLOW);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_ARMORY), DISPLAY_YELLOW, 1);
    char coins[24];
    snprintf(coins, sizeof(coins), "%s %u", i18n_text(I18N_COINS), view->pet->coins);
    display_text_right(231, 6, coins, DISPLAY_WHITE, 1);

    for (int i = 1; i < PET_WEAPON_COUNT; ++i) {
        int row = i - 1;
        int y = 34 + row * 39;
        pet_weapon_t weapon = (pet_weapon_t)i;
        bool selected = row == view->weapon_index;
        bool owned = weapon_is_owned(view->weapons, weapon);
        bool equipped = view->weapons->equipped == weapon;
        bool broken = owned && view->weapons->durability[weapon] == 0;
        if (selected) {
            ui_draw_focus_frame(10, y, 220, 34, view->now_ms);
        }
        display_round_rect(10, y, 220, 34, 6,
                           selected ? DISPLAY_YELLOW : DISPLAY_WHITE);
        display_round_rect(15, y + 4, 48, 26, 5,
                           selected ? DISPLAY_NAVY : DISPLAY_RGB565(218, 234, 255));
        if (selected || equipped) {
            ui_draw_weapon_glow(39, y + 17, weapon, view->now_ms);
        }
        ui_draw_weapon_icon(weapon, 39, y + 17);
        display_text(69, y + 5, ui_weapon_name(weapon), DISPLAY_NAVY, 1);

        char detail[32];
        if (owned) {
            if (broken) {
                snprintf(detail, sizeof(detail), "%s",
                         i18n_text(I18N_BROKEN));
            } else {
                uint8_t maximum = weapon_max_durability(weapon);
                snprintf(detail, sizeof(detail), "%s %u/%u",
                         i18n_text(I18N_DURABILITY),
                         view->weapons->durability[weapon], maximum);
            }
        } else if (weapon == PET_WEAPON_ANCIENT_FANG) {
            snprintf(detail, sizeof(detail), "%s", i18n_text(I18N_LOCKED));
        } else {
            snprintf(detail, sizeof(detail), "%u", weapon_price(weapon));
        }
        display_text_right(220, y + 19, detail,
                           equipped ? DISPLAY_DARK_GREEN :
                           broken ? DISPLAY_CORAL :
                           owned ? DISPLAY_BLUE :
                           weapon == PET_WEAPON_ANCIENT_FANG ? DISPLAY_CORAL :
                           view->pet->coins >= weapon_price(weapon)
                               ? DISPLAY_ORANGE : DISPLAY_CORAL,
                           1);
        if (equipped) {
            display_text_right(220, y + 5, i18n_text(I18N_EQUIPPED),
                               DISPLAY_DARK_GREEN, 1);
        }
    }
    pet_weapon_t selected_weapon =
        (pet_weapon_t)(view->weapon_index + 1u);
    bool selected_broken =
        weapon_is_owned(view->weapons, selected_weapon) &&
        view->weapons->durability[selected_weapon] == 0;
    char hint[48];
    if (selected_broken) {
#if APP_COMPACT_INPUT
        snprintf(hint, sizeof(hint), "OK %s",
                 i18n_text(I18N_REPAIR_NEED));
#else
        snprintf(hint, sizeof(hint), "SEL %s",
                 i18n_text(I18N_REPAIR_NEED));
#endif
    } else {
        snprintf(hint, sizeof(hint), "%s",
                 i18n_text(APP_COMPACT_INPUT ? I18N_BUY_EQUIP_COMPACT
                                             : I18N_BUY_EQUIP));
    }
    display_round_rect(22, 188, 196, 21, 5, DISPLAY_NAVY);
    display_text_center(120, 193,
                        ui_weapon_description(selected_weapon),
                        DISPLAY_WHITE, 1);
    display_text_center(120, 211, hint, DISPLAY_YELLOW, 1);
    display_text_center(120, 224,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_ARMORY_HINT_COMPACT
                                      : I18N_ARMORY_HINT),
                        DISPLAY_WHITE, 1);
}

static void draw_arcade_icon(int item, int x, int y)
{
    if (item == UI_ARCADE_FARM) {
        display_fill_rect(x - 10, y + 6, 21, 5, DISPLAY_BROWN);
        display_line(x, y + 7, x, y - 8, DISPLAY_DARK_GREEN);
        display_fill_circle(x - 6, y - 4, 3, DISPLAY_GREEN);
        display_fill_circle(x + 5, y - 6, 3, DISPLAY_GREEN);
        display_fill_circle(x + 8, y - 2, 2, DISPLAY_YELLOW);
        return;
    }
    if (item == UI_ARCADE_GOMOKU) {
        display_round_rect(x - 12, y - 12, 24, 24, 3,
                           DISPLAY_RGB565(236, 181, 93));
        display_line(x - 9, y - 5, x + 9, y - 5, DISPLAY_BROWN);
        display_line(x - 9, y + 5, x + 9, y + 5, DISPLAY_BROWN);
        display_line(x - 5, y - 9, x - 5, y + 9, DISPLAY_BROWN);
        display_line(x + 5, y - 9, x + 5, y + 9, DISPLAY_BROWN);
        display_fill_circle(x - 5, y - 5, 3, DISPLAY_NAVY);
        display_fill_circle(x + 5, y + 5, 3, DISPLAY_WHITE);
        display_circle(x + 5, y + 5, 3, DISPLAY_NAVY);
        return;
    }
    if (item == UI_ARCADE_RPG) {
        display_line(x - 10, y + 9, x + 7, y - 10, DISPLAY_SKY);
        display_line(x - 7, y + 10, x + 10, y - 8, DISPLAY_WHITE);
        display_line(x - 12, y + 5, x - 5, y + 12, DISPLAY_YELLOW);
        display_circle(x + 8, y - 9, 4, DISPLAY_YELLOW);
        return;
    }
    if (item == UI_ARCADE_PARKOUR) {
        display_line(x - 12, y + 11, x - 4, y - 9, DISPLAY_CREAM);
        display_line(x + 12, y + 11, x + 4, y - 9, DISPLAY_CREAM);
        display_line(x - 7, y + 11, x - 1, y - 9, DISPLAY_WHITE);
        display_line(x + 7, y + 11, x + 1, y - 9, DISPLAY_WHITE);
        display_fill_circle(x, y - 5, 4, DISPLAY_CORAL);
        display_fill_circle(x, y - 5, 2, DISPLAY_YELLOW);
        return;
    }
    if (item == UI_ARCADE_PINBALL) {
        display_round_rect(x - 12, y - 13, 24, 27, 5, DISPLAY_BLUE);
        display_round_rect(x - 9, y - 10, 18, 21, 4, DISPLAY_NAVY);
        display_fill_circle(x, y - 4, 5, DISPLAY_CORAL);
        display_fill_circle(x, y - 4, 2, DISPLAY_YELLOW);
        display_line(x - 7, y + 8, x - 2, y + 3, DISPLAY_SKY);
        display_line(x + 7, y + 8, x + 2, y + 3, DISPLAY_SKY);
        display_fill_circle(x, y + 8, 2, DISPLAY_WHITE);
        return;
    }
    if (item == UI_ARCADE_FLAPPY) {
        display_round_rect(x - 8, y - 8, 16, 16, 5, DISPLAY_CREAM);
        display_fill_circle(x - 3, y - 2, 1, DISPLAY_NAVY);
        display_fill_circle(x + 3, y - 2, 1, DISPLAY_NAVY);
        display_line(x - 12, y + 2, x - 6, y - 2, DISPLAY_SKY);
        display_line(x + 12, y + 2, x + 6, y - 2, DISPLAY_SKY);
        display_fill_rect(x - 10, y + 10, 20, 3, DISPLAY_GREEN);
        return;
    }
    if (item == UI_ARCADE_DIVINATION) {
        display_line(x, y - 12, x - 7, y + 4, DISPLAY_YELLOW);
        display_line(x - 7, y + 4, x, y + 11, DISPLAY_YELLOW);
        display_line(x, y + 11, x + 7, y + 4, DISPLAY_YELLOW);
        display_line(x + 7, y + 4, x, y - 12, DISPLAY_YELLOW);
        display_fill_circle(x, y, 4, DISPLAY_PINK);
        display_fill_circle(x - 1, y - 1, 2, DISPLAY_WHITE);
        display_fill_circle(x + 8, y - 9, 2, DISPLAY_SKY);
        return;
    }
    if (item == UI_ARCADE_SURVIVOR) {
        display_fill_circle(x, y + 3, 8, DISPLAY_DARK_GREEN);
        display_fill_circle(x - 3, y, 2, DISPLAY_CORAL);
        display_fill_circle(x + 3, y, 2, DISPLAY_CORAL);
        display_line(x - 8, y + 7, x - 12, y + 13, DISPLAY_DARK_GREEN);
        display_line(x + 8, y + 7, x + 12, y + 13, DISPLAY_DARK_GREEN);
        display_line(x - 10, y - 9, x - 4, y - 3, DISPLAY_YELLOW);
        display_line(x + 10, y - 9, x + 4, y - 3, DISPLAY_YELLOW);
        return;
    }
    display_sprite(&g_sprites_arcade[item], x - 16, y - 16, 1);
}

void ui_draw_arcade(const ui_view_t *view)
{
    enum { VISIBLE_ARCADE_ROWS = 6 };
    uint8_t item_count = ui_arcade_supported_count();
    display_clear(DISPLAY_RGB565(255, 219, 124));
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text(8, 6, i18n_text(I18N_ARCADE), DISPLAY_YELLOW, 1);
    display_text_right(231, 6, i18n_text(I18N_PLAY), DISPLAY_WHITE, 1);

    static const uint16_t colors[UI_ARCADE_COUNT] = {
        DISPLAY_GREEN, DISPLAY_ORANGE, DISPLAY_CORAL, DISPLAY_PINK, DISPLAY_BLUE,
        DISPLAY_SKY, DISPLAY_MINT, DISPLAY_YELLOW, DISPLAY_CORAL, DISPLAY_PURPLE,
        DISPLAY_GREEN, DISPLAY_RGB565(190, 126, 62), DISPLAY_BLUE, DISPLAY_MINT,
        DISPLAY_ORANGE, DISPLAY_PURPLE, DISPLAY_SKY, DISPLAY_PINK,
        DISPLAY_DARK_GREEN,
    };
    int first = view->arcade_index < VISIBLE_ARCADE_ROWS / 2
                    ? 0 : view->arcade_index - VISIBLE_ARCADE_ROWS / 2;
    if (item_count <= VISIBLE_ARCADE_ROWS) {
        first = 0;
    } else if (first > item_count - VISIBLE_ARCADE_ROWS) {
        first = item_count - VISIBLE_ARCADE_ROWS;
    }
    for (int row = 0; row < VISIBLE_ARCADE_ROWS; ++row) {
        int visible = first + row;
        if (visible >= item_count) {
            break;
        }
        ui_arcade_item_t item =
            ui_arcade_supported_at((uint8_t)visible);
        int i = (int)item;
        int y = 34 + row * 29;
        bool selected = visible == view->arcade_index;
        bool unlocked = ui_arcade_unlocked(view->pet, item);
        if (selected) {
            ui_draw_focus_frame(18, y, 205, 25, view->now_ms);
        }
        display_round_rect(18, y, 205, 25, 6, selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_round_rect(22, y + 2, 21, 21, 4,
                           unlocked ? colors[i] : DISPLAY_GRAY);
        draw_arcade_icon(i, 32, y + 12);
        display_text(53, y + 4, ui_arcade_name(item),
                     !unlocked ? DISPLAY_GRAY :
                     selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
        if (!unlocked) {
            display_text_right(214, y + 4, i18n_text(I18N_LOCKED),
                               selected ? DISPLAY_YELLOW : DISPLAY_GRAY, 1);
        }
    }
    const char *hint =
        i18n_text(APP_COMPACT_INPUT ? I18N_ARCADE_HINT_COMPACT
                                    : I18N_ARCADE_HINT);
    if (view->pet->asleep) {
        hint = i18n_text(I18N_GOOD_NIGHT);
    } else if (view->pet->hygiene < 150) {
        hint = i18n_text(I18N_NEED_CLEAN);
    } else if (view->pet->hunger < 120) {
        hint = i18n_text(I18N_NEED_FOOD);
    } else if (view->pet->sick) {
        hint = i18n_text(I18N_SICK);
    } else if (!ui_arcade_unlocked(
                   view->pet,
                   ui_arcade_supported_at(view->arcade_index))) {
        hint = i18n_text(I18N_GROW_MORE);
    }
#if APP_GAME_TEST_UNLOCK
    hint = i18n_text(I18N_GAME_TEST_HINT);
#endif
    display_text_center(120, 216, hint, DISPLAY_NAVY, 1);
}

void ui_draw_egg_select(const ui_view_t *view)
{
    display_clear(DISPLAY_RGB565(118, 214, 255));
    for (int y = 42; y < 194; y += 25) {
        for (int x = 13 + (y % 50); x < 240; x += 31) {
            display_fill_rect(x, y, 2, 2, DISPLAY_WHITE);
        }
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text_center(120, 6, i18n_text(I18N_CHOOSE_EGG), DISPLAY_YELLOW, 1);

    const pet_path_t paths[3] = {PET_PATH_BALANCED, PET_PATH_CARING, PET_PATH_BATTLE};
    static const i18n_key_t names[3] = {
        I18N_EGG_BALANCED, I18N_EGG_CARING, I18N_EGG_BATTLE,
    };
    for (int i = 0; i < 3; ++i) {
        pet_state_t preview;
        pet_state_new(&preview, paths[i]);
        int x = 50 + i * 70;
        int lift = i == view->egg_index ? 7 : 0;
        ui_draw_egg(&preview, x, 145 - lift, view->now_ms + i * 220u);
        if (i == view->egg_index) {
            display_fill_rect(x - 24, 154, 48, 3, DISPLAY_NAVY);
            ui_draw_focus_frame(x - 32, 176, 64, 20, view->now_ms);
        }
        display_round_rect(x - 32, 176, 64, 20, 5,
                           i == view->egg_index ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_text_center(x, 178, i18n_text(names[i]),
                            i == view->egg_index ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
    }
    display_text_center(120, 207,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_EGG_SELECT_HINT_COMPACT
                                      : I18N_EGG_SELECT_HINT),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 225,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_A_HATCH_COMPACT
                                      : I18N_A_HATCH),
                        DISPLAY_NAVY, 1);
}

void ui_draw_confirm(const ui_view_t *view, i18n_key_t action_name)
{
    display_clear(DISPLAY_RGB565(255, 207, 133));
    display_text_center(120, 34, i18n_text(action_name), DISPLAY_NAVY, 1);
    display_text_center(120, 65, i18n_text(I18N_CONFIRM), DISPLAY_CORAL, 1);

    for (int i = 0; i < 2; ++i) {
        int x = i == 0 ? 29 : 131;
        bool selected = i == view->confirm_index;
        if (selected) {
            ui_draw_focus_frame(x, 103, 80, 33, view->now_ms);
        }
        display_round_rect(x, 103, 80, 33, 7, selected ? DISPLAY_NAVY : DISPLAY_WHITE);
        display_text_center(x + 40, 110,
                            i == 0 ? i18n_text(I18N_YES) : i18n_text(I18N_NO),
                            selected ? DISPLAY_YELLOW : DISPLAY_NAVY, 1);
    }
    display_text_center(120, 172,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_CONFIRM_HINT_COMPACT
                                      : I18N_CONFIRM_HINT),
                        DISPLAY_NAVY, 1);
}

static void draw_event_icon(world_event_type_t type, int x, int y, uint32_t now_ms)
{
    int bob = (int)(sinf(now_ms / 240.0f) * 3.0f);
    display_sprite(&g_sprites_event[type], x - 20, y - 20 + bob, 1);
}

void ui_draw_event(const ui_view_t *view)
{
    world_event_type_t type = (world_event_type_t)view->event_type;
    display_clear(DISPLAY_RGB565(30, 50, 91));
    for (int i = 0; i < 22; ++i) {
        int x = (i * 67 + (int)(view->now_ms / 80u)) % 240;
        int y = (i * 37 + (int)(view->now_ms / 130u)) % 210;
        display_fill_rect(x, y, (i % 3) + 1, (i % 3) + 1, DISPLAY_YELLOW);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text_center(120, 6, i18n_text(I18N_WORLD_EVENT), DISPLAY_YELLOW, 1);

    display_round_rect(10, 35, 220, 137, 9, DISPLAY_WHITE);
    display_round_rect(16, 41, 208, 125, 7, DISPLAY_RGB565(223, 243, 255));
    draw_event_icon(type, 120, 68, view->now_ms);
    display_text_center(120, 91, world_event_title(type), DISPLAY_NAVY, 1);
    display_text_center(120, 105, world_event_description(type), DISPLAY_NAVY, 1);
    pet_stage_t minimum_stage = world_event_min_stage(type);
    i18n_key_t stage_key =
        minimum_stage >= PET_STAGE_TEEN ? I18N_STAGE_TEEN :
        minimum_stage >= PET_STAGE_CHILD ? I18N_STAGE_CHILD : I18N_STAGE_BABY;
    char requirement[48];
    snprintf(requirement, sizeof(requirement), "%s+  %s",
             i18n_text(stage_key),
             event_outcome_name((uint8_t)world_event_outcome_for_type(type)));
    display_text_center(120, 143, requirement, DISPLAY_PURPLE, 1);

    for (int i = 0; i < 2; ++i) {
        int x = i == 0 ? 21 : 123;
        bool selected = i == view->event_choice;
        if (selected) {
            ui_draw_focus_frame(x, 180, 96, 28, view->now_ms);
        }
        display_round_rect(x, 180, 96, 28, 6, selected ? DISPLAY_YELLOW : DISPLAY_CORAL);
        display_text_center(x + 48, 184,
                            i == 0 ? i18n_text(I18N_ACCEPT) : i18n_text(I18N_REJECT),
                            selected ? DISPLAY_NAVY : DISPLAY_WHITE, 1);
    }

    int remaining = (int)(view->event_remaining_ms * 202u / 25000u);
    display_round_rect(19, 213, 202, 7, 3, DISPLAY_NAVY);
    display_fill_rect(21, 215, remaining, 3, DISPLAY_YELLOW);
    display_text_center(120, 224,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_EVENT_HINT_COMPACT
                                      : I18N_EVENT_HINT),
                        DISPLAY_WHITE, 1);
}

static const char *event_outcome_name(uint8_t outcome)
{
    static const i18n_key_t names[] = {
        I18N_UNKNOWN,
        I18N_DINO_DASH,
        I18N_TRAINING,
        I18N_BATTLE,
        I18N_MEMORY,
        I18N_RHYTHM,
        I18N_JUMP_PUZZLE,
        I18N_FISHING,
        I18N_TREASURE_DIG,
        I18N_EXPLORE,
        I18N_SNACK_CATCH,
        I18N_WORLD_BOSS,
    };
    return outcome < sizeof(names) / sizeof(names[0])
               ? i18n_text(names[outcome]) : i18n_text(I18N_UNKNOWN);
}

void ui_draw_event_result(const ui_view_t *view, bool accepted)
{
    world_event_type_t type = (world_event_type_t)view->event_type;
    display_clear(accepted ? DISPLAY_RGB565(85, 194, 179)
                           : DISPLAY_RGB565(96, 103, 130));
    for (int i = 0; i < 18; ++i) {
        int x = (i * 53 + (int)(view->now_ms / 80u)) % 240;
        int y = 35 + (i * 37 + (int)(view->now_ms / 120u)) % 185;
        display_fill_rect(x, y, 2, 2, DISPLAY_YELLOW);
    }
    display_fill_rect(0, 0, DISPLAY_WIDTH, HEADER_HEIGHT, DISPLAY_NAVY);
    display_text_center(120, 6, i18n_text(I18N_WORLD_EVENT), DISPLAY_YELLOW, 1);

    display_round_rect(10, 34, 220, 143, 9, DISPLAY_WHITE);
    display_round_rect(16, 40, 208, 131, 7,
                       accepted ? DISPLAY_RGB565(222, 250, 237)
                                : DISPLAY_LIGHT_GRAY);
    draw_event_icon(type, 120, 65, view->now_ms);
    display_text_center(120, 88, world_event_title(type), DISPLAY_NAVY, 1);
    display_text_center(120, 110, world_event_result_text(type, accepted),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 146,
                        i18n_text(accepted ? I18N_EVENT_ACCEPTED
                                           : I18N_EVENT_DECLINED),
                        accepted ? DISPLAY_DARK_GREEN : DISPLAY_CORAL, 1);
    if (accepted && view->event_outcome != WORLD_EVENT_OUTCOME_NONE) {
        display_round_rect(30, 158, 180, 17, 5, DISPLAY_NAVY);
        display_text_center(120, 159, event_outcome_name(view->event_outcome),
                            DISPLAY_YELLOW, 1);
    }

    display_text_center(120, 204,
                        i18n_text(accepted
                                      ? (APP_COMPACT_INPUT
                                             ? I18N_ARCADE_HINT_COMPACT
                                             : I18N_ARCADE_HINT)
                                      : (APP_COMPACT_INPUT
                                             ? I18N_CONTINUE_COMPACT
                                             : I18N_CONTINUE)),
                        DISPLAY_NAVY, 1);
    display_text_center(120, 225,
                        accepted ? i18n_text(I18N_EVENT_REWARD)
                                 : i18n_text(I18N_EVENT_DECLINED),
                        DISPLAY_NAVY, 1);
}

void ui_draw_toast(const char *text)
{
    ui_draw_toast_at_y(text, 62);
}
