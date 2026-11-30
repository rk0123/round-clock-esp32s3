#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

#define COOP_BREAKOUT_RALLY_TARGET 100u

#define COOP_BREAKOUT_INPUT_LEFT   0x01u
#define COOP_BREAKOUT_INPUT_RIGHT  0x02u
#define COOP_BREAKOUT_INPUT_ACTION 0x04u

#define COOP_BREAKOUT_FLAG_VICTORY 0x01u

typedef enum {
    COOP_BREAKOUT_PHASE_SERVE = 0,
    COOP_BREAKOUT_PHASE_RUNNING,
    COOP_BREAKOUT_PHASE_COMPLETE,
} coop_breakout_phase_t;

typedef struct __attribute__((packed)) {
    uint32_t score;
    int16_t paddle_x[2];
    int16_t ball_x;
    int16_t ball_y;
    int16_t ball_vx;
    int16_t ball_vy;
    uint16_t combo;
    uint8_t phase;
    uint8_t lives;
    uint8_t flags;
    uint8_t reserved;
} coop_breakout_snapshot_t;

typedef struct {
    float ball_x;
    float ball_y;
    float ball_vx;
    float ball_vy;
    float paddle_x[2];
    uint32_t score;
    uint32_t rng;
    uint32_t feedback_ms;
    uint16_t combo;
    uint8_t local_player;
    uint8_t lives;
    uint8_t phase;
    uint8_t last_hitter;
    uint8_t remote_input;
    bool authority;
    bool complete;
    bool victory;
    bool exit_requested;
} coop_breakout_game_t;

void coop_breakout_game_start(coop_breakout_game_t *game, uint32_t seed,
                              uint8_t local_player, bool authority);
void coop_breakout_game_update(coop_breakout_game_t *game,
                               uint32_t elapsed_ms, uint8_t input);
void coop_breakout_set_remote_paddle(coop_breakout_game_t *game, float x);
void coop_breakout_set_remote_input(coop_breakout_game_t *game, uint8_t input);
bool coop_breakout_export_snapshot(const coop_breakout_game_t *game,
                                   coop_breakout_snapshot_t *snapshot);
bool coop_breakout_apply_snapshot(coop_breakout_game_t *game,
                                  const coop_breakout_snapshot_t *snapshot);
bool coop_breakout_game_handle_key(coop_breakout_game_t *game,
                                   input_key_t key);
void coop_breakout_game_draw(const coop_breakout_game_t *game,
                             uint32_t now_ms);
game_result_t coop_breakout_game_result(const coop_breakout_game_t *game);
