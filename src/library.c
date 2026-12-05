#include "library.h"
#include "../port/zipinfo.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

settings_t settings;
game_t     games[MAX_GAMES];
int        ngames;
int        nsys[SYS_COUNT];
char       cd_bios[3][MAX_PATH];

/* ------------------------------------------------------------ systems */

const char *sys_name(int sys)
{
    static const char *n[SYS_COUNT] = {"Mega Drive", "Mega-CD", "Master System", "Game Gear", "SG-1000"};
    return sys >= 0 && sys < SYS_COUNT ? n[sys] : "All games";
}

const char *sys_short(int sys)
{
    static const char *n[SYS_COUNT] = {"MD", "CD", "SMS", "GG", "SG"};
    return sys >= 0 && sys < SYS_COUNT ? n[sys] : "";
}

uint32_t sys_colour(int sys)
{
    static const uint32_t c[SYS_COUNT] = {0xFFD83A3Au, 0xFF9A5BD6u, 0xFF1E9EC0u, 0xFF2FA85Au, 0xFF7C869Au};
    return sys >= 0 && sys < SYS_COUNT ? c[sys] : 0xFF404040u;
}

/* ------------------------------------------------------------ settings */

static const char default_settings[] =
    "; Sega Xbox settings\r\n"
    ";\r\n"
    "; games_dir = a folder to look for games in (up to 8 lines).\r\n"
    ";   Sub-folders are searched too, three levels deep.\r\n"
    ";   D: is the folder this program is in. E: and F: work as usual,\r\n"
    ";   e.g. games_dir=F:\\Roms\\Mega Drive\r\n"
    "; bios_dir  = Mega-CD BIOS files (any names, recognised by their contents),\r\n"
    ";             and the optional Master System / Game Gear BIOS.\r\n"
    "; save_dir  = battery saves (.srm) and Mega-CD backup RAM (.brm).\r\n"
    "; state_dir = save states (.st0-.st9).\r\n"
    "; refresh   = auto, 50 or 60 for the game list. auto uses 50 Hz on PAL consoles.\r\n"
    "; picture   = tv: the width of a real console's picture.\r\n"
    ";             pixel: every pixel the same size (256-pixel games are narrower).\r\n"
    "; video     = own: the console's own TV mode. pal50: PAL 50 Hz while a PAL\r\n"
    ";             game runs, also on an NTSC console (nothing is changed in the\r\n"
    ";             EEPROM). Set it in the game menu, which checks you can see it.\r\n"
    "; sound     = on or off.\r\n"
    ";\r\n"
    "; Most of this can be changed with Y (Settings) in the game list, and each\r\n"
    "; game's own options with X. Those are kept in the configs folder.\r\n"
    "\r\n"
    "games_dir=D:\\games\r\n"
    "bios_dir=D:\\bios\r\n"
    "save_dir=D:\\saves\r\n"
    "state_dir=D:\\states\r\n"
    "refresh=auto\r\n"
    "picture=tv\r\n"
    "video=own\r\n"
    "sound=on\r\n";

static const char *settings_path_used;

static void strip_slash(char *p)
{
    if (p[0] && p[1] == ':') p[0] = (char)toupper((unsigned char)p[0]);
    size_t n = strlen(p);
    while (n > 3 && (p[n - 1] == '\\' || p[n - 1] == '/')) p[--n] = 0;
}

