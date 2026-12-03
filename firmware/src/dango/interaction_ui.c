#include "ui.h"

#include <math.h>
#include <stdio.h>

#include "display.h"
#include "i18n.h"
#include "pet_interaction.h"

static void draw_heart(int x, int y, uint16_t color)
{
    display_fill_circle(x - 3, y, 3, color);
    display_fill_circle(x + 3, y, 3, color);
    display_line(x - 6, y + 1, x, y + 7, color);
    display_line(x + 6, y + 1, x, y + 7, color);
}

static void draw_sparkle(int x, int y, uint16_t color)
{
    display_line(x - 4, y, x + 4, y, color);
    display_line(x, y - 4, x, y + 4, color);
}

static void draw_interaction_hand(int x, int y, uint32_t now_ms)
{
    int sway = (int)(sinf((float)now_ms / 80.0f) * 7.0f);
    uint16_t skin = DISPLAY_RGB565(255, 211, 174);
    display_fill_rect(x - 9 + sway, y, 18, 10, skin);
    display_fill_rect(x - 12 + sway, y + 7, 24, 7, skin);
    for (int i = 0; i < 4; ++i) {
        display_fill_rect(x - 10 + sway + i * 5, y - 5 + (i & 1),
                          3, 9, skin);
    }
    display_fill_rect(x - 14 + sway, y + 14, 28, 7,
                      DISPLAY_BLUE);
}

