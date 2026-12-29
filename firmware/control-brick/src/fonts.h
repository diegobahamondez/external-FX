// Control brick: bitmap fonts for the display (generated into fonts.c by tools/make_fonts.py).

#ifndef FONTS_H
#define FONTS_H

#include <stdint.h>

typedef struct {
    uint32_t offset;  // into the font's bitmap, bytes
    uint8_t w, h;     // glyph box
    int8_t x_off;     // box position relative to the pen (left) and the line top
    int8_t y_off;
    uint8_t advance;
} font_glyph_t;

typedef struct {
    uint8_t first, count;  // contiguous character range
    uint8_t height;        // line height
    uint8_t ascent;
    const font_glyph_t *glyphs;
    const uint8_t *bits;   // 4-bit alpha, high nibble first, each glyph's rows packed
} font_t;

extern const font_t font_small;   // 15 px, menus and labels
extern const font_t font_medium;  // 21 px bold, names and values
extern const font_t font_big;     // 72 px bold, digits . - / only: the BPM

#endif