void settings_load(const char *path)
{
    memset(&settings, 0, sizeof settings);
    settings.tab = -1;
    settings_path_used = path;
    FILE *f = fopen(path, "rb");
    if (!f) {
        log_printf("settings: %s not found, writing defaults", path);
        FILE *w = fopen(path, "wb");
        if (w) { fwrite(default_settings, 1, sizeof default_settings - 1, w); fclose(w); }
        f = fopen(path, "rb");
    }
    char line[512];
    while (f && fgets(line, sizeof line, f)) {
        trim(line);
        if (!line[0] || line[0] == ';' || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line, *val = eq + 1;
        trim(key); trim(val);
        if (!str_icmp(key, "games_dir") && settings.ngame_dirs < MAX_GAME_DIRS) {
            str_copy(settings.game_dirs[settings.ngame_dirs], MAX_PATH, val);
            strip_slash(settings.game_dirs[settings.ngame_dirs++]);
        } else if (!str_icmp(key, "bios_dir")) {
            str_copy(settings.bios_dir, MAX_PATH, val);
            strip_slash(settings.bios_dir);
        } else if (!str_icmp(key, "save_dir")) {
            str_copy(settings.save_dir, MAX_PATH, val);
            strip_slash(settings.save_dir);
        } else if (!str_icmp(key, "state_dir")) {
            str_copy(settings.state_dir, MAX_PATH, val);
            strip_slash(settings.state_dir);
        } else if (!str_icmp(key, "refresh")) {
            settings.refresh = atoi(val) == 50 ? 50 : atoi(val) == 60 ? 60 : 0;
        } else if (!str_icmp(key, "picture")) {
            settings.picture = !str_icmp(val, "pixel");
        } else if (!str_icmp(key, "video")) {
            settings.video_pal = !str_icmp(val, "pal50try") ? 2 : (!str_icmp(val, "pal50") || !str_icmp(val, "pal"));
        } else if (!str_icmp(key, "sound")) {
            settings.sound_off = !str_icmp(val, "off");
        } else if (!str_icmp(key, "state_slot")) {
            settings.state_slot = atoi(val);
        } else if (!str_icmp(key, "tab")) {
            settings.tab = atoi(val);
        } else if (!str_icmp(key, "last_game")) {
            str_copy(settings.last_game, MAX_PATH, val);
        }
    }
    if (f) fclose(f);
    if (!settings.ngame_dirs) {
        str_copy(settings.game_dirs[0], MAX_PATH, "D:\\games");
        settings.ngame_dirs = 1;
    }
    if (!settings.bios_dir[0]) str_copy(settings.bios_dir, MAX_PATH, "D:\\bios");
    if (!settings.save_dir[0]) str_copy(settings.save_dir, MAX_PATH, "D:\\saves");
    if (!settings.state_dir[0]) str_copy(settings.state_dir, MAX_PATH, "D:\\states");
    if (settings.state_slot < 0 || settings.state_slot > 9) settings.state_slot = 0;
    if (settings.tab < -1 || settings.tab >= SYS_COUNT) settings.tab = -1;
    for (int i = 0; i < settings.ngame_dirs; i++) log_printf("settings: games_dir=%s", settings.game_dirs[i]);
    log_printf("settings: bios_dir=%s save_dir=%s state_dir=%s", settings.bios_dir, settings.save_dir,
               settings.state_dir);
    log_printf("settings: refresh=%d picture=%s video=%s sound=%s", settings.refresh,
               settings.picture ? "pixel" : "tv", settings.video_pal ? "pal50" : "own",
               settings.sound_off ? "off" : "on");
}

void settings_save_value(const char *key, const char *value)
{
    const char *path = settings_path_used;
    if (!path) return;
    static char text[16384], out[16384 + 512];
    size_t n = 0, o = 0;
    FILE *f = fopen(path, "rb");
    if (f) { n = fread(text, 1, sizeof text - 1, f); fclose(f); }
    text[n] = 0;
    bool done = false;
    size_t klen = strlen(key);
    for (char *line = text; *line;) {
        char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line + 1) : strlen(line);
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        char *q = p + klen;
        while (*q == ' ' || *q == '\t') q++;
        if (!done && !str_icmp_n(p, key, klen) && *q == '=') {
            o += snprintf(out + o, sizeof out - o, "%s=%s\r\n", key, value);
            done = true;
        } else if (o + len < sizeof out) {
            memcpy(out + o, line, len);
            o += len;
        }
        line += len;
    }
    if (!done) {
        if (o && out[o - 1] != '\n') o += snprintf(out + o, sizeof out - o, "\r\n");
        o += snprintf(out + o, sizeof out - o, "%s=%s\r\n", key, value);
    }
    f = fopen(path, "wb");
    if (f) { fwrite(out, 1, o, f); fclose(f); }
    log_printf("settings: saved %s=%s", key, value);
}

