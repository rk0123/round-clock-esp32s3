#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "sprites.h"

void ui_draw_poop_alert(const pet_state_t *pet, int pet_x, uint32_t now_ms)
{
    if (pet == NULL || pet->poops == 0 || (now_ms / 420u) % 2u != 0) {
        return;
    }
    int x = pet_x + 34;
    if (x < 25) {
        x = 25;
    } else if (x > 215) {
        x = 215;
    }
    int y = 91 + (int)((now_ms / 180u) % 2u);
    display_circle(x, y, 14, DISPLAY_ORANGE);
    display_fill_circle(x, y, 12, DISPLAY_WHITE);
    display_fill_circle(x - 9, y + 4, 5, DISPLAY_BROWN);
    display_fill_circle(x - 13, y, 3, DISPLAY_BROWN);
    display_fill_circle(x - 6, y - 1, 4, DISPLAY_BROWN);
    char count[8];
    snprintf(count, sizeof(count), "x%u", pet->poops > 9 ? 9u : pet->poops);
    display_text(x - 1, y - 7, count, DISPLAY_CORAL, 1);
}

void ui_draw_egg(const pet_state_t *pet, int x, int baseline, uint32_t now_ms)
{
    int bounce = (int)(sinf(now_ms / 260.0f) * 2.0f);
    uint8_t path = pet->path <= PET_PATH_BATTLE ? pet->path : PET_PATH_BALANCED;
    const sprite_image_t *sprite = &g_sprites_egg[path];
    int y = baseline - sprite->height + bounce;
    display_sprite(sprite, x - sprite->width / 2, y, 1);
    if (pet->hatch_progress > 650) {
        display_line(x - 6, y + 2, x, y + 13, DISPLAY_GRAY);
        display_line(x, y + 13, x - 4, y + 22, DISPLAY_GRAY);
        display_line(x, y + 13, x + 7, y + 17, DISPLAY_GRAY);
    }
}

static ui_pet_reaction_t interaction_reaction(pet_interaction_type_t type)
{
    switch (type) {
    case PET_INTERACTION_HEAD:
        return UI_PET_REACTION_HEAD;
    case PET_INTERACTION_CHIN:
        return UI_PET_REACTION_CHIN;
    case PET_INTERACTION_BELLY:
        return UI_PET_REACTION_BELLY;
    case PET_INTERACTION_TOY:
        return UI_PET_REACTION_TOY;
    case PET_INTERACTION_HUG:
        return UI_PET_REACTION_HUG;
    default:
        return UI_PET_REACTION_NONE;
    }
}

static void draw_content_eyes(int x, int y, uint8_t height_percent)
{
    int center_y = y + 34 * height_percent / 100;
    display_line(x - 10, center_y + 3, x - 7, center_y,
                 DISPLAY_NAVY);
    display_line(x - 7, center_y, x - 4, center_y + 3,
                 DISPLAY_NAVY);
    display_line(x + 4, center_y + 3, x + 7, center_y,
                 DISPLAY_NAVY);
    display_line(x + 7, center_y, x + 10, center_y + 3,
                 DISPLAY_NAVY);
}

