#pragma once

#include "ui.h"

typedef enum {
    GAME_NONE = 0,
    GAME_DINO,
    GAME_TRAIN,
    GAME_BATTLE,
    GAME_MEMORY,
    GAME_RHYTHM,
    GAME_JUMP,
    GAME_FISH,
    GAME_DIG,
    GAME_SNACK,
    GAME_SIMON,
    GAME_EXPLORE,
    GAME_GOMOKU,
    GAME_WORLD_BOSS,
    GAME_RPG,
    GAME_PARKOUR,
    GAME_PINBALL,
    GAME_FLAPPY,
    GAME_SURVIVOR,
    GAME_COOP_BREAKOUT,
} game_kind_t;

game_kind_t app_game_kind_for_arcade_item(ui_arcade_item_t item);
ui_arcade_item_t app_arcade_item_for_game_kind(game_kind_t kind);
