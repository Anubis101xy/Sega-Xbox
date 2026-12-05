#include "gfx.h"
#include "font8x8.h"
#include "art_wallpaper.h"
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

uint32_t gfx_fb[SCREEN_W * SCREEN_H];

/* ------------------------------------------------------------ background */

#define SKY_H (SCREEN_H - ART_H)        /* 120 lines of sky above the picture */
static uint32_t bg[SCREEN_W * SCREEN_H];
static bool have_bg;

static uint32_t rgb(int r, int g, int b) { return 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }

static uint32_t blend(uint32_t a, uint32_t b, int t, int n)
{
    uint32_t out = 0xFF000000u;
    for (int sh = 0; sh < 24; sh += 8) {
        int ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        out |= (uint32_t)(ca + (cb - ca) * t / n) << sh;
    }
    return out;
}

/* nxdk builds zlib with Z_SOLO, which has no default memory functions:
 * without these, inflateInit fails on the Xbox (it works on a PC) */
static voidpf z_alloc(voidpf opaque, uInt items, uInt size) { (void)opaque; return calloc(items, size); }
static void z_free(voidpf opaque, voidpf address) { (void)opaque; free(address); }

/* zlib's inflate (nxdk's zlib has no uncompress()) */
static bool unpack(uint8_t *out, size_t out_size, const uint8_t *in, size_t in_size)
{
    z_stream z;
    memset(&z, 0, sizeof z);
    z.zalloc = z_alloc;
    z.zfree = z_free;
    if (inflateInit(&z) != Z_OK) return false;
    z.next_in = (Bytef *)in;
    z.avail_in = (uInt)in_size;
    z.next_out = out;
    z.avail_out = (uInt)out_size;
    int ret = inflate(&z, Z_FINISH);
    bool ok = ret == Z_STREAM_END && z.total_out == out_size;
    inflateEnd(&z);
    return ok;
}

bool gfx_art_init(void)
{
    const size_t size = ART_W * ART_H * 3;
    uint8_t *rgb24 = malloc(size);
    if (!rgb24 || !unpack(rgb24, size, art_wallpaper_z, sizeof art_wallpaper_z)) {
        free(rgb24);
        return false;
    }
    /* the sky: each column carries on the colour at the picture's top edge
     * (smoothed across, so stars on the edge don't become streaks), so
     * there is no seam; plus a few stars */
    static int edge[ART_W][3];
    for (int x = 0; x < ART_W; x++)
        for (int k = 0; k < 3; k++) {
            int sum = 0;
            for (int y = 0; y < 4; y++) sum += rgb24[(y * ART_W + x) * 3 + k];
            edge[x][k] = sum / 4;
        }
    for (int x = 0; x < ART_W; x++) {
        int sum[3] = {0, 0, 0}, n = 0;
        for (int i = x - 24; i <= x + 24; i++) {
            if (i < 0 || i >= ART_W) continue;
            for (int k = 0; k < 3; k++) sum[k] += edge[i][k];
            n++;
        }
        uint32_t c = rgb(sum[0] / n, sum[1] / n, sum[2] / n);
        for (int y = 0; y < SKY_H; y++) bg[y * SCREEN_W + x] = c;
    }
    uint32_t seed = 0x5E6A;
    for (int i = 0; i < 70; i++) {
        seed = seed * 1103515245u + 12345u;
        int x = (seed >> 8) % SCREEN_W;
        seed = seed * 1103515245u + 12345u;
        int y = (seed >> 8) % (SKY_H - 2);
        seed = seed * 1103515245u + 12345u;
        int kind = (seed >> 8) % 10;
        uint32_t c = kind < 6 ? 0xFF6A7290u : kind < 8 ? 0xFFB8C4E0u : kind < 9 ? 0xFF5CC8D8u : 0xFFC8A050u;
        bg[y * SCREEN_W + x] = c;
        bg[(y + 1) * SCREEN_W + x] = c;      /* two lines: steady on an interlaced TV */
    }
    for (int y = 0; y < ART_H; y++) {
        const uint8_t *s = rgb24 + y * ART_W * 3;
        uint32_t *d = bg + (SKY_H + y) * SCREEN_W;
        for (int x = 0; x < ART_W; x++) d[x] = rgb(s[3 * x], s[3 * x + 1], s[3 * x + 2]);
    }
    free(rgb24);
    have_bg = true;
    return true;
}

void gfx_background(int bright)
{
    if (!have_bg) {
        for (int y = 0; y < SCREEN_H; y += 4)
            gfx_fill(0, y, SCREEN_W, 4, blend(COL_BG_TOP, COL_BG_BOT, y, SCREEN_H));
        return;
    }
    if (bright >= 256) {
        memcpy(gfx_fb, bg, sizeof gfx_fb);
        return;
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t c = bg[i];
        uint32_t rb = ((c & 0x00FF00FFu) * (uint32_t)bright >> 8) & 0x00FF00FFu;
        uint32_t g = ((c & 0x0000FF00u) * (uint32_t)bright >> 8) & 0x0000FF00u;
        gfx_fb[i] = 0xFF000000u | rb | g;
    }
}

/* ------------------------------------------------------------ fills */

static bool clip(int *x, int *y, int *w, int *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > SCREEN_W) *w = SCREEN_W - *x;
    if (*y + *h > SCREEN_H) *h = SCREEN_H - *y;
    return *w > 0 && *h > 0;
}

void gfx_fill(int x, int y, int w, int h, uint32_t col)
{
    if (!clip(&x, &y, &w, &h)) return;
    for (int j = 0; j < h; j++) {
        uint32_t *p = gfx_fb + (y + j) * SCREEN_W + x;
        for (int i = 0; i < w; i++) p[i] = col;
    }
}