static void draw_pet_eye_expression(const pet_state_t *pet, int x, int y,
                                    uint32_t now_ms, bool grumpy,
                                    bool sleeping_pose,
                                    ui_pet_reaction_t reaction,
                                    uint8_t height_percent)
{
    uint32_t blink_phase = now_ms % 4700u;
    uint8_t eye_height = 12;
    if (blink_phase < 55u) {
        eye_height = 8;
    } else if (blink_phase < 110u) {
        eye_height = 4;
    } else if (blink_phase < 165u) {
        eye_height = 1;
    }
    bool blink = eye_height < 12;
    int scaled_eye_height =
        (int)eye_height * height_percent / 100;
    if (scaled_eye_height < 1) {
        scaled_eye_height = 1;
    }
    bool frail = pet->frailty_seconds > 0;
    bool sick = pet->sick;
    bool happy = !frail && !sick && !blink && pet->happiness > 760 &&
                 now_ms % 9000u < 1250u;

    static const int8_t gaze_steps[] = {0, 0, 1, 2, 2, 1, 0, -1, -2, -2, -1, 0};
    int gaze_x = sleeping_pose
                     ? 0
                     : gaze_steps[(now_ms / 1150u) %
                                  (sizeof(gaze_steps) / sizeof(gaze_steps[0]))];
    int face_y = y + 35 * height_percent / 100;
    if (sleeping_pose) {
        int line_y = face_y;
        display_fill_rect(x - 9 + gaze_x, line_y, 6, 1, DISPLAY_NAVY);
        display_fill_rect(x + 4 + gaze_x, line_y, 6, 1, DISPLAY_NAVY);
    } else if (reaction == UI_PET_REACTION_HEAD ||
               reaction == UI_PET_REACTION_HUG) {
        draw_content_eyes(x, y, height_percent);
    } else if (reaction == UI_PET_REACTION_CHIN) {
        int eye_y = y + 34 * height_percent / 100;
        display_line(x - 10, eye_y, x - 4, eye_y + 2,
                     DISPLAY_NAVY);
        display_line(x + 4, eye_y + 2, x + 10, eye_y,
                     DISPLAY_NAVY);
    } else if (reaction == UI_PET_REACTION_BELLY) {
        int eye_y = y + 35 * height_percent / 100;
        display_line(x - 10, eye_y + 2, x - 6, eye_y - 1,
                     DISPLAY_NAVY);
        display_line(x - 6, eye_y - 1, x - 4, eye_y + 2,
                     DISPLAY_NAVY);
        display_line(x + 4, eye_y + 2, x + 6, eye_y - 1,
                     DISPLAY_NAVY);
        display_line(x + 6, eye_y - 1, x + 10, eye_y + 2,
                     DISPLAY_NAVY);
    } else if (reaction == UI_PET_REACTION_TOY) {
        int eye_y = y + 27 * height_percent / 100;
        int eye_height = 12 * height_percent / 100;
        if (eye_height < 6) {
            eye_height = 6;
        }
        display_fill_rect(x - 10, eye_y, 8, (uint8_t)eye_height,
                          DISPLAY_WHITE);
        display_fill_rect(x + 3, eye_y, 8, (uint8_t)eye_height,
                          DISPLAY_WHITE);
        display_fill_rect(x - 8 + gaze_x, eye_y + 3, 4,
                          (uint8_t)(eye_height - 5), DISPLAY_NAVY);
        display_fill_rect(x + 5 + gaze_x, eye_y + 3, 4,
                          (uint8_t)(eye_height - 5), DISPLAY_NAVY);
    } else if (sick) {
        int eye_y = y + 32 * height_percent / 100;
        display_fill_rect(x - 9 + gaze_x, eye_y, 6, 2, DISPLAY_NAVY);
        display_fill_rect(x + 4 + gaze_x, eye_y + 1, 6, 2, DISPLAY_NAVY);
        int drop_y = eye_y + 6 * height_percent / 100 +
                     (int)((now_ms / 520u) & 1u);
        display_fill_circle(x + 11 + gaze_x, drop_y, 2, DISPLAY_SKY);
        display_fill_circle(x + 11 + gaze_x, drop_y, 1, DISPLAY_WHITE);
    } else if (frail) {
        int eye_y = y + 32 * height_percent / 100;
        display_line(x - 10 + gaze_x, eye_y + 4, x - 4 + gaze_x,
                     eye_y, DISPLAY_NAVY);
        display_line(x + 4 + gaze_x, eye_y, x + 10 + gaze_x,
                     eye_y + 4, DISPLAY_NAVY);
    } else if (grumpy) {
        int eye_y = y + 33 * height_percent / 100;
        display_line(x - 10 + gaze_x, eye_y + 1, x - 5 + gaze_x,
                     eye_y + 3, DISPLAY_NAVY);
        display_line(x + 5 + gaze_x, eye_y + 3, x + 10 + gaze_x,
                     eye_y + 1, DISPLAY_NAVY);
    } else if (blink) {
        int bar_y = y + (28 + (12 - eye_height) / 2) *
                            height_percent / 100;
        display_fill_rect(x - 7 + gaze_x, bar_y, 2,
                          scaled_eye_height, DISPLAY_NAVY);
        display_fill_rect(x + 6 + gaze_x, bar_y, 2,
                          scaled_eye_height, DISPLAY_NAVY);
    } else if (happy) {
        draw_content_eyes(x, y, height_percent);
    } else {
        int bar_y = y + 28 * height_percent / 100;
        display_fill_rect(x - 7 + gaze_x, bar_y, 2,
                          scaled_eye_height, DISPLAY_NAVY);
        display_fill_rect(x + 6 + gaze_x, bar_y, 2,
                          scaled_eye_height, DISPLAY_NAVY);
    }
}

