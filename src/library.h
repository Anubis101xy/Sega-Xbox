/* Settings file, game list and BIOS check. */
#pragma once
#include "util.h"

#define MAX_GAME_DIRS 8
#define MAX_GAMES     6000

typedef enum {
    SYS_MD,          /* Mega Drive / Genesis: .md .gen .bin .smd .mdx .68k */
    SYS_CD,          /* Mega-CD / Sega CD: .cue .iso .chd */
    SYS_SMS,         /* Master System: .sms */
    SYS_GG,          /* Game Gear: .gg */
    SYS_SG,          /* SG-1000 / SC-3000: .sg .sc */
    SYS_COUNT
} sys_t;

typedef struct {
    char     path[MAX_PATH];
    char     name[96];           /* file name without extension */
    uint32_t size;               /* bytes */
    uint8_t  sys;                /* sys_t */
    uint8_t  zipped;
} game_t;

typedef struct {
    int  ngame_dirs;
    char game_dirs[MAX_GAME_DIRS][MAX_PATH];
    char bios_dir[MAX_PATH];
    char save_dir[MAX_PATH];
    char state_dir[MAX_PATH];
    int  refresh;               /* 0 = automatic, 50 or 60 */
    int  picture;               /* picture=tv (0) or pixel (1) */
    int  video_pal;             /* video=pal50 (1), pal50try (2), own (0) */
    int  sound_off;             /* sound=off */
    int  state_slot;            /* state_slot= 0-9 */
    int  tab;                   /* tab= the system list shown last (-1 all) */
    char last_game[MAX_PATH];   /* last_game= the game started last */
} settings_t;

/* Mega-CD BIOS files found in the bios folder, by region */
enum { CD_USA, CD_EUROPE, CD_JAPAN };
extern char cd_bios[3][MAX_PATH];

extern settings_t settings;
extern game_t     games[MAX_GAMES];
extern int        ngames;
extern int        nsys[SYS_COUNT];      /* games per system */

/* Reads the settings file, writing a default one if it is missing. */
void settings_load(const char *path);
/* Sets key=value in the settings file, replacing the key's line or adding one. */
void settings_save_value(const char *key, const char *value);
/* Saves every setting the Settings screen can change. */
void settings_save_all(void);

/* Rescans the game folders; returns the number of games. */
int  library_scan_games(void);
/* Looks for BIOS files; returns how many Mega-CD BIOS regions were found. */
int  library_scan_bios(void);

const char *sys_name(int sys);       /* "Mega Drive" */
const char *sys_short(int sys);      /* "MD" */
uint32_t    sys_colour(int sys);
