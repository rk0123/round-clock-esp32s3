#include "app_game_catalog.h"

game_kind_t app_game_kind_for_arcade_item(ui_arcade_item_t item)
{
    switch (item) {
    case UI_ARCADE_DINO:
        return GAME_DINO;
    case UI_ARCADE_TRAIN:
        return GAME_TRAIN;
    case UI_ARCADE_BATTLE:
        return GAME_BATTLE;
    case UI_ARCADE_MEMORY:
        return GAME_MEMORY;
    case UI_ARCADE_RHYTHM:
        return GAME_RHYTHM;
    case UI_ARCADE_JUMP:
        return GAME_JUMP;
    case UI_ARCADE_FISH:
        return GAME_FISH;
    case UI_ARCADE_DIG:
        return GAME_DIG;
    case UI_ARCADE_SNACK:
        return GAME_SNACK;
    case UI_ARCADE_SIMON:
        return GAME_SIMON;
    case UI_ARCADE_EXPLORE:
        return GAME_EXPLORE;
    case UI_ARCADE_GOMOKU:
        return GAME_GOMOKU;
    case UI_ARCADE_RPG:
        return GAME_RPG;
    case UI_ARCADE_FARM:
        return GAME_NONE;
    case UI_ARCADE_PARKOUR:
        return GAME_PARKOUR;
    case UI_ARCADE_PINBALL:
        return GAME_PINBALL;
    case UI_ARCADE_FLAPPY:
        return GAME_FLAPPY;
    case UI_ARCADE_SURVIVOR:
        return GAME_SURVIVOR;
    case UI_ARCADE_DIVINATION:
        return GAME_NONE;
    default:
        return GAME_NONE;
    }
}

ui_arcade_item_t app_arcade_item_for_game_kind(game_kind_t kind)
{
    switch (kind) {
    case GAME_DINO:
        return UI_ARCADE_DINO;
    case GAME_TRAIN:
        return UI_ARCADE_TRAIN;
    case GAME_BATTLE:
        return UI_ARCADE_BATTLE;
    case GAME_MEMORY:
        return UI_ARCADE_MEMORY;
    case GAME_RHYTHM:
        return UI_ARCADE_RHYTHM;
    case GAME_JUMP:
        return UI_ARCADE_JUMP;
    case GAME_FISH:
        return UI_ARCADE_FISH;
    case GAME_DIG:
        return UI_ARCADE_DIG;
    case GAME_SNACK:
        return UI_ARCADE_SNACK;
    case GAME_SIMON:
        return UI_ARCADE_SIMON;
    case GAME_EXPLORE:
        return UI_ARCADE_EXPLORE;
    case GAME_GOMOKU:
        return UI_ARCADE_GOMOKU;
    case GAME_RPG:
        return UI_ARCADE_RPG;
    case GAME_PARKOUR:
        return UI_ARCADE_PARKOUR;
    case GAME_PINBALL:
        return UI_ARCADE_PINBALL;
    case GAME_FLAPPY:
        return UI_ARCADE_FLAPPY;
    case GAME_SURVIVOR:
        return UI_ARCADE_SURVIVOR;
    default:
        return UI_ARCADE_COUNT;
    }
}
