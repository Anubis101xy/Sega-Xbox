/* What the emulator glue needs from the machine it runs on.
 * plat_xbox.c implements it for the Xbox, plat_host.c for a PC test build. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* ---- video: a 640x480 16-bit (RGB565) screen */

/* Switches to the emulator's 16-bit mode; pal: PAL 50 Hz output even on an
 * NTSC console (until the game list starts again). */
void plat_video_start(int pal);
void plat_video_set_pal(int pal);
int  plat_video_is_pal(void);
int  plat_video_pal_possible(void);
/* Shows one game frame of w x h pixels, scaled as screen.c describes. */
void plat_present(const uint16_t *pixels, int w, int h, int pitch_bytes, int picture, int handheld);
/* Shows a finished 640x480 screen (the in-game menu). */
void plat_show(const uint16_t *screen);
void plat_video_stop(void);

/* ---- sound: 48 kHz, 16-bit stereo */

/* Returns the sample rate (0 if there is no sound). */
int  plat_audio_start(void);
/* Adds frames (left/right pairs) to the queue; drops them if it is full. */
void plat_audio_push(const int16_t *lr, int frames);
/* Frames waiting to be played. */
int  plat_audio_queued(void);
/* How many times the sound chip has taken sound so far (0: not playing). */
unsigned long plat_audio_taken(void);
void plat_audio_pause(int pause);
/* Stops taking sound from the emulator, before going back to the game list. */
void plat_audio_stop(void);

/* ---- controllers */

enum {
    PAD_A = 1 << 0, PAD_B = 1 << 1, PAD_X = 1 << 2, PAD_Y = 1 << 3,
    PAD_BLACK = 1 << 4, PAD_WHITE = 1 << 5,
    PAD_START = 1 << 6, PAD_BACK = 1 << 7,
    PAD_LSTICK = 1 << 8, PAD_RSTICK = 1 << 9,
    PAD_UP = 1 << 10, PAD_DOWN = 1 << 11, PAD_LEFT = 1 << 12, PAD_RIGHT = 1 << 13,
};

typedef struct {
    int      connected;
    int      port;              /* 1-4 */
    uint32_t buttons;           /* PAD_* */
    int      lx, ly, rx, ry;    /* -32768..32767 */
    int      lt, rt;            /* 0..32767 */
} plat_pad;

/* Fills pads[0..3]; connected pads come first. Returns how many are connected. */
int  plat_read_pads(plat_pad pads[4]);

/* ---- time, exit, log */

uint64_t plat_time_us(void);
/* Waits exactly this long (sleeps, then waits out the last part). */
void plat_sleep_us(uint32_t us);
/* Gives the processor to other threads (the sound) for about ms. */
void plat_idle_ms(int ms);

/* Leaves the emulator and goes back to the game list. Does not return. */
void plat_back_to_menu(void);

void plat_log(const char *fmt, ...);

/* Runs fn(arg). If it crashes (bad memory access and so on), the crash is
 * written to the log, crash_info() is called to add the emulator's state,
 * and -1 is returned instead of the whole Xbox locking up. */
typedef void (*plat_fn)(void *arg);
int plat_guarded(const char *where, plat_fn fn, void *arg, void (*crash_info)(void));

#ifdef __cplusplus
}
#endif
