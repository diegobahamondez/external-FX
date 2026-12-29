// Control brick: the HS20S010B display module (ST7789V2, 240 x 320 IPS, SPI1) used in landscape, 320 x 240.

#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#define DISP_W 320
#define DISP_H 240

// RGB565, as the panel takes it (16-bit SPI frames, MSB first)
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

void display_init(bool rotate180);
void display_set_rotation(bool rotate180);
void display_backlight(uint8_t percent);

// Starts sending w x h pixels (row by row) to the rectangle at (x, y). Returns at once; the buffer must stay
// untouched until display_wait() (the next blit waits for the previous one itself).
void display_blit(int x, int y, int w, int h, const uint16_t *pixels);
void display_wait(void);

#endif
