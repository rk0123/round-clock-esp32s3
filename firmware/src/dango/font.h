#pragma once

#include <stdint.h>

typedef struct {
    uint32_t codepoint;
    uint8_t width;
    uint16_t rows[16];
} pixel_glyph16_t;

extern const pixel_glyph16_t g_font_cn[];
extern const unsigned int g_font_cn_count;

const pixel_glyph16_t *font_cn_find(uint32_t codepoint);
