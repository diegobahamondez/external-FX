// Control brick: band drawing. See gfx.h.

#include "gfx.h"

static uint16_t band[2][DISP_W * GFX_BAND_H];
static int next_band;

void gfx_region(int x, int y, int w, int h, uint16_t bg, gfx_draw_fn fn, void *arg) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (x + w > DISP_W) {
        w = DISP_W - x;
    }
    for (int top = y; top < y + h; top += GFX_BAND_H) {
        int bh = y + h - top < GFX_BAND_H ? y + h - top : GFX_BAND_H;
        canvas_t c = {x, top, w, bh, band[next_band]};
        // this band was last sent two blits ago: display_blit() below waits for the one in between
        for (int i = 0; i < w * bh; i++) {
            c.px[i] = bg;
        }
        fn(&c, arg);
        display_blit(x, top, w, bh, c.px);  // waits for the blit before, then starts this one
        next_band ^= 1;
    }
}

void gfx_fill(canvas_t *c, int x, int y, int w, int h, uint16_t colour) {
    int x0 = x > c->x ? x : c->x;
    int y0 = y > c->y ? y : c->y;
    int x1 = x + w < c->x + c->w ? x + w : c->x + c->w;
    int y1 = y + h < c->y + c->h ? y + h : c->y + c->h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = c->px + (yy - c->y) * c->w;
        for (int xx = x0; xx < x1; xx++) {
            row[xx - c->x] = colour;
        }
    }
}

void gfx_frame(canvas_t *c, int x, int y, int w, int h, int t, uint16_t colour) {
    gfx_fill(c, x, y, w, t, colour);
    gfx_fill(c, x, y + h - t, w, t, colour);
    gfx_fill(c, x, y, t, h, colour);
    gfx_fill(c, x + w - t, y, t, h, colour);
}

static const font_glyph_t *glyph(const font_t *f, char ch) {
    unsigned i = (unsigned)(uint8_t)ch - f->first;
    if (i >= f->count) {
        i = (unsigned)('?' - f->first);
        if (i >= f->count) {
            return 0;
        }
    }
    return &f->glyphs[i];
}

int gfx_text_width(const font_t *f, const char *s) {
    int w = 0;
    for (; *s; s++) {
        const font_glyph_t *g = glyph(f, *s);
        if (g) {
            w += g->advance;
        }
    }
    return w;
}

// fg over bg by a 4-bit alpha, per RGB565 channel
static inline uint16_t blend(uint16_t fg, uint16_t bg, uint32_t a) {
    if (a == 0) {
        return bg;
    }
    if (a == 15) {
        return fg;
    }
    uint32_t r = (((fg >> 11) & 31) * a + ((bg >> 11) & 31) * (15 - a)) / 15;
    uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (15 - a)) / 15;
    uint32_t b = ((fg & 31) * a + (bg & 31) * (15 - a)) / 15;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

int gfx_text(canvas_t *c, const font_t *f, int x, int y, gfx_align_t align, const char *s, uint16_t fg, uint16_t bg) {
    int w = gfx_text_width(f, s);
    if (align == ALIGN_CENTRE) {
        x -= w / 2;
    } else if (align == ALIGN_RIGHT) {
        x -= w;
    }
    if (y >= c->y + c->h || y + f->height <= c->y) {
        return w;  // nothing of this line in the band
    }
    int pen = x;
    for (; *s; s++) {
        const font_glyph_t *g = glyph(f, *s);
        if (!g) {
            continue;
        }
        int gx = pen + g->x_off;
        int gy = y + g->y_off;
        const uint8_t *bits = f->bits + g->offset;
        for (int row = 0; row < g->h; row++) {
            int sy = gy + row;
            if (sy < c->y || sy >= c->y + c->h) {
                continue;
            }
            uint16_t *dst = c->px + (sy - c->y) * c->w;
            for (int col = 0; col < g->w; col++) {
                int sx = gx + col;
                if (sx < c->x || sx >= c->x + c->w) {
                    continue;
                }
                int n = row * g->w + col;
                uint32_t a = (n & 1) ? (bits[n >> 1] & 0x0F) : (bits[n >> 1] >> 4);
                if (a) {
                    dst[sx - c->x] = blend(fg, bg, a);
                }
            }
        }
        pen += g->advance;
    }
    return w;
}
