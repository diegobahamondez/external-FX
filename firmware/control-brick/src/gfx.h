// Control brick: drawing into band buffers that are then sent to the display.
//
// No frame buffer (it would take 150 kB of the RAM the master effect's delay lines need). A screen region is
// drawn into a band of at most DISP_W x GFX_BAND_H pixels and blitted by DMA while the next band is drawn
// (two bands). Taller regions are drawn band by band with the same drawing code: everything clips to the band.
// Coordinates are screen coordinates.

#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#include "display.h"
#include "fonts.h"

#define GFX_BAND_H 48

typedef struct {
    int x, y, w, h;  // the band on screen
    uint16_t *px;
} canvas_t;

typedef enum {
    ALIGN_LEFT = 0,
    ALIGN_CENTRE,
    ALIGN_RIGHT,
} gfx_align_t;

// draw(region) calls fn once per band of the rectangle; fn draws with screen coordinates
typedef void (*gfx_draw_fn)(canvas_t *c, void *arg);
void gfx_region(int x, int y, int w, int h, uint16_t bg, gfx_draw_fn fn, void *arg);

void gfx_fill(canvas_t *c, int x, int y, int w, int h, uint16_t colour);
void gfx_frame(canvas_t *c, int x, int y, int w, int h, int t, uint16_t colour);
int gfx_text_width(const font_t *f, const char *s);
// draws s with its top at y; x is the left, centre or right edge; returns the width
int gfx_text(canvas_t *c, const font_t *f, int x, int y, gfx_align_t align, const char *s, uint16_t fg, uint16_t bg);

#endif
