#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "input.h"

/* 单张节奏谱面的固定音符缓冲容量。 */
#define RHYTHM_NOTE_COUNT 96

typedef struct {
    uint32_t hit_time_ms;
    uint8_t lane;
    uint8_t judged;
} rhythm_note_t;

typedef struct {
    rhythm_note_t notes[RHYTHM_NOTE_COUNT];
    uint32_t elapsed_ms;
    uint32_t score;
    uint32_t best;
    uint32_t feedback_ms;
    uint16_t combo;
    uint16_t max_combo;
    uint16_t perfect_count;
    uint16_t good_count;
    uint16_t miss_count;
    uint32_t seed;
    uint8_t feedback;
    bool paused;
    bool complete;
    bool exit_requested;
    bool new_best;
} rhythm_game_t;

void rhythm_game_start(rhythm_game_t *game, uint32_t best_score);
void rhythm_game_update(rhythm_game_t *game, uint32_t elapsed_ms);
bool rhythm_game_handle_key(rhythm_game_t *game, input_key_t key);
void rhythm_game_draw(const rhythm_game_t *game, uint32_t now_ms);
game_result_t rhythm_game_result(const rhythm_game_t *game);