void settings_save_all(void)
{
    settings_save_value("picture", settings.picture ? "pixel" : "tv");
    settings_save_value("video", settings.video_pal == 2 ? "pal50try" : settings.video_pal ? "pal50" : "own");
    settings_save_value("sound", settings.sound_off ? "off" : "on");
}

/* ------------------------------------------------------------ games */

static int sys_from_name(const char *n)
{
    static const struct { const char *ext; int sys; } map[] = {
        {".md", SYS_MD}, {".gen", SYS_MD}, {".bin", SYS_MD}, {".smd", SYS_MD}, {".mdx", SYS_MD}, {".68k", SYS_MD},
        {".sms", SYS_SMS}, {".gg", SYS_GG}, {".sg", SYS_SG}, {".sc", SYS_SG},
        {".cue", SYS_CD}, {".iso", SYS_CD}, {".chd", SYS_CD},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (ends_with_i(n, map[i].ext)) return map[i].sys;
    return -1;
}

/* the system of the game inside a .zip (-1: not a game) */
static int zip_sys(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    zip_entry z;
    int sys = zip_find(f, &z) ? sys_from_name(z.name) : -1;
    fclose(f);
    return sys == SYS_CD ? -1 : sys;      /* CD images in a zip can't be played */
}

static bool same_path(const char *a, const char *b)
{
    for (;; a++, b++) {
        char ca = (char)tolower((unsigned char)(*a == '/' ? '\\' : *a));
        char cb = (char)tolower((unsigned char)(*b == '/' ? '\\' : *b));
        if (ca != cb) return false;
        if (!ca) return true;
    }
}

/* Hides the track files a .cue in this folder points to (they are part of
 * the CD, not games of their own). Entries first..ngames-1 are this folder's. */
static void hide_cue_tracks(int first)
{
    for (int i = first; i < ngames; i++) {
        if (!ends_with_i(games[i].path, ".cue")) continue;
        FILE *f = fopen(games[i].path, "rb");
        if (!f) continue;
        char line[512];
        while (fgets(line, sizeof line, f)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            if (str_icmp_n(p, "FILE", 4) || (p[4] != ' ' && p[4] != '\t')) continue;
            p += 5;
            while (*p == ' ' || *p == '\t') p++;
            char name[256];
            size_t k = 0;
            if (*p == '"') {
                p++;
                while (*p && *p != '"' && k < sizeof name - 1) name[k++] = *p++;
            } else {
                while (*p && *p != ' ' && *p != '\t' && k < sizeof name - 1) name[k++] = *p++;
            }
            name[k] = 0;
            for (int j = first; j < ngames; j++) {
                if (j == i || games[j].sys == 0xFF) continue;
                const char *slash = strrchr(games[j].path, '\\');
                const char *file = slash ? slash + 1 : games[j].path;
                if (!str_icmp(file, name)) games[j].sys = 0xFF;
            }
        }
        fclose(f);
    }
    int o = first;                     /* drop the hidden ones */
    for (int i = first; i < ngames; i++)
        if (games[i].sys != 0xFF) games[o++] = games[i];
    ngames = o;
}

static void scan_dir(const char *dir, int depth)
{
    if (same_path(dir, settings.bios_dir)) return;
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        if (depth == 0) log_printf("scan: %s is empty or missing", dir);
        return;
    }
    static char subdirs[4][64][MAX_PATH];   /* walked after this folder's files */
    int nsub = 0, first = ngames;
    do {
        if (fd.cFileName[0] == '.') continue;
        char full[MAX_PATH];
        snprintf(full, sizeof full, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 3 && nsub < 64) str_copy(subdirs[depth][nsub++], MAX_PATH, full);
            continue;
        }
        int sys = sys_from_name(fd.cFileName), zipped = 0;
        if (sys < 0 && ends_with_i(fd.cFileName, ".zip")) {
            sys = zip_sys(full);
            zipped = 1;
        }
        if (sys < 0 || ngames >= MAX_GAMES) continue;
        game_t *g = &games[ngames++];
        memset(g, 0, sizeof *g);
        str_copy(g->path, sizeof g->path, full);
        str_copy(g->name, sizeof g->name, fd.cFileName);
        char *dot = strrchr(g->name, '.');
        if (dot && dot != g->name) *dot = 0;
        g->size = fd.nFileSizeLow;
        g->sys = (uint8_t)sys;
        g->zipped = (uint8_t)zipped;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    hide_cue_tracks(first);
    for (int i = 0; i < nsub; i++) scan_dir(subdirs[depth][i], depth + 1);
}