void ui_draw_interaction(const ui_view_t *view)
{
    if (view == NULL || view->pet == NULL) {
        return;
    }
    static const i18n_key_t names[PET_INTERACTION_COUNT] = {
        I18N_INTERACT_HEAD, I18N_INTERACT_CHIN, I18N_INTERACT_BELLY,
        I18N_INTERACT_TOY, I18N_INTERACT_HUG,
    };
    static const i18n_key_t descriptions[PET_INTERACTION_COUNT] = {
        I18N_INTERACT_HEAD_DESC, I18N_INTERACT_CHIN_DESC,
        I18N_INTERACT_BELLY_DESC, I18N_INTERACT_TOY_DESC,
        I18N_INTERACT_HUG_DESC,
    };

    display_clear(DISPLAY_RGB565(255, 239, 211));
    display_fill_rect(0, 28, DISPLAY_WIDTH, 112,
                      DISPLAY_RGB565(194, 232, 255));
    for (int i = 0; i < 12; ++i) {
        int x = (i * 43 + (int)(view->now_ms / 130u)) % 240;
        int y = 35 + (i * 29) % 85;
        display_fill_rect(x, y, 2, 2,
                          i & 1 ? DISPLAY_WHITE : DISPLAY_YELLOW);
    }
    display_fill_rect(0, 28, DISPLAY_WIDTH, 28, DISPLAY_NAVY);
    display_text(8, 34, i18n_text(I18N_INTERACTION), DISPLAY_YELLOW, 1);
    char counter[16];
    if (view->interaction_combo > 0) {
        snprintf(counter, sizeof(counter), "%s x%u",
                 i18n_text(I18N_COMBO), view->interaction_combo);
        display_text_right(232, 34, counter, DISPLAY_MINT, 1);
    }

    bool animating =
        (int32_t)(view->interaction_anim_until - view->now_ms) > 0;
    bool success = view->interaction_result == PET_INTERACTION_OK;
    uint8_t anim_type =
        view->interaction_anim_type < PET_INTERACTION_COUNT
            ? view->interaction_anim_type : PET_INTERACTION_HEAD;
    if (animating && success) {
        ui_draw_pet_reaction(view, 120, 139,
                             (pet_interaction_type_t)anim_type);
    } else {
        ui_draw_pet_motion(view, 120, 139, 0, 0, 100);
    }

    if (animating && success) {
        uint32_t phase = view->now_ms / 90u;
        if (anim_type == PET_INTERACTION_HEAD) {
            draw_interaction_hand(120, 52, view->now_ms);
            for (int i = 0; i < 7; ++i) {
                int x = 78 + (int)((i * 19u + phase * 3u) % 84u);
                int y = 45 + (int)((i * 13u + phase) % 46u);
                draw_heart(x, y,
                           i & 1 ? DISPLAY_CORAL : DISPLAY_PINK);
            }
        } else if (anim_type == PET_INTERACTION_CHIN) {
            draw_interaction_hand(120, 112, view->now_ms);
            for (int i = 0; i < 4; ++i) {
                draw_heart(94 + i * 18,
                           72 - (int)((phase + (uint32_t)i * 4u) % 22u),
                           DISPLAY_PINK);
            }
        } else if (anim_type == PET_INTERACTION_BELLY) {
            for (int i = 0; i < 3; ++i) {
                display_circle(120, 108, 20 + i * 7,
                               i & 1 ? DISPLAY_YELLOW : DISPLAY_ORANGE);
            }
            draw_sparkle(92, 92, DISPLAY_YELLOW);
            draw_sparkle(148, 92, DISPLAY_MINT);
        } else if (anim_type == PET_INTERACTION_TOY) {
            int toy_x = 82 + (int)((view->now_ms / 8u) % 76u);
            int toy_y =
                87 - (int)(fabsf(sinf((float)view->now_ms / 95.0f)) *
                           28.0f);
            display_fill_circle(toy_x, toy_y, 7, DISPLAY_CORAL);
            display_fill_circle(toy_x - 2, toy_y - 2, 2, DISPLAY_WHITE);
            draw_sparkle(toy_x - 12, toy_y - 8, DISPLAY_YELLOW);
            draw_sparkle(toy_x + 12, toy_y + 7, DISPLAY_MINT);
        } else if (anim_type == PET_INTERACTION_HUG) {
            display_line(82, 104, 105, 120, DISPLAY_RGB565(255, 211, 174));
            display_line(158, 104, 135, 120,
                         DISPLAY_RGB565(255, 211, 174));
            display_fill_circle(105, 120, 5, DISPLAY_CORAL);
            display_fill_circle(135, 120, 5, DISPLAY_CORAL);
            for (int i = 0; i < 5; ++i) {
                int x = 88 + i * 16;
                int y = 82 - (int)((phase + (uint32_t)i * 5u) % 25u);
                draw_heart(x, y,
                           i & 1 ? DISPLAY_CORAL : DISPLAY_PINK);
            }
        }
    } else if (animating &&
               view->interaction_result ==
                   PET_INTERACTION_OVERSTIMULATED) {
        for (int i = 0; i < 3; ++i) {
            display_circle(120, 92, 34 + i * 5, DISPLAY_ORANGE);
        }
    }

    uint8_t selected = view->interaction_index < PET_INTERACTION_COUNT
                           ? view->interaction_index : 0;
    int card_y = 145;
    display_round_rect(12, card_y, 216, 31, 6, DISPLAY_WHITE);
    display_rect(14, card_y + 2, 212, 27, DISPLAY_NAVY);
    snprintf(counter, sizeof(counter), "^  %s  v",
             i18n_text(names[selected]));
    display_text_center(120, card_y + 7, counter,
                        DISPLAY_PURPLE, 1);

    display_round_rect(18, 181, 204, 28, 5, DISPLAY_CREAM);
    if (view->toast != NULL && view->toast[0] != '\0') {
        uint16_t result_color =
            view->interaction_result == PET_INTERACTION_OK
                ? DISPLAY_DARK_GREEN : DISPLAY_CORAL;
        display_text_center(120, 187, view->toast, result_color, 1);
    } else {
        display_text_center(120, 187, i18n_text(descriptions[selected]),
                            DISPLAY_NAVY, 1);
    }
    display_text_center(120, 217,
                        i18n_text(APP_COMPACT_INPUT
                                      ? I18N_INTERACT_HINT_COMPACT
                                      : I18N_INTERACT_HINT),
                        DISPLAY_NAVY, 1);
}
