#include "gfx.h"
#include "font8x8.h"
#include <string.h>

uint32_t gfx_fb[SCREEN_W * SCREEN_H];

void gfx_fill(int x, int y, int w, int h, uint32_t col)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        uint32_t *p = gfx_fb + (y + j) * SCREEN_W + x;
        for (int i = 0; i < w; i++) p[i] = col;
    }
}

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * FONT_W;
}

/* Every row of the 8x8 font is drawn twice: 8x16 characters that stay
 * steady on an interlaced TV. sx: 1 normal, 2 double width. */
static int draw_text(int x, int y, const char *s, uint32_t col, int max_w, int sx)
{
    int x0 = x;
    for (; *s; s++) {
        if (max_w > 0 && x + FONT_W * sx > x0 + max_w) break;
        unsigned c = (unsigned char)*s;
        if (c < FONT_FIRST || c > 127) c = '?';
        const uint8_t *g = font8x8[c - FONT_FIRST];
        for (int row = 0; row < FONT_H; row++) {
            int py = y + row;
            if (py < 0 || py >= SCREEN_H) continue;
            uint8_t bits = g[row / 2];
            if (!bits) continue;
            uint32_t *p = gfx_fb + py * SCREEN_W;
            for (int b = 0; b < 8; b++) {
                if (!(bits & (1 << b))) continue;
                for (int k = 0; k < sx; k++) {
                    int px = x + b * sx + k;
                    if (px >= 0 && px < SCREEN_W) p[px] = col;
                }
            }
        }
        x += FONT_W * sx;
    }
    return x - x0;
}

int gfx_text(int x, int y, const char *s, uint32_t col, int max_w) { return draw_text(x, y, s, col, max_w, 1); }
int gfx_text_big(int x, int y, const char *s, uint32_t col) { return draw_text(x, y, s, col, 0, 2); }

void gfx_text_centred(int x0, int x1, int y, const char *s, uint32_t col)
{
    int w = gfx_text_width(s);
    if (w > x1 - x0) w = x1 - x0;
    gfx_text(x0 + (x1 - x0 - w) / 2, y, s, col, x1 - x0);
}

static uint32_t blend(uint32_t a, uint32_t b, int t, int n)
{
    uint32_t out = 0xFF000000u;
    for (int sh = 0; sh < 24; sh += 8) {
        int ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        out |= (uint32_t)(ca + (cb - ca) * t / n) << sh;
    }
    return out;
}

void gfx_screen(const char *title, const char *version, const char *right)
{
    for (int y = 0; y < SCREEN_H; y += 4)           /* background, top to bottom */
        gfx_fill(0, y, SCREEN_W, 4, blend(COL_BG_TOP, COL_BG_BOT, y, SCREEN_H));
    gfx_fill(0, 12, SCREEN_W, 32, COL_HEADER);
    gfx_fill(0, 44, SCREEN_W, 2, COL_LINE);
    int w = gfx_text_big(32, 20, title, COL_TEXT);
    if (version && *version) gfx_text(32 + w + 12, 20, version, COL_DIM, 0);
    if (right && *right) gfx_text(SCREEN_W - 32 - gfx_text_width(right), 20, right, COL_DIM, 0);
}

void gfx_panel(int x0, int y0, int x1, int y1, const char *title)
{
    gfx_fill(x0, y0, x1 - x0 + 1, y1 - y0 + 1, COL_EDGE);
    gfx_fill(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, COL_PANEL);
    if (title) {
        gfx_fill(x0 + 2, y0 + 2, x1 - x0 - 3, 18, COL_TITLE);
        gfx_text(x0 + 8, y0 + 3, title, COL_TEXT, x1 - x0 - 16);
    }
}

int gfx_tag(int x, int y, const char *s, uint32_t bg, uint32_t fg)
{
    int w = gfx_text_width(s) + 8;
    gfx_fill(x, y, w, 16, bg);
    gfx_text(x + 4, y, s, fg, 0);
    return w;
}

void gfx_button(int x0, int y0, int x1, int y1, const char *label, bool selected)
{
    gfx_fill(x0, y0, x1 - x0 + 1, y1 - y0 + 1, selected ? COL_GOLD : COL_EDGE);
    gfx_fill(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, selected ? COL_GOLD : COL_PANEL);
    gfx_text_centred(x0, x1, y0 + (y1 - y0 + 1 - FONT_H) / 2, label, selected ? COL_BLACK : COL_TEXT);
}
