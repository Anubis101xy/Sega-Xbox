/* Interface between the game list and the Genesis Plus GX core. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define EMU_PATH 260

/* Launch data the emulator leaves for the game list when it goes back to
 * it, so the list knows it isn't a fresh start. */
#define EMU_RETURN_MARK "SEGAXBOX:RETURN"

typedef struct {
    char path[EMU_PATH];        /* the game: ROM, .zip, .cue, .iso or .chd */
    char name[96];              /* shown in the in-game menu; names save files */

    char bios_dir[EMU_PATH];    /* Master System / Game Gear BIOS (optional) */
    char cd_bios[3][EMU_PATH];  /* Mega-CD BIOS for USA, Europe, Japan ("" = none found) */
    char save_dir[EMU_PATH];    /* battery saves (.srm) and Mega-CD backup RAM (.brm) */
    char state_dir[EMU_PATH];   /* save states */

    int  region;                /* 0 automatic, 1 USA, 2 Europe, 3 Japan */
    int  pad;                   /* 0 automatic, 1 3-button, 2 6-button */
    int  no_sprite_limit;       /* 1: no sprites-per-line limit (less flicker) */

    /* Settings (sega-xbox.ini, some can be changed in the game menu) */
    int  picture;               /* SCREEN_PIC_TV or SCREEN_PIC_PIXEL */
    int  video_pal;             /* 1: PAL 50 Hz TV signal for PAL games, 2: try it (asks first) */
    int  no_sound;              /* 1: no sound (speed tests) */
    int  state_slot;            /* save state slot last used, 0-9 */

    /* Saves a setting in sega-xbox.ini (NULL in the PC test build) */
    void (*save_setting)(const char *key, const char *value);
} emu_config;

/* Runs the game. Returns only if it couldn't start, with the reason in why. */
void emu_run(const emu_config *cfg, char *why, int why_size);

/* Writes the battery saves and goes back to the game list. Does not return. */
void emu_quit(void);

#ifdef __cplusplus
}
#endif
