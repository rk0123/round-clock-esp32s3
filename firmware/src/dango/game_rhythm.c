#include "game_rhythm.h"

#include <stdio.h>
#include <stdlib.h>

#include "audio.h"
#include "display.h"
#include "i18n.h"

#if APP_COMPACT_INPUT
#define LANE_COUNT     3
#define LANE_X         10
#define LANE_WIDTH     68
#define LANE_GAP       6
#else
#define LANE_COUNT     4
#define LANE_X         8
#define LANE_WIDTH     54
#define LANE_GAP       4
#endif
#define HIT_LINE_Y     188
#define RHYTHM_LEAD_IN_MS 3000u
#define RHYTHM_HIT_WINDOW_MS 220
#define RHYTHM_PERFECT_MS 80
#define RHYTHM_BASELINE_NOTE_COUNT 28u

enum {
    FEEDBACK_NONE = 0,
    FEEDBACK_PERFECT,
    FEEDBACK_GOOD,
    FEEDBACK_MISS,
};

static uint32_t rhythm_random(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static uint32_t rhythm_interval_ms(rhythm_game_t *game, int index)
{
    uint32_t min_interval =
        620u - (uint32_t)index * 340u / (RHYTHM_NOTE_COUNT - 1);
    uint32_t max_interval =
        820u - (uint32_t)index * 400u / (RHYTHM_NOTE_COUNT - 1);
    if (index >= RHYTHM_NOTE_COUNT * 2 / 3 && index % 8 == 7) {
        min_interval = 180u;
        max_interval = 280u;
    }
    return min_interval +
           rhythm_random(&game->seed) % (max_interval - min_interval + 1u);
}

void rhythm_game_start(rhythm_game_t *game, uint32_t best_score)
{
    if (game == NULL) {
        return;
    }
    *game = (rhythm_game_t){
        .best = best_score,
        .seed = 0x5248544Du + best_score,
    };
    uint32_t hit_time = RHYTHM_LEAD_IN_MS;
    for (int i = 0; i < RHYTHM_NOTE_COUNT; ++i) {
        hit_time += rhythm_interval_ms(game, i);
        game->notes[i].hit_time_ms = hit_time;
        game->notes[i].lane = rhythm_random(&game->seed) % LANE_COUNT;
        if (i > 1 && game->notes[i].lane == game->notes[i - 1].lane) {
            game->notes[i].lane = (game->notes[i].lane + 1u) % LANE_COUNT;
        }
    }
}

static void finish_rhythm(rhythm_game_t *game)
{
    game->complete = true;
    if (game->score > game->best) {
        game->best = game->score;
        game->new_best = true;
    }
}

void rhythm_game_update(rhythm_game_t *game, uint32_t elapsed_ms)
{
    if (game == NULL || game->paused || game->complete || game->exit_requested) {
        return;
    }
    game->elapsed_ms += elapsed_ms;
    if (game->feedback_ms > elapsed_ms) {
        game->feedback_ms -= elapsed_ms;
    } else {
        game->feedback_ms = 0;
        game->feedback = FEEDBACK_NONE;
    }

    for (int i = 0; i < RHYTHM_NOTE_COUNT; ++i) {
        rhythm_note_t *note = &game->notes[i];
        if (!note->judged &&
            game->elapsed_ms > note->hit_time_ms + RHYTHM_HIT_WINDOW_MS) {
            note->judged = 1;
            ++game->miss_count;
            game->combo = 0;
            game->feedback = FEEDBACK_MISS;
            game->feedback_ms = 450;
        }
    }

    uint32_t last_note = game->notes[RHYTHM_NOTE_COUNT - 1].hit_time_ms;
    if (game->elapsed_ms > last_note + 900u) {
        finish_rhythm(game);
    }
}

static int lane_for_key(input_key_t key)
{
    switch (key) {
    case INPUT_KEY_LEFT:
        return 0;
#if APP_COMPACT_INPUT
    case INPUT_KEY_RIGHT:
        return 1;
    case INPUT_KEY_A:
        return 2;
#else
    case INPUT_KEY_RIGHT:
        return 1;
    case INPUT_KEY_A:
        return 2;
    case INPUT_KEY_B:
        return 3;
#endif
    default:
        return -1;
    }
}

static uint16_t lane_tone_hz(int lane)
{
    static const uint16_t tones[] = {523, 659, 784, 1047};
    return tones[lane & 3];
}

bool rhythm_game_handle_key(rhythm_game_t *game, input_key_t key)
{
    if (game == NULL) {
        return false;
    }
    if (key == INPUT_KEY_MENU) {
        game->exit_requested = true;
        return true;
    }
    if (key == INPUT_KEY_START) {
        if (game->complete) {
            game->exit_requested = true;
        } else {
            game->paused = !game->paused;
        }
        return true;
    }
    if (key == INPUT_KEY_B && game->complete) {
        game->exit_requested = true;
        return true;
    }
    if (game->paused || game->complete) {
        return false;
    }

    int lane = lane_for_key(key);
    if (lane < 0) {
        return false;
    }
    int best_index = -1;
    int64_t best_distance = INT32_MAX;
    for (int i = 0; i < RHYTHM_NOTE_COUNT; ++i) {
        rhythm_note_t *note = &game->notes[i];
        if (note->judged || note->lane != lane) {
            continue;
        }
        int64_t distance = (int64_t)game->elapsed_ms - note->hit_time_ms;
        if (distance < 0) {
            distance = -distance;
        }
        if (distance < best_distance) {
            best_distance = distance;
            best_index = i;
        }
    }
    if (best_index < 0 || best_distance > RHYTHM_HIT_WINDOW_MS) {
        game->combo = 0;
        game->feedback = FEEDBACK_MISS;
        game->feedback_ms = 350;
        audio_play(AUDIO_FX_CANCEL);
        return true;
    }

    game->notes[best_index].judged = 1;
    bool perfect = best_distance <= RHYTHM_PERFECT_MS;
    if (perfect) {
        game->score += 1000u;
        ++game->perfect_count;
        game->feedback = FEEDBACK_PERFECT;
    } else {
        game->score += 500u;
        ++game->good_count;
        game->feedback = FEEDBACK_GOOD;
    }
    audio_play_tone(lane_tone_hz(lane), perfect ? 90u : 65u);
    ++game->combo;
    if (game->combo > game->max_combo) {
        game->max_combo = game->combo;
    }
    game->feedback_ms = 450;
    return true;
}

static uint16_t lane_color(int lane)
{
    static const uint16_t colors[] = {
        DISPLAY_PINK, DISPLAY_YELLOW, DISPLAY_GREEN, DISPLAY_BLUE,
    };
    return colors[lane % LANE_COUNT];
}

static const char *lane_label(int lane)
{
#if APP_COMPACT_INPUT
    static const char *const labels[] = {"<", ">", "确定"};
#else
    static const char *const labels[] = {"<", ">", "A", "B"};
#endif
    return labels[lane % LANE_COUNT];
}

void rhythm_game_draw(const rhythm_game_t *game, uint32_t now_ms)
{
    (void)now_ms;
    display_clear(DISPLAY_RGB565(38, 43, 72));
    display_fill_rect(0, 0, DISPLAY_WIDTH, 30, DISPLAY_NAVY);
    display_text(8, 7, i18n_text(I18N_RHYTHM), DISPLAY_YELLOW, 1);
    char info[40];
    snprintf(info, sizeof(info), "%s %lu  %s %u", i18n_text(I18N_GAME_SCORE),
             (unsigned long)game->score, i18n_text(I18N_COMBO), game->combo);
    display_text_right(232, 7, info, DISPLAY_WHITE, 1);

    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        int x = LANE_X + lane * (LANE_WIDTH + LANE_GAP);
        display_fill_rect(x, 32, LANE_WIDTH, 174,
                          lane % 2 == 0 ? DISPLAY_RGB565(48, 57, 92)
                                        : DISPLAY_RGB565(55, 65, 101));
        display_fill_rect(x + LANE_WIDTH - 1, 32, 1, 174, DISPLAY_RGB565(90, 102, 142));
        display_text_center(x + LANE_WIDTH / 2, HIT_LINE_Y + 11,
                            lane_label(lane), lane_color(lane), 1);
    }
    display_fill_rect(LANE_X, HIT_LINE_Y, LANE_X + LANE_COUNT * (LANE_WIDTH + LANE_GAP) - LANE_GAP,
                      3, DISPLAY_YELLOW);

    for (int i = 0; i < RHYTHM_NOTE_COUNT; ++i) {
        const rhythm_note_t *note = &game->notes[i];
        if (note->judged) {
            continue;
        }
        int64_t time_to_hit = (int64_t)note->hit_time_ms - game->elapsed_ms;
        int y = HIT_LINE_Y - (int)(time_to_hit * 0.055f);
        if (y < 34 || y > HIT_LINE_Y + 12) {
            continue;
        }
        int x = LANE_X + note->lane * (LANE_WIDTH + LANE_GAP) + 7;
        display_round_rect(x, y - 9, LANE_WIDTH - 14, 18, 4, lane_color(note->lane));
        display_fill_rect(x + 4, y - 5, LANE_WIDTH - 22, 2, DISPLAY_WHITE);
    }

    const char *feedback = "";
    uint16_t feedback_color = DISPLAY_WHITE;
    if (game->feedback == FEEDBACK_PERFECT) {
        feedback = i18n_text(I18N_PERFECT);
        feedback_color = DISPLAY_YELLOW;
    } else if (game->feedback == FEEDBACK_GOOD) {
        feedback = i18n_text(I18N_GOOD);
        feedback_color = DISPLAY_GREEN;
    } else if (game->feedback == FEEDBACK_MISS) {
        feedback = i18n_text(I18N_MISS);
        feedback_color = DISPLAY_CORAL;
    }
    if (feedback[0] != '\0') {
        display_text_center(120, 211, feedback, feedback_color, 1);
    }
    display_text_center(120, 226,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_RHYTHM_HINT_COMPACT
                                      : I18N_RHYTHM_HINT),
                        DISPLAY_LIGHT_GRAY, 1);

    if (game->paused && !game->complete) {
        display_fill_rect(40, 83, 160, 45, DISPLAY_NAVY);
        display_text_center(120, 98, i18n_text(I18N_GAME_PAUSED), DISPLAY_YELLOW, 1);
    }
    if (game->complete) {
        display_fill_rect(28, 68, 184, 96, DISPLAY_NAVY);
        display_text_center(120, 80, i18n_text(I18N_GAME_OVER), DISPLAY_CORAL, 1);
        snprintf(info, sizeof(info), "%s %lu  %s %u", i18n_text(I18N_GAME_SCORE),
                 (unsigned long)game->score, i18n_text(I18N_COMBO), game->max_combo);
        display_text_center(120, 103, info, DISPLAY_WHITE, 1);
        display_text_center(120, 125,
                            game->new_best ? i18n_text(I18N_NEW_BEST)
                                           : i18n_text(APP_COMPACT_INPUT
                                                           ? I18N_GAME_RETRY_COMPACT
                                                           : I18N_GAME_RETRY),
                            DISPLAY_GREEN, 1);
        display_text_center(
            120, 145,
            i18n_text(APP_COMPACT_INPUT ? I18N_GAME_EXIT_COMPACT
                                        : I18N_GAME_EXIT),
            DISPLAY_YELLOW, 1);
    }
}

game_result_t rhythm_game_result(const rhythm_game_t *game)
{
    int score = (int)game->score;
    uint32_t normalized_score =
        (uint32_t)((uint64_t)(uint32_t)score * RHYTHM_BASELINE_NOTE_COUNT /
                   RHYTHM_NOTE_COUNT);
    uint32_t normalized_combo =
        (uint32_t)game->max_combo * RHYTHM_BASELINE_NOTE_COUNT /
        RHYTHM_NOTE_COUNT;
    game_result_t result = {
        .score = score,
        .coins = normalized_score / 350,
        .happiness = 50 + normalized_combo * 4,
        .energy = -100,
        .strength = normalized_score / 250,
        .health = 5,
        .victory = game->miss_count < RHYTHM_NOTE_COUNT / 4,
    };
    return result;
}