static void draw_pet_reaction_mouth(int x, int y, uint32_t now_ms,
                                    ui_pet_reaction_t reaction,
                                    uint8_t height_percent)
{
    int mouth_y = y + 49 * height_percent / 100;
    if (reaction == UI_PET_REACTION_HEAD) {
        display_line(x - 4, mouth_y, x, mouth_y + 2, DISPLAY_NAVY);
        display_line(x, mouth_y + 2, x + 4, mouth_y, DISPLAY_NAVY);
        display_fill_circle(x - 13, mouth_y - 2, 3, DISPLAY_CORAL);
        display_fill_circle(x + 13, mouth_y - 2, 3, DISPLAY_CORAL);
    } else if (reaction == UI_PET_REACTION_CHIN) {
        display_circle(x, mouth_y, 4, DISPLAY_NAVY);
        display_fill_circle(x, mouth_y, 2, DISPLAY_CORAL);
    } else if (reaction == UI_PET_REACTION_BELLY) {
        int mouth_height = 5 + (int)((now_ms / 90u) & 1u);
        display_fill_circle(x, mouth_y, 5, DISPLAY_NAVY);
        display_fill_rect(x - 4, mouth_y, 9, (uint8_t)mouth_height,
                          DISPLAY_CORAL);
        display_fill_circle(x - 14, mouth_y - 3, 3, DISPLAY_PINK);
        display_fill_circle(x + 14, mouth_y - 3, 3, DISPLAY_PINK);
    } else if (reaction == UI_PET_REACTION_TOY) {
        display_fill_circle(x, mouth_y, 5, DISPLAY_NAVY);
        display_fill_rect(x - 3, mouth_y + 1, 7, 3, DISPLAY_CORAL);
        display_fill_circle(x - 14, mouth_y - 2, 2, DISPLAY_CORAL);
        display_fill_circle(x + 14, mouth_y - 2, 2, DISPLAY_CORAL);
    } else if (reaction == UI_PET_REACTION_HUG) {
        display_line(x - 5, mouth_y, x, mouth_y + 2, DISPLAY_NAVY);
        display_line(x, mouth_y + 2, x + 5, mouth_y, DISPLAY_NAVY);
        display_fill_circle(x - 14, mouth_y - 3, 3, DISPLAY_PINK);
        display_fill_circle(x + 14, mouth_y - 3, 3, DISPLAY_PINK);
        ui_draw_heart(x + 23, y + 15 + (int)((now_ms / 180u) & 1u),
                   DISPLAY_CORAL);
    }
}

typedef struct {
    int8_t x_percent;
    int8_t y_percent;
    uint8_t appear_at;
} pet_dust_mote_t;

static const pet_dust_mote_t s_pet_dust_motes[] = {
    {-108, 48, 1},
    {108, 54, 18},
    {-92, 82, 35},
    {92, 88, 50},
    {-118, 16, 68},
    {114, 18, 84},
};

static uint16_t pet_dirt_color(uint8_t severity)
{
    if (severity < 30) {
        return DISPLAY_RGB565(222, 202, 168);
    }
    if (severity < 65) {
        return DISPLAY_RGB565(176, 148, 112);
    }
    return DISPLAY_RGB565(121, 96, 72);
}

static void draw_pet_stink_wisp(int x, int y, uint32_t now_ms, int offset)
{
    int sway = (int)((now_ms / 320u + (uint32_t)offset) % 3u) - 1;
    uint16_t color = DISPLAY_RGB565(117, 157, 101);
    display_line(x + sway, y + offset * 4, x + 2 + sway, y - 2 + offset * 4,
                 color);
    display_line(x + 2 + sway, y - 2 + offset * 4, x + sway,
                 y - 5 + offset * 4, color);
}

static void draw_pet_fly(int x, int y, uint32_t now_ms)
{
    int phase = (int)((now_ms / 180u) % 4u);
    int wing = phase & 1 ? 1 : 2;
    display_fill_rect(x, y, 2, 2, DISPLAY_NAVY);
    display_fill_rect(x - wing, y - 1, wing, 1, DISPLAY_LIGHT_GRAY);
    display_fill_rect(x + 2, y - 1, wing, 1, DISPLAY_LIGHT_GRAY);
}