void gfx_fill_alpha(int x, int y, int w, int h, uint32_t col, int alpha)
{
    if (alpha >= 256) { gfx_fill(x, y, w, h, col); return; }
    if (alpha <= 0 || !clip(&x, &y, &w, &h)) return;
    uint32_t crb = (col & 0x00FF00FFu) * (uint32_t)alpha, cg = (col & 0x0000FF00u) * (uint32_t)alpha;
    uint32_t keep = 256 - (uint32_t)alpha;
    for (int j = 0; j < h; j++) {
        uint32_t *p = gfx_fb + (y + j) * SCREEN_W + x;
        for (int i = 0; i < w; i++) {
            uint32_t d = p[i];
            uint32_t rb = (((d & 0x00FF00FFu) * keep + crb) >> 8) & 0x00FF00FFu;
            uint32_t g = (((d & 0x0000FF00u) * keep + cg) >> 8) & 0x0000FF00u;
            p[i] = 0xFF000000u | rb | g;
        }
    }
}

/* ------------------------------------------------------------ text */

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * FONT_W;
}

/* Each 8x8 font row is drawn ry times (2 for the normal 8x16 text), so text
 * stays steady on an interlaced TV. sx: how many times as wide. c1: colour
 * at the right end (shading across), or the same as c0. */
static int draw_text(int x, int y, const char *s, uint32_t c0, uint32_t c1, int max_w, int sx, int ry)
{
    int x0 = x, n = (int)strlen(s), i = 0;
    for (; *s; s++, i++) {
        if (max_w > 0 && x + FONT_W * sx > x0 + max_w) break;
        unsigned c = (unsigned char)*s;
        if (c < FONT_FIRST || c > 127) c = '?';
        uint32_t col = c0 == c1 || n < 2 ? c0 : blend(c0, c1, i, n - 1);
        const uint8_t *g = font8x8[c - FONT_FIRST];
        for (int row = 0; row < 8 * ry; row++) {
            int py = y + row;
            if (py < 0 || py >= SCREEN_H) continue;
            uint8_t bits = g[row / ry];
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

int gfx_text(int x, int y, const char *s, uint32_t col, int max_w) { return draw_text(x, y, s, col, col, max_w, 1, 2); }
int gfx_text_big(int x, int y, const char *s, uint32_t col) { return draw_text(x, y, s, col, col, 0, 2, 2); }

int gfx_text_large(int x, int y, const char *s, uint32_t c0, uint32_t c1, int sx, int ry)
{
    draw_text(x + sx, y + ry, s, 0xFF000000u, 0xFF000000u, 0, sx, ry);
    return draw_text(x, y, s, c0, c1, 0, sx, ry);
}

int gfx_text_shadow(int x, int y, const char *s, uint32_t col)
{
    draw_text(x + 1, y + 2, s, 0xFF000000u, 0xFF000000u, 0, 1, 2);
    return draw_text(x, y, s, col, col, 0, 1, 2);
}

void gfx_text_centred(int x0, int x1, int y, const char *s, uint32_t col)
{
    int w = gfx_text_width(s);
    if (w > x1 - x0) w = x1 - x0;
    gfx_text(x0 + (x1 - x0 - w) / 2, y, s, col, x1 - x0);
}

/* ------------------------------------------------------------ screens and panels */

void gfx_screen(const char *title, const char *version, const char *right)
{
    gfx_background(80);                     /* the wallpaper, dimmed */
    gfx_fill_alpha(0, 12, SCREEN_W, 32, COL_HEADER, 215);
    gfx_fill(0, 44, SCREEN_W, 2, COL_LINE);
    int w = gfx_text_large(32, 20, title, 0xFF4FE6FFu, COL_GOLD, 2, 2);
    if (version && *version) gfx_text(32 + w + 12, 20, version, COL_DIM, 0);
    if (right && *right) gfx_text(SCREEN_W - 32 - gfx_text_width(right), 20, right, COL_DIM, 0);
}

static void panel(int x0, int y0, int x1, int y1, const char *title, int alpha)
{
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    gfx_fill(x0, y0, w, 2, COL_EDGE);
    gfx_fill(x0, y1 - 1, w, 2, COL_EDGE);
    gfx_fill(x0, y0 + 2, 2, h - 4, COL_EDGE);
    gfx_fill(x1 - 1, y0 + 2, 2, h - 4, COL_EDGE);
    gfx_fill_alpha(x0 + 2, y0 + 2, w - 4, h - 4, COL_PANEL, alpha);
    if (title) {
        gfx_fill_alpha(x0 + 2, y0 + 2, w - 4, 18, COL_TITLE, alpha + (256 - alpha) / 2);
        gfx_text(x0 + 8, y0 + 3, title, COL_TEXT, w - 16);
    }
}

void gfx_panel(int x0, int y0, int x1, int y1, const char *title) { panel(x0, y0, x1, y1, title, 200); }
void gfx_dialog(int x0, int y0, int x1, int y1, const char *title) { panel(x0, y0, x1, y1, title, 256); }

int gfx_tag(int x, int y, const char *s, uint32_t bg_col, uint32_t fg)
{
    int w = gfx_text_width(s) + 8;
    gfx_fill(x, y, w, 16, bg_col);
    gfx_text(x + 4, y, s, fg, 0);
    return w;
}

void gfx_button(int x0, int y0, int x1, int y1, const char *label, bool selected)
{
    gfx_fill(x0, y0, x1 - x0 + 1, y1 - y0 + 1, selected ? COL_GOLD : COL_EDGE);
    gfx_fill(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, selected ? COL_GOLD : COL_PANEL);
    gfx_text_centred(x0, x1, y0 + (y1 - y0 + 1 - FONT_H) / 2, label, selected ? COL_BLACK : COL_TEXT);
}
