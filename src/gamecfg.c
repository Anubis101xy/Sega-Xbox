/* Per-game options: D:\configs\<name>_<crc>.cfg, key=value lines.
 * The Xbox file system allows 42-character names, so the file name is the
 * start of the game's name plus a checksum of its path. */
#include "gamecfg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef NXDK
#include <windows.h>
#define CONFIG_DIR "D:\\configs"
#else
#include <sys/stat.h>
#define CONFIG_DIR "configs"
#endif

void gamecfg_defaults(game_cfg_t *c)
{
    memset(c, 0, sizeof *c);
}

bool gamecfg_is_auto(const game_cfg_t *c)
{
    game_cfg_t d;
    gamecfg_defaults(&d);
    return !memcmp(&d, c, sizeof d);
}

static void cfg_path(const game_t *g, char *out, size_t n)
{
    char base[32];
    size_t k = 0;
    for (const char *s = g->name; *s && k < 26; s++)
        base[k++] = isalnum((unsigned char)*s) ? *s : '_';
    base[k] = 0;
    uint32_t crc = crc32_update(0, g->path, strlen(g->path));
    snprintf(out, n, "%s\\%s_%08X.cfg", CONFIG_DIR, base, (unsigned)crc);
}

void gamecfg_load(const game_t *g, game_cfg_t *c)
{
    gamecfg_defaults(c);
    char path[MAX_PATH], line[400];
    cfg_path(g, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line, *val = eq + 1;
        trim(key);
        trim(val);
        int n = atoi(val);
        if (!str_icmp(key, "region") && n >= 0 && n <= 3) c->region = n;
        else if (!str_icmp(key, "pad") && n >= 0 && n <= 2) c->pad = n;
        else if (!str_icmp(key, "less_flicker")) c->no_sprite_limit = n != 0;
    }
    fclose(f);
}

void gamecfg_save(const game_t *g, const game_cfg_t *c)
{
    char path[MAX_PATH];
    cfg_path(g, path, sizeof path);
    if (gamecfg_is_auto(c)) {
        remove(path);
        log_printf("game options: %s back to automatic", g->name);
        return;
    }
#ifdef NXDK
    CreateDirectoryA(CONFIG_DIR, NULL);
#else
    mkdir(CONFIG_DIR, 0755);
#endif
    FILE *f = fopen(path, "wb");
    if (!f) { log_printf("game options: can't write %s", path); return; }
    fprintf(f, "; Sega Xbox options for %s\r\n; %s\r\n", g->name, g->path);
    fprintf(f, "; region: 0 automatic, 1 USA, 2 Europe, 3 Japan. pad: 0 automatic, 1 3-button, 2 6-button\r\n");
    fprintf(f, "region=%d\r\npad=%d\r\nless_flicker=%d\r\n", c->region, c->pad, c->no_sprite_limit);
    fclose(f);
    log_printf("game options: saved %s", path);
}