static void draw_pet_clean_sparkle(int x, int center_y, int radius_x,
                                   int radius_y, uint32_t now_ms)
{
    if (now_ms % 7600u >= 480u) {
        return;
    }
    int left_x = x - radius_x - 3;
    int right_x = x + radius_x + 3;
    int sparkle_y = center_y + radius_y / 3;
    display_fill_rect(left_x - 1, sparkle_y, 3, 1, DISPLAY_WHITE);
    display_fill_rect(left_x, sparkle_y - 1, 1, 3, DISPLAY_MINT);
    display_fill_rect(right_x - 1, sparkle_y - 4, 3, 1, DISPLAY_WHITE);
    display_fill_rect(right_x, sparkle_y - 5, 1, 3, DISPLAY_MINT);
}

static void draw_pet_grime_edge(int x, int center_y, int radius_x,
                                int radius_y, uint8_t severity,
                                uint16_t color)
{
    static const uint8_t angles[8] = {90, 78, 102, 66, 114, 54, 126, 42};
    const float pi = 3.14159265f;
    int active = 1 + severity * 7 / 100;
    for (int i = 0; i < active; ++i) {
        float start_angle = (float)angles[i] * pi / 180.0f;
        float end_angle = start_angle + 10.0f * pi / 180.0f;
        int start_x =
            x + (int)(cosf(start_angle) * (float)(radius_x - 1));
        int start_y =
            center_y + (int)(sinf(start_angle) * (float)(radius_y - 1));
        int end_x = x + (int)(cosf(end_angle) * (float)(radius_x - 1));
        int end_y =
            center_y + (int)(sinf(end_angle) * (float)(radius_y - 1));
        display_line(start_x, start_y, end_x, end_y, color);
    }
}

static void draw_pet_dirt(int x, int y, uint8_t stage,
                          uint8_t height_percent, uint8_t severity,
                          uint32_t now_ms)
{
    if (stage > 3) {
        return;
    }
    static const int8_t body_center_y[4] = {35, 34, 34, 34};
    static const uint8_t body_radius_x[4] = {19, 25, 28, 30};
    static const uint8_t body_radius_y[4] = {16, 21, 23, 25};
    int center_x = x;
    int center_y = y + body_center_y[stage] * height_percent / 100;
    int radius_x = body_radius_x[stage];
    int radius_y = body_radius_y[stage] * height_percent / 100;
    if (severity == 0) {
        draw_pet_clean_sparkle(center_x, center_y, radius_x, radius_y, now_ms);
        return;
    }
    uint16_t color = pet_dirt_color(severity);
    draw_pet_grime_edge(center_x, center_y, radius_x, radius_y,
                        severity, color);

    for (size_t i = 0;
         i < sizeof(s_pet_dust_motes) / sizeof(s_pet_dust_motes[0]); ++i) {
        const pet_dust_mote_t *mote = &s_pet_dust_motes[i];
        if (severity < mote->appear_at) {
            continue;
        }
        int drift_x = (int)(sinf(
            (float)(now_ms + (uint32_t)i * 430u) / 360.0f) * 2.0f);
        int drift_y = (int)(cosf(
            (float)(now_ms + (uint32_t)i * 270u) / 410.0f) * 1.5f);
        int mote_x =
            center_x + (int)mote->x_percent * radius_x / 100 + drift_x;
        int mote_y =
            center_y + (int)mote->y_percent * radius_y / 100 + drift_y;
        display_fill_circle(mote_x, mote_y, severity >= 55 ? 2 : 1, color);
    }

    if (severity >= 80) {
        int wisp_x = x + body_radius_x[stage] + 4;
        int wisp_y = center_y - radius_y / 2;
        draw_pet_stink_wisp(wisp_x, wisp_y, now_ms, 0);
        draw_pet_stink_wisp(wisp_x + 3, wisp_y - 2, now_ms, 1);
    }
    if (severity >= 90) {
        int fly_x = x + radius_x + 8 +
                    (int)(sinf((float)now_ms / 280.0f) * 3.0f);
        int fly_y = center_y - radius_y / 2 +
                    (int)(cosf((float)now_ms / 340.0f) * 2.0f);
        draw_pet_fly(fly_x, fly_y, now_ms);
    }
}

