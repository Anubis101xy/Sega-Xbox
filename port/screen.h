#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SCREEN_PIC_TV    0   /* the width of a TV picture, like the real console */
#define SCREEN_PIC_PIXEL 1   /* every pixel the same size (narrower for 256-pixel games) */

/* Draws a w x h game picture (RGB565, pitch in bytes) onto a 640x480
 * RGB565 screen (dst_pitch in bytes), centred, with black around it.
 * handheld: a Game Gear picture, shown with square pixels. */
void screen_render(uint8_t *dst, int dst_pitch, const uint16_t *src, int w, int h, int pitch,
                   int picture, int handheld);

/* Where screen_render puts a picture: x0, y0, width, height on the screen. */
void screen_layout(int w, int h, int picture, int handheld, int *x0, int *y0, int *ow, int *oh);

#ifdef __cplusplus
}
#endif
