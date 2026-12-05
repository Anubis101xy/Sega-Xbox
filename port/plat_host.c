/* PC test version of the platform layer: no window, frames are saved as
 * PPM images and the sound as a WAV file. Used to check the core and glue
 * before they go to the Xbox.
 *
 * Environment:
 *   SEGA_DUMP=50,500       frame numbers to save as frame_NNNNN.ppm
 *   SEGA_FRAMES=600        quit (writing battery saves) after this many frames
 *   SEGA_OUT=/tmp/out      folder for the images and sound.wav
 *   SEGA_WAV=1             record the sound to sound.wav
 *   SEGA_PRESS=100:A,200:START   hold a pad button for 10 ticks from a tick (ticks
 *                          count game frames and in-game menu screens);
 *                          SEGA_HOLD=A,X keeps buttons held all the time
 *   SEGA_MENU_SHOT=40,50   ticks to save as menu_NNNNN.ppm (in the game menu)
 *   SEGA_REALTIME=1        run at the real speed instead of flat out */
#include "plat.h"
#include "screen.h"
#include "emu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>

static unsigned long frame, ticks;   /* ticks: game frames and menu screens */
static int host_pal;
static uint16_t fb[640 * 480];

void plat_video_start(int pal) { host_pal = pal; fprintf(stderr, "[host] video start, %s\n", pal ? "PAL 50" : "own"); }
void plat_video_set_pal(int pal) { host_pal = pal; }
int  plat_video_is_pal(void) { return host_pal; }
int  plat_video_pal_possible(void) { return 1; }
void plat_video_stop(void) {}

static int listed(const char *env, unsigned long n)
{
    const char *s = getenv(env);
    while (s && *s) {
        if (strtoul(s, NULL, 10) == n) return 1;
        s = strchr(s, ',');
        if (s) s++;
    }
    return 0;
}

static const char *out_dir(void) { return getenv("SEGA_OUT") ? getenv("SEGA_OUT") : "."; }

static void save_ppm(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", out_dir(), name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n640 480\n255\n");
    for (int i = 0; i < 640 * 480; i++) {
        uint16_t p = fb[i];
        unsigned char rgb[3] = {(unsigned char)(((p >> 11) & 31) << 3), (unsigned char)(((p >> 5) & 63) << 2),
                                (unsigned char)((p & 31) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    fprintf(stderr, "[host] saved %s\n", path);
}

static void frame_done(void)
{
    frame++;
    ticks++;
    if (listed("SEGA_DUMP", frame)) {
        char name[64];
        snprintf(name, sizeof name, "frame_%05lu.ppm", frame);
        save_ppm(name);
    }
    const char *max = getenv("SEGA_FRAMES");
    if (max && frame >= strtoul(max, NULL, 10)) {
        fprintf(stderr, "[host] stopping after %lu frames\n", frame);
        emu_quit();
    }
}

void plat_present(const uint16_t *pixels, int w, int h, int pitch, int picture, int handheld)
{
    screen_render((uint8_t *)fb, 640 * 2, pixels, w, h, pitch, picture, handheld);
    frame_done();
}

void plat_show(const uint16_t *screen)
{
    memcpy(fb, screen, sizeof fb);
    ticks++;
    if (listed("SEGA_MENU_SHOT", ticks)) {
        char name[64];
        snprintf(name, sizeof name, "menu_%05lu.ppm", ticks);
        save_ppm(name);
    }
}

/* ------------------------------------------------------------ sound: to a WAV file */

static FILE *wav;
static unsigned long wav_frames;

static void wav_header(void)
{
    uint32_t data = (uint32_t)wav_frames * 4;
    uint8_t h[44] = "RIFF....WAVEfmt ";
    uint32_t v;
    v = 36 + data; memcpy(h + 4, &v, 4);
    v = 16; memcpy(h + 16, &v, 4);
    uint16_t s = 1; memcpy(h + 20, &s, 2);       /* PCM */
    s = 2; memcpy(h + 22, &s, 2);                /* stereo */
    v = 48000; memcpy(h + 24, &v, 4);
    v = 48000 * 4; memcpy(h + 28, &v, 4);
    s = 4; memcpy(h + 32, &s, 2);
    s = 16; memcpy(h + 34, &s, 2);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &data, 4);
    fseek(wav, 0, SEEK_SET);
    fwrite(h, 1, 44, wav);
    fseek(wav, 0, SEEK_END);
}

int plat_audio_start(void)
{
    if (!getenv("SEGA_WAV")) return 0;
    char path[512];
    snprintf(path, sizeof path, "%s/sound.wav", out_dir());
    wav = fopen(path, "wb");
    if (!wav) return 0;
    wav_header();
    return 48000;
}

void plat_audio_push(const int16_t *lr, int frames)
{
    if (!wav) return;
    fwrite(lr, 4, frames, wav);
    wav_frames += frames;
}

/* a steady middle level: no waiting and no skipped frames */
int  plat_audio_queued(void) { return getenv("SEGA_SOUND_STUCK") ? 30000 : 1200; }
unsigned long plat_audio_taken(void) { return getenv("SEGA_SOUND_STUCK") ? 0 : wav_frames / 1024 + 1; }
void plat_audio_pause(int pause) { (void)pause; }

void plat_audio_stop(void)
{
    if (!wav) return;
    wav_header();
    fclose(wav);
    wav = NULL;
    fprintf(stderr, "[host] sound.wav: %lu frames\n", wav_frames);
}

/* ------------------------------------------------------------ pads */

static uint32_t button_bit(const char *name)
{
    static const struct { const char *n; uint32_t b; } names[] = {
        {"START", PAD_START}, {"BACK", PAD_BACK}, {"BLACK", PAD_BLACK}, {"WHITE", PAD_WHITE},
        {"UP", PAD_UP}, {"DOWN", PAD_DOWN}, {"LEFT", PAD_LEFT}, {"RIGHT", PAD_RIGHT},
        {"LSTICK", PAD_LSTICK}, {"A", PAD_A}, {"B", PAD_B}, {"X", PAD_X}, {"Y", PAD_Y},
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strncmp(name, names[i].n, strlen(names[i].n))) return names[i].b;
    return 0;
}

int plat_read_pads(plat_pad pads[4])
{
    memset(pads, 0, sizeof(plat_pad) * 4);
    pads[0].connected = 1;
    pads[0].port = 2;
    for (const char *s = getenv("SEGA_HOLD"); s && *s;) {
        pads[0].buttons |= button_bit(s);
        s = strchr(s, ',');
        if (s) s++;
    }
    for (const char *s = getenv("SEGA_PRESS"); s && *s;) {
        unsigned long at = strtoul(s, NULL, 10);
        const char *name = strchr(s, ':');
        if (!name) break;
        if (ticks >= at && ticks < at + 10) pads[0].buttons |= button_bit(name + 1);
        s = strchr(s, ',');
        if (s) s++;
    }
    return 1;
}

/* ------------------------------------------------------------ time, exit, log */

uint64_t plat_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000;
}

void plat_sleep_us(uint32_t us)
{
    if (getenv("SEGA_REALTIME")) usleep(us);
}

void plat_idle_ms(int ms)
{
    if (getenv("SEGA_REALTIME")) usleep(ms * 1000);
}

void plat_back_to_menu(void)
{
    fprintf(stderr, "[host] back to the game list\n");
    exit(0);
}

void plat_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[emu] ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

int plat_guarded(const char *where, plat_fn fn, void *arg, void (*crash_info)(void))
{
    (void)where; (void)crash_info;
    fn(arg);
    return 0;
}