static void draw_dino_pet(const pet_state_t *pet, const weapon_state_t *weapons,
                          int x, int baseline, uint32_t now_ms, bool grumpy,
                          bool bed_pose, bool sleeping_pose,
                          ui_pet_reaction_t reaction,
                          uint8_t height_percent, uint8_t dirt_percent)
{
    /* Shared pet renderer for expressions, equipment and weapon glow. */
    bool frail = pet->frailty_seconds > 0;
    uint32_t bounce_period = pet->happiness > 700 ? 230u : 430u;
    int bounce = sleeping_pose || bed_pose ? 0 :
                 frail || pet->sick ? 0 :
                 (int)((now_ms / bounce_period) % 3u);
    if (!sleeping_pose && !bed_pose && !frail && pet->happiness > 760 &&
        now_ms % 5200u < 520u) {
        bounce += 3;
    }
    if (!sleeping_pose && !bed_pose && pet->hunger < 260) {
        x += (now_ms / 110u) % 2u == 0 ? -1 : 1;
    }
    uint8_t path = pet->path <= PET_PATH_BATTLE ? pet->path : PET_PATH_BALANCED;
    uint8_t stage = pet->stage >= PET_STAGE_BABY && pet->stage <= PET_STAGE_ADULT
                        ? pet->stage - PET_STAGE_BABY : 0;
    const sprite_image_t *sprite = &g_sprites_dino[path][stage];
    int sprite_height = (int)sprite->height * height_percent / 100;
    int y = baseline - sprite_height + bounce;
    display_sprite_squashed(sprite, x - sprite->width / 2, y, 1,
                            height_percent);
    draw_pet_dirt(x, y, stage, height_percent, dirt_percent, now_ms);
    draw_pet_eye_expression(pet, x, y, now_ms, grumpy,
                            sleeping_pose, reaction, height_percent);
    draw_pet_reaction_mouth(x, y, now_ms, reaction, height_percent);
    if (grumpy && !sleeping_pose) {
        display_line(x + 21, y + 7, x + 25, y + 2, DISPLAY_ORANGE);
        display_line(x + 29, y + 5, x + 31, y, DISPLAY_ORANGE);
    }
    pet_weapon_t weapon = weapons != NULL
                              ? (pet_weapon_t)weapons->equipped
                              : PET_WEAPON_NONE;
    if (weapon > PET_WEAPON_NONE && weapon < PET_WEAPON_COUNT) {
        int weapon_x = x + 42;
        int weapon_y = y + 22 * height_percent / 100;
        ui_draw_weapon_glow(weapon_x, weapon_y, weapon, now_ms);
        ui_draw_weapon_icon(weapon, weapon_x, weapon_y);
    }
    static const uint8_t head_offsets[4] = {18, 13, 11, 9};
    int head_y = y + head_offsets[stage] * height_percent / 100;
    if (pet->accessories & 1) {
        int bow_x = x + 11;
        int bow_y = head_y + 2;
        display_fill_circle(bow_x - 5, bow_y, 5, DISPLAY_CORAL);
        display_fill_circle(bow_x + 5, bow_y, 5, DISPLAY_CORAL);
        display_fill_rect(bow_x - 1, bow_y - 1, 3, 4, DISPLAY_ORANGE);
    }
    if (pet->accessories & 2) {
        int crown_y = head_y - 2;
        display_fill_rect(x - 11, crown_y - 2, 23, 4, DISPLAY_YELLOW);
        display_line(x - 10, crown_y - 2, x - 6, crown_y - 9, DISPLAY_YELLOW);
        display_line(x - 5, crown_y - 2, x, crown_y - 10, DISPLAY_YELLOW);
        display_line(x + 1, crown_y - 2, x + 6, crown_y - 9, DISPLAY_YELLOW);
        display_line(x + 7, crown_y - 2, x + 11, crown_y - 7, DISPLAY_YELLOW);
        display_fill_circle(x, crown_y - 11, 2, DISPLAY_CORAL);
        display_fill_rect(x - 5, crown_y, 11, 2, DISPLAY_ORANGE);
    }
    if (sleeping_pose) {
        for (int i = 0; i < 3; ++i) {
            uint32_t step = (now_ms / 650u + (uint32_t)i * 2u) % 4u;
            display_text(x + 23 + (int)step * 5,
                         y + 1 - (int)step * 6,
                         "Z", step < 2u ? DISPLAY_SKY : DISPLAY_BLUE, 1);
        }
    } else if (pet_needs_attention(pet)) {
        display_round_rect(x + 24, y - 2, 20, 20, 5, DISPLAY_WHITE);
        display_text(x + 31, y - 1, "!", DISPLAY_CORAL, 1);
    }
    if (pet->sick) {
        display_fill_circle(x - 30, y + 12, 4, DISPLAY_SKY);
        display_fill_circle(x - 30, y + 12, 2, DISPLAY_WHITE);
        display_fill_circle(x - 25, y + 5, 2, DISPLAY_GREEN);
    } else if (frail && !sleeping_pose) {
        display_fill_circle(x - 30, y + 11, 4, DISPLAY_SKY);
        display_fill_circle(x - 30, y + 11, 2, DISPLAY_WHITE);
    } else if (!sleeping_pose && pet->happiness > 760 &&
               now_ms % 6000u < 650u) {
        ui_draw_heart(x + 31, y + 7, DISPLAY_CORAL);
        display_fill_circle(x + 39, y - 2, 2, DISPLAY_YELLOW);
    }
}