static int cmp_game(const void *a, const void *b)
{
    const game_t *x = a, *y = b;
    int c = str_icmp(x->name, y->name);
    return c ? c : (int)x->sys - (int)y->sys;
}

int library_scan_games(void)
{
    ngames = 0;
    for (int i = 0; i < settings.ngame_dirs; i++) {
        int before = ngames;
        scan_dir(settings.game_dirs[i], 0);
        log_printf("scan: %s: %d games", settings.game_dirs[i], ngames - before);
    }
    qsort(games, ngames, sizeof games[0], cmp_game);
    memset(nsys, 0, sizeof nsys);
    for (int i = 0; i < ngames; i++) nsys[games[i].sys]++;
    log_printf("scan: %d games (MD %d, CD %d, SMS %d, GG %d, SG %d)", ngames, nsys[SYS_MD], nsys[SYS_CD],
               nsys[SYS_SMS], nsys[SYS_GG], nsys[SYS_SG]);
    return ngames;
}

/* ------------------------------------------------------------ BIOS */

/* A Mega-CD BIOS is 128K with a Mega Drive header; the region letter is at
 * 0x1F0. Returns CD_USA, CD_EUROPE, CD_JAPAN or -1. */
static int cd_bios_region(const char *path, uint32_t size)
{
    if (size != 0x20000) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t h[0x200];
    size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n != sizeof h || memcmp(h + 0x100, "SEGA", 4)) return -1;
    char name[49];
    memcpy(name, h + 0x120, 48);
    name[48] = 0;
    if (!strstr(name, "BOOT") && !strstr(name, "CD")) return -1;
    switch (h[0x1F0]) {
    case 'U': return CD_USA;
    case 'E': return CD_EUROPE;
    case 'J': return CD_JAPAN;
    }
    return -1;
}

int library_scan_bios(void)
{
    static const char *standard[3] = {"bios_CD_U.bin", "bios_CD_E.bin", "bios_CD_J.bin"};
    for (int r = 0; r < 3; r++) cd_bios[r][0] = 0;
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof pattern, "%s\\*", settings.bios_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            char full[MAX_PATH];
            snprintf(full, sizeof full, "%s\\%s", settings.bios_dir, fd.cFileName);
            int r = -1;
            for (int k = 0; k < 3; k++) if (!str_icmp(fd.cFileName, standard[k])) r = k;
            bool named = r >= 0;
            if (r < 0) r = cd_bios_region(full, fd.nFileSizeLow);
            if (r < 0) continue;
            /* a file with the standard name wins over one found by contents */
            if (!cd_bios[r][0] || named) str_copy(cd_bios[r], MAX_PATH, full);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    } else {
        log_printf("bios: %s is empty or missing", settings.bios_dir);
    }
    int found = 0;
    static const char *region[3] = {"USA", "Europe", "Japan"};
    for (int r = 0; r < 3; r++) {
        if (cd_bios[r][0]) found++;
        log_printf("bios: Mega-CD %s: %s", region[r], cd_bios[r][0] ? cd_bios[r] : "not found");
    }
    return found;
}
