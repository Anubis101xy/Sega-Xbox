/* In-game menu, drawn over a dimmed copy of the game picture on the
 * 640x480 RGB565 screen. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Takes the picture to draw the menu over (scaled as on the TV, dimmed). */
void overlay_capture(const uint16_t *pixels, int w, int h, int pitch_bytes, int picture, int handheld);
/* Draws a menu window: title, items (sel highlighted, -1 for none), a hint
 * line under them. */
void overlay_draw_menu(const char *title, const char *const *items, int count, int sel, const char *hint);
/* The finished screen, for plat_show(). */
const uint16_t *overlay_screen(void);

#ifdef __cplusplus
}
#endif
