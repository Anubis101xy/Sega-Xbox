#include "overlay.h"
#include "screen.h"
#include "../src/font8x8.h"
#include <string.h>

#define SW 640
#define SH 480

static uint16_t base[SW * SH], buf[SW * SH];

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
static const uint16_t C_PANEL = RGB565(0x10, 0x20, 0x4A), C_EDGE = RGB565(0x60, 0x80, 0xC0),
                      C_TITLE = RGB565(0x20, 0x50, 0xC0), C_WHITE = RGB565(0xFF, 0xFF, 0xFF),
                      C_SEL = RGB565(0xF0, 0xC0, 0x20), C_BLACK = RGB565(0x00, 0x00, 0x00),
                      C_DIM = RGB565(0xA0, 0xB0, 0xD0);

void overlay_capture(const uint16_t *pixels, int w, int h, int pitch_bytes, int picture, int handheld)
{
    screen_render((uint8_t *)base, SW * 2, pixels, w, h, pitch_bytes, picture, handheld);
    for (int i = 0; i < SW * SH; i++)        /* quarter brightness */
        base[i] = (uint16_t)((base[i] >> 2) & 0x39E7);
}

static void fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) buf[(y + j) * SW + x + i] = c;
}

/* 8x16 text: every font row twice, so it is steady on an interlaced TV */
static void text(int x, int y, const char *s, uint16_t c, int max_chars)
{
    for (int n = 0; *s && (max_chars <= 0 || n < max_chars); s++, n++) {
        unsigned ch = (unsigned char)*s;
        if (ch < FONT_FIRST || ch > 127) ch = '?';
        const uint8_t *g = font8x8[ch - FONT_FIRST];
        for (int row = 0; row < 16; row++) {
            uint8_t bits = g[row / 2];
            int py = y + row;
            if (py < 0 || py >= SH) continue;
            for (int b = 0; b < 8; b++) {
                int px = x + n * 8 + b;
                if ((bits & (1 << b)) && px >= 0 && px < SW) buf[py * SW + px] = c;
            }
        }
    }
}

void overlay_draw_menu(const char *title, const char *const *items, int count, int sel, const char *hint)
{
    memcpy(buf, base, sizeof buf);
    const int cols = 40, row_h = 20;
    int w = cols * 8 + 32, h = 28 + 10 + count * row_h + 10 + 22;
    int x0 = (SW - w) / 2, y0 = (SH - h) / 2;

    fill(x0 - 2, y0 - 2, w + 4, h + 4, C_EDGE);
    fill(x0, y0, w, h, C_PANEL);
    fill(x0, y0, w, 28, C_TITLE);
    text(x0 + 16, y0 + 6, title, C_WHITE, cols);

    int y = y0 + 28 + 10;
    for (int i = 0; i < count; i++, y += row_h) {
        if (i == sel) fill(x0 + 8, y, w - 16, row_h, C_SEL);
        text(x0 + 16, y + 2, items[i], i == sel ? C_BLACK : C_WHITE, cols);
    }
    if (hint) text(x0 + 16, y + 10, hint, C_DIM, cols);
}

const uint16_t *overlay_screen(void) { return buf; }
