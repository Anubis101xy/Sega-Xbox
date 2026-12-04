/* Puts a game picture on the 640x480 screen (RGB565), shared by the Xbox
 * and PC test builds.
 *
 * The Xbox sends 480 lines as two interlaced fields of 240. A game line
 * that landed on only one of them would flicker, so every line is shown at
 * least twice: 224 and 240-line pictures are line-doubled, the Game Gear's
 * 144 lines are tripled.
 *
 * Across, a TV picture (the default) fills the width like a real console
 * does, whether the game uses 256 or 320 pixels; "pixel perfect" makes
 * every pixel exactly two wide (a 256-pixel game is then narrower). The
 * Game Gear keeps square pixels. */
#include "screen.h"
#include <string.h>

#define SW 640
#define SH 480

static int layout(int w, int h, int picture, int handheld, int *x0, int *y0, int *ow, int *oh)
{
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    int fy = handheld ? SH / h : (h <= SH / 2 ? 2 : 1);
    if (fy < 1) fy = 1;
    int out_h = h * fy > SH ? SH : h * fy;
    int out_w;
    if (handheld) {
        out_w = w * fy;
    } else if (picture == SCREEN_PIC_PIXEL) {
        int fx = SW / w;
        out_w = w * (fx < 1 ? 1 : fx);
    } else {
        out_w = SW;
    }
    if (out_w > SW) out_w = SW;
    *ow = out_w;
    *oh = out_h;
    *x0 = (SW - out_w) / 2;
    *y0 = (SH - out_h) / 2;
    return fy;
}

void screen_layout(int w, int h, int picture, int handheld, int *x0, int *y0, int *ow, int *oh)
{
    layout(w, h, picture, handheld, x0, y0, ow, oh);
}

void screen_render(uint8_t *dst, int dst_pitch, const uint16_t *src, int w, int h, int pitch,
                   int picture, int handheld)
{
    static int xmap[SW], map_w = -1, map_out = -1;
    static uint16_t line[SW];
    int x0, y0, ow, oh;
    int fy = layout(w, h, picture, handheld, &x0, &y0, &ow, &oh);
    if (w < 1 || h < 1) return;

    if (map_w != w || map_out != ow) {
        for (int i = 0; i < ow; i++) xmap[i] = i * w / ow;
        map_w = w;
        map_out = ow;
    }
    int skip = h * fy > SH ? (h * fy - SH) / 2 : 0;   /* crop a picture taller than the screen */

    for (int y = 0; y < y0; y++) memset(dst + y * dst_pitch, 0, SW * 2);
    int last = -1;
    for (int oy = 0; oy < oh; oy++) {
        int sy = (oy + skip) / fy;
        if (sy >= h) sy = h - 1;
        if (sy != last) {
            const uint16_t *s = (const uint16_t *)((const uint8_t *)src + sy * pitch);
            if (ow == w * 2) {                       /* exactly double: pairs */
                uint32_t *d = (uint32_t *)line;
                for (int x = 0; x < w; x++) d[x] = s[x] * 0x00010001u;
            } else {
                for (int x = 0; x < ow; x++) line[x] = s[xmap[x]];
            }
            last = sy;
        }
        uint16_t *row = (uint16_t *)(dst + (y0 + oy) * dst_pitch);
        if (x0) {
            memset(row, 0, x0 * 2);
            memset(row + x0 + ow, 0, (SW - x0 - ow) * 2);
        }
        memcpy(row + x0, line, ow * 2);
    }
    for (int y = y0 + oh; y < SH; y++) memset(dst + y * dst_pitch, 0, SW * 2);
}
