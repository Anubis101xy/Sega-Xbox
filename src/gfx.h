/* Software drawing into a 640x480 ARGB buffer for the game list. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W 640
#define SCREEN_H 480

#define FONT_W 8
#define FONT_H 16

/* colours */
#define COL_BG_TOP   0xFF0C1838u
#define COL_BG_BOT   0xFF040914u
#define COL_HEADER   0xFF16358Au
#define COL_LINE     0xFF3A7BFFu
#define COL_PANEL    0xFF0E1D45u
#define COL_EDGE     0xFF2C4C9Cu
#define COL_TITLE    0xFF1C3C8Cu
#define COL_TEXT     0xFFFFFFFFu
#define COL_DIM      0xFF8FA3CFu
#define COL_GOLD     0xFFFFC21Au
#define COL_SEL      0xFF2F6BFFu
#define COL_BLACK    0xFF000000u
#define COL_WARN     0xFFFF8A5Au

extern uint32_t gfx_fb[SCREEN_W * SCREEN_H];

/* Unpacks the wallpaper (src/art_wallpaper.h). Call once at start-up;
 * without it the background is a plain gradient. */
bool gfx_art_init(void);
/* The background: the wallpaper at the bottom 360 lines, night sky with
 * stars above it, at brightness 0-256. */
void gfx_background(int bright);

void gfx_fill(int x, int y, int w, int h, uint32_t col);
/* Fills with a colour mixed over what is there: alpha 0 (none) - 256 (solid). */
void gfx_fill_alpha(int x, int y, int w, int h, uint32_t col, int alpha);
/* Draws text (8x16 characters) with a transparent background. Stops at
 * max_w pixels (max_w <= 0: no limit). Returns the width drawn. */
int  gfx_text(int x, int y, const char *s, uint32_t col, int max_w);
/* The same, twice as wide (16x16 characters). */
int  gfx_text_big(int x, int y, const char *s, uint32_t col);
/* Large text: sx times as wide, each font row ry lines high (ry 2 is the
 * normal 16), shading from c0 on the left to c1 on the right, with a
 * shadow. Returns the width. */
int  gfx_text_large(int x, int y, const char *s, uint32_t c0, uint32_t c1, int sx, int ry);
/* Normal text with a dark shadow, for text straight on the wallpaper. */
int  gfx_text_shadow(int x, int y, const char *s, uint32_t col);
int  gfx_text_width(const char *s);
/* Text centred between x0 and x1 */
void gfx_text_centred(int x0, int x1, int y, const char *s, uint32_t col);

/* The background with a header bar: title on the left, right text on the right. */
void gfx_screen(const char *title, const char *version, const char *right);
/* A panel with a title strip, the background showing faintly through.
 * The inside is x0+2..x1-2, y0+22..y1-2. */
void gfx_panel(int x0, int y0, int x1, int y1, const char *title);
/* The same, solid (message boxes over other panels). */
void gfx_dialog(int x0, int y0, int x1, int y1, const char *title);
/* A small coloured label, e.g. a system name. Returns its width. */
int  gfx_tag(int x, int y, const char *s, uint32_t bg, uint32_t fg);
/* A button: a box with centred text. */
void gfx_button(int x0, int y0, int x1, int y1, const char *label, bool selected);