uint8_t ui_view_pet_dirt_percent(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return 0;
    }
    if (view->pet_dirt_override_active) {
        return view->pet_dirt_percent_override > 100
                   ? 100 : view->pet_dirt_percent_override;
    }
    return pet_dirt_percent(view->pet->hygiene);
}

void ui_draw_pet(const pet_state_t *pet, const weapon_state_t *weapons,
                 int x, int baseline, uint32_t now_ms, bool grumpy,
                 bool bed_pose, bool sleeping_pose,
                 ui_pet_reaction_t reaction,
                 uint8_t height_percent, uint8_t dirt_percent)
{
    if (pet->stage == PET_STAGE_EGG) {
        ui_draw_egg(pet, x, baseline, now_ms);
    } else {
        draw_dino_pet(pet, weapons, x, baseline, now_ms, grumpy,
                      bed_pose, sleeping_pose, reaction, height_percent,
                      dirt_percent);
    }
}

void ui_draw_pet_preview(const ui_view_t *view, int x, int baseline)
{
    ui_draw_pet_motion(view, x, baseline, 0, 0, 100);
}

void ui_draw_pet_motion(const ui_view_t *view, int x, int baseline,
                        int x_offset, int y_offset,
                        uint8_t height_percent)
{
    if (view == NULL || view->pet == NULL || height_percent == 0) {
        return;
    }
    ui_draw_pet(view->pet, view->weapons, x + x_offset, baseline + y_offset,
             view->now_ms, view->grumpy, false, view->pet->asleep,
             UI_PET_REACTION_NONE, height_percent,
             ui_view_pet_dirt_percent(view));
}

void ui_draw_pet_reaction(const ui_view_t *view, int x, int baseline,
                          pet_interaction_type_t type)
{
    if (view == NULL || view->pet == NULL ||
        type >= PET_INTERACTION_COUNT) {
        return;
    }
    int x_offset = 0;
    int y_offset = 0;
    uint8_t height_percent = 100;
    int wave = (int)(sinf((float)view->now_ms / 55.0f) * 2.0f);
    switch (type) {
    case PET_INTERACTION_HEAD:
        x_offset = wave;
        y_offset = 2;
        height_percent = 96;
        break;
    case PET_INTERACTION_CHIN:
        x_offset = wave / 2;
        y_offset = -(int)(fabsf(
            sinf((float)view->now_ms / 95.0f)) * 3.0f);
        break;
    case PET_INTERACTION_BELLY:
        x_offset = wave * 2;
        y_offset = 1;
        height_percent = (view->now_ms / 120u) & 1u ? 96 : 98;
        break;
    case PET_INTERACTION_TOY:
        x_offset = wave;
        y_offset = -(int)(fabsf(
            sinf((float)view->now_ms / 85.0f)) * 10.0f);
        height_percent = 101;
        break;
    case PET_INTERACTION_HUG:
        y_offset = 2;
        height_percent = (view->now_ms / 180u) & 1u ? 98 : 100;
        break;
    default:
        break;
    }
    ui_draw_pet(view->pet, view->weapons, x + x_offset,
             baseline + y_offset, view->now_ms, view->grumpy, false,
             view->pet->asleep, interaction_reaction(type),
             height_percent, ui_view_pet_dirt_percent(view));
}
