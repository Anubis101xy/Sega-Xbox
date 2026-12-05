/* Sega Xbox: the game list.
 *
 * Lists the Mega Drive, Mega-CD, Master System, Game Gear and SG-1000
 * games found in the folders in D:\sega-xbox.ini, one tab per system,
 * checks which Mega-CD BIOS files are there, and reads any controller in
 * any port. A starts the selected game (port/glue.c). */
#include <hal/video.h>
#include <hal/xbox.h>
#ifdef NXDK
#include <xboxkrnl/xboxkrnl.h>
#endif
#include <nxdk/mount.h>
#include <windows.h>
#include <SDL.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "library.h"
#include "gamecfg.h"
#include "options.h"
#include "../port/emu.h"

#define APP_NAME    "SEGA XBOX"
#define APP_VERSION "0.2.0 test"
#define APP_CREDIT  "Anubis101xy with Claude"

#define SETTINGS_PATH "D:\\sega-xbox.ini"
#define LOG_PATH      "D:\\sega-xbox.log"

/* Layout. TVs hide some of the edge, so keep clear of the outer ~24 px. */
#define TABS_Y     54
#define LIST_X0    32
#define LIST_X1    399
#define LIST_Y0    82
#define LIST_Y1    427
#define ROW_H      18
#define LIST_ROWS  ((LIST_Y1 - 4 - (LIST_Y0 + 26)) / ROW_H)
#define SIDE_X0    410
#define SIDE_X1    607
#define FOOT_Y     440

/* ------------------------------------------------------------ input */

enum { IN_UP, IN_DOWN, IN_LEFT, IN_RIGHT, IN_PGUP, IN_PGDN, IN_COUNT };

#define MAX_PADS 4
static SDL_GameController *pads[MAX_PADS];
static uint32_t held_since[IN_COUNT], next_repeat[IN_COUNT];

static void pad_added(int index)
{
    SDL_GameController *c = SDL_GameControllerOpen(index);
    if (!c) return;
    for (int i = 0; i < MAX_PADS; i++)
        if (!pads[i] || pads[i] == c) { pads[i] = c; break; }
    log_printf("pad: added, port %d, '%s'", SDL_GameControllerGetPlayerIndex(c),
               SDL_GameControllerName(c) ? SDL_GameControllerName(c) : "?");
}

static void pad_removed(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_PADS; i++) {
        if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == id) {
            SDL_GameControllerClose(pads[i]);
            pads[i] = NULL;
            log_printf("pad: removed");
        }
    }
}

/* Is this direction held on any pad (d-pad, left stick or triggers)? */
static bool dir_held(int d)
{
    const int dead = 16000;
    for (int i = 0; i < MAX_PADS; i++) {
        SDL_GameController *c = pads[i];
        if (!c) continue;
        int lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
        int ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        switch (d) {
        case IN_UP:    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -dead) return true; break;
        case IN_DOWN:  if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > dead) return true; break;
        case IN_LEFT:  if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -dead) return true; break;
        case IN_RIGHT: if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > dead) return true; break;
        case IN_PGUP:  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > dead) return true; break;
        case IN_PGDN:  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > dead) return true; break;
        }
    }
    return false;
}

static bool button_held(SDL_GameControllerButton b)
{
    for (int i = 0; i < MAX_PADS; i++)
        if (pads[i] && SDL_GameControllerGetButton(pads[i], b)) return true;
    return false;
}

/* Returns true once when a direction is pressed, then repeats while held. */
static bool dir_pressed(int d, uint32_t now)
{
    if (!dir_held(d)) { held_since[d] = 0; return false; }
    if (!held_since[d]) {
        held_since[d] = now;
        next_repeat[d] = now + 350;
        return true;
    }
    if (now >= next_repeat[d]) {
        next_repeat[d] = now + 60;
        return true;
    }
    return false;
}

static int pad_ports(char *out, size_t n)
{
    int count = 0;
    out[0] = 0;
    for (int i = 0; i < MAX_PADS; i++) {
        if (!pads[i]) continue;
        char tmp[16];
        int port = SDL_GameControllerGetPlayerIndex(pads[i]);   /* 1-4 on nxdk */
        if (port >= 1 && port <= 4) snprintf(tmp, sizeof tmp, "%s%d", count ? "," : "", port);
        else                        snprintf(tmp, sizeof tmp, "%s?", count ? "," : "");
        strncat(out, tmp, n - strlen(out) - 1);
        count++;
    }
    return count;
}

/* ------------------------------------------------------------ the list */

static SDL_Window *win;
static SDL_Surface *screen, *canvas;

static void flip(void)
{
    SDL_BlitSurface(canvas, NULL, screen, NULL);
    SDL_UpdateWindowSurface(win);
}

static const int tabs[] = {-1, SYS_MD, SYS_CD, SYS_SMS, SYS_GG, SYS_SG};
#define NTABS ((int)(sizeof tabs / sizeof tabs[0]))
static int tab;                         /* index into tabs */
static int view[MAX_GAMES], nview;      /* games shown in this tab */
static int sel, top;                    /* in view[] */

static int tab_count(int t) { return tabs[t] < 0 ? ngames : nsys[tabs[t]]; }

static void build_view(void)
{
    nview = 0;
    for (int i = 0; i < ngames; i++)
        if (tabs[tab] < 0 || games[i].sys == tabs[tab]) view[nview++] = i;
    if (sel >= nview) sel = nview ? nview - 1 : 0;
    if (sel < 0) sel = 0;
    if (top > sel) top = sel;
    if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;
    if (top < 0) top = 0;
}

static const game_t *selected(void) { return nview ? &games[view[sel]] : NULL; }

/* the selected game's own options, read once per selection */
static game_cfg_t sel_cfg;
static const game_t *sel_cfg_for;

static const game_cfg_t *selected_cfg(void)
{
    const game_t *g = selected();
    if (!g) return NULL;
    if (sel_cfg_for != g) {
        gamecfg_load(g, &sel_cfg);
        sel_cfg_for = g;
    }
    return &sel_cfg;
}

static bool show_request;
static char req_title[48], req_lines[3][64];

static void request(const char *title, const char *a, const char *b, const char *c)
{
    str_copy(req_title, sizeof req_title, title);
    str_copy(req_lines[0], sizeof req_lines[0], a ? a : "");
    str_copy(req_lines[1], sizeof req_lines[1], b ? b : "");
    str_copy(req_lines[2], sizeof req_lines[2], c ? c : "");
    show_request = true;
}

static char video_info[32];
static char drives_found[16];

static void format_size(char *out, size_t n, uint32_t size)
{
    if (size >= 1024 * 1024) snprintf(out, n, "%u.%u MB", size / 1048576, (size % 1048576) * 10 / 1048576);
    else                     snprintf(out, n, "%u KB", (size + 1023) / 1024);
}

/* Word-wraps s into lines of at most cols characters. */
static int wrap_text(int x, int y, int cols, int max_lines, const char *s, uint32_t col)
{
    char line[96];
    int lines = 0;
    while (*s && lines < max_lines) {
        int len = (int)strlen(s);
        int take = len < cols ? len : cols;
        if (take < len) {
            int sp = take;
            while (sp > 0 && !strchr(" _-([\\", s[sp])) sp--;
            if (sp > cols / 3) take = (s[sp] == ' ' || s[sp] == '(' || s[sp] == '[') ? sp : sp + 1;
        }
        memcpy(line, s, take);
        line[take] = 0;
        gfx_text(x, y + lines * 18, line, col, cols * 8);
        lines++;
        s += take;
        while (*s == ' ') s++;
    }
    return lines;
}

static void draw_tabs(void)
{
    int x = LIST_X0;
    for (int t = 0; t < NTABS; t++) {
        const char *label = tabs[t] < 0 ? "All" : sys_name(tabs[t]);
        int w = gfx_text_width(label) + 16;
        bool on = t == tab, empty = tab_count(t) == 0;
        if (on) gfx_fill(x, TABS_Y, w, 20, COL_GOLD);
        else gfx_fill_alpha(x, TABS_Y, w, 20, COL_PANEL, 200);
        if (!on && tabs[t] >= 0) gfx_fill(x, TABS_Y + 18, w, 2, sys_colour(tabs[t]));
        gfx_text(x + 8, TABS_Y + 2, label, on ? COL_BLACK : empty ? COL_EDGE : COL_TEXT, 0);
        x += w + 6;
    }
}

static void draw_list(void)
{
    char title[48];
    snprintf(title, sizeof title, "%s (%d)", tabs[tab] < 0 ? "All games" : sys_name(tabs[tab]), nview);
    gfx_panel(LIST_X0, LIST_Y0, LIST_X1, LIST_Y1, title);
    int ix0 = LIST_X0 + 10, iy0 = LIST_Y0 + 26, iw = LIST_X1 - LIST_X0 - 24;

    if (!nview) {
        int y = iy0 + 6;
        if (ngames) {
            gfx_text(ix0, y, "No games for this system.", COL_TEXT, iw);
            gfx_text(ix0, y + 24, "Left/right: other systems.", COL_DIM, iw);
            return;
        }
        gfx_text(ix0, y, "No games found.", COL_TEXT, iw); y += 30;
        gfx_text(ix0, y, "Put your games in:", COL_TEXT, iw); y += 20;
        for (int i = 0; i < settings.ngame_dirs; i++, y += 18)
            gfx_text(ix0 + 16, y, settings.game_dirs[i], COL_GOLD, iw - 16);
        y += 12;
        gfx_text(ix0, y, "or edit D:\\sega-xbox.ini,", COL_TEXT, iw); y += 18;
        gfx_text(ix0, y, "then Y, Look for games again.", COL_TEXT, iw); y += 30;
        gfx_text(ix0, y, ".md .gen .bin .smd .sms .gg .sg", COL_DIM, iw); y += 18;
        gfx_text(ix0, y, ".cue .iso .chd .zip", COL_DIM, iw); y += 30;
        char d[48];
        snprintf(d, sizeof d, "Drives found: %s", drives_found);
        gfx_text(ix0, y, d, COL_DIM, iw);
        return;
    }
    bool tags = tabs[tab] < 0;
    for (int r = 0; r < LIST_ROWS && top + r < nview; r++) {
        int i = top + r, y = iy0 + r * ROW_H;
        const game_t *g = &games[view[i]];
        bool is_sel = i == sel;
        if (is_sel) gfx_fill(LIST_X0 + 4, y - 1, LIST_X1 - LIST_X0 - 7 - 10, ROW_H, COL_SEL);
        int room = iw - 8 - (tags ? 36 : 0);
        gfx_text(ix0, y, g->name, COL_TEXT, room);
        if (tags) {
            const char *s = sys_short(g->sys);
            gfx_text(LIST_X1 - 18 - gfx_text_width(s), y, s, is_sel ? COL_TEXT : sys_colour(g->sys), 0);
        }
    }
    if (nview > LIST_ROWS) {                         /* scroll bar */
        int bx = LIST_X1 - 8, by0 = iy0, bh = LIST_ROWS * ROW_H;
        gfx_fill(bx, by0, 4, bh, COL_EDGE);
        int kh = bh * LIST_ROWS / nview;
        if (kh < 10) kh = 10;
        gfx_fill(bx, by0 + (bh - kh) * top / (nview - LIST_ROWS), 4, kh, COL_GOLD);
    }
}

static void draw_side(void)
{
    int y0 = LIST_Y0, y1 = 300;
    gfx_panel(SIDE_X0, y0, SIDE_X1, y1, "Game");
    int x = SIDE_X0 + 10, cols = (SIDE_X1 - SIDE_X0 - 20) / 8, y = y0 + 28;
    const game_t *g = selected();
    if (g) {
        y += 18 * wrap_text(x, y, cols, 4, g->name, COL_GOLD) + 8;
        gfx_tag(x, y, sys_name(g->sys), sys_colour(g->sys), COL_TEXT);
        y += 24;
        char sz[24], line[64];
        format_size(sz, sizeof sz, g->size);
        if (ends_with_i(g->path, ".cue")) snprintf(line, sizeof line, "CD image (.cue)");
        else if (ends_with_i(g->path, ".chd")) snprintf(line, sizeof line, "CD image (.chd) %s", sz);
        else if (ends_with_i(g->path, ".iso")) snprintf(line, sizeof line, "CD image (.iso) %s", sz);
        else snprintf(line, sizeof line, "%s%s", sz, g->zipped ? " (zip)" : "");
        gfx_text(x, y, line, COL_TEXT, cols * 8); y += 18;
        const game_cfg_t *gc = selected_cfg();
        if (gc && !gamecfg_is_auto(gc)) {
            static const char *region[] = {"", "USA", "Europe", "Japan"};
            snprintf(line, sizeof line, "Options:%s%s%s%s", gc->region ? " " : "", region[gc->region],
                     gc->pad ? (gc->pad == 1 ? " 3-button" : " 6-button") : "", gc->no_sprite_limit ? " less flicker" : "");
            y += 18 * wrap_text(x, y, cols, 2, line, COL_TEXT);
        }
        if (g->sys == SYS_CD && !cd_bios[0][0] && !cd_bios[1][0] && !cd_bios[2][0]) {
            y += 18 * wrap_text(x, y, cols, 2, "Needs a Mega-CD BIOS (see below)", COL_WARN);
        }
        char folder[MAX_PATH];
        str_copy(folder, sizeof folder, g->path);
        char *slash = strrchr(folder, '\\');
        if (slash) *slash = 0;
        y += 6;
        if (y < y1 - 24) wrap_text(x, y, cols, (y1 - 6 - y) / 18, folder, COL_DIM);
    }

    y0 = 310; y1 = LIST_Y1;
    gfx_panel(SIDE_X0, y0, SIDE_X1, y1, "Mega-CD BIOS");
    y = y0 + 28;
    static const char *region[3] = {"USA", "Europe", "Japan"};
    for (int r = 0; r < 3; r++, y += 18) {
        bool ok = cd_bios[r][0] != 0;
        gfx_text(x, y, region[r], COL_TEXT, 0);
        gfx_text(x + 80, y, ok ? "found" : "missing", ok ? COL_GOLD : COL_DIM, 0);
    }
    gfx_text(x, y + 6, settings.bios_dir, COL_DIM, cols * 8);
}

static void draw_footer(void)
{
    char ports[16], line[80];
    int n = pad_ports(ports, sizeof ports);
    gfx_text(LIST_X0, FOOT_Y, "A Play  X Options  Y Settings  Left/Right System", COL_DIM, 0);
    if (n) snprintf(line, sizeof line, "Pad %s", ports);
    else   snprintf(line, sizeof line, "No pad");
    gfx_text(SIDE_X1 - gfx_text_width(line), FOOT_Y, line, n ? COL_DIM : COL_WARN, 0);
}

static void draw_request(void)
{
    int x0 = 96, x1 = 543, y0 = 150, y1 = 340;
    gfx_dialog(x0, y0, x1, y1, req_title);
    int x = x0 + 16, y = y0 + 32, cols = (x1 - x0 - 32) / 8;
    const game_t *g = selected();
    y += 18 * wrap_text(x, y, cols, 2, g ? g->name : "", COL_GOLD) + 10;
    for (int i = 0; i < 3; i++, y += 18) gfx_text(x, y, req_lines[i], COL_TEXT, cols * 8);
    gfx_button((x0 + x1) / 2 - 40, y1 - 40, (x0 + x1) / 2 + 40, y1 - 14, "OK", true);
}

/* The start-up screen, over the wallpaper at full brightness. */
static void draw_splash(const char *status)
{
    gfx_background(256);
    gfx_text_large(40, 30, APP_NAME, 0xFF4FE6FFu, COL_GOLD, 4, 4);
    gfx_text_shadow(42, 72, "Mega Drive  Mega-CD  Master System  Game Gear  SG-1000", COL_DIM);
    gfx_text_shadow(SIDE_X1 - gfx_text_width(APP_VERSION), 30, APP_VERSION, COL_DIM);
    gfx_text_shadow(40, 446, status, COL_TEXT);
    gfx_text_shadow(SIDE_X1 - gfx_text_width(APP_CREDIT), 446, APP_CREDIT, COL_GOLD);
}

/* Shown while a game loads (the next picture is the game's). */
static void draw_loading(const game_t *g)
{
    gfx_background(150);
    gfx_text_large(40, 30, APP_NAME, 0xFF4FE6FFu, COL_GOLD, 4, 4);
    int x0 = 112, x1 = 527, y0 = 166, y1 = 326;
    gfx_dialog(x0, y0, x1, y1, "Loading");
    int x = x0 + 16, y = y0 + 34, cols = (x1 - x0 - 32) / 8;
    y += 18 * wrap_text(x, y, cols, 3, g->name, COL_GOLD) + 10;
    gfx_tag(x, y, sys_name(g->sys), sys_colour(g->sys), COL_TEXT);
    if (g->sys == SYS_CD) gfx_text(x, y1 - 48, "CD games take a few seconds to start.", COL_DIM, cols * 8);
    gfx_text(x, y1 - 30, "In the game, Back opens the menu.", COL_DIM, cols * 8);
    gfx_text_shadow(SIDE_X1 - gfx_text_width(APP_CREDIT), 446, APP_CREDIT, COL_GOLD);
}

static void draw_all(void)
{
    gfx_screen(APP_NAME, APP_VERSION, video_info);
    draw_tabs();
    draw_list();
    draw_side();
    draw_footer();
    if (show_request) draw_request();
}

/* ------------------------------------------------------------ drives, video */

static void list_drive(char letter)
{
    char pattern[8];
    snprintf(pattern, sizeof pattern, "%c:\\*", letter);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) { log_printf("drive %c: can't list", letter); return; }
    char line[400] = "";
    int n = 0;
    do {
        if (n++ >= 40) { strncat(line, " ...", sizeof line - strlen(line) - 1); break; }
        strncat(line, n > 1 ? ", " : "", sizeof line - strlen(line) - 1);
        strncat(line, fd.cFileName, sizeof line - strlen(line) - 1);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) strncat(line, "\\", sizeof line - strlen(line) - 1);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    log_printf("drive %c: %s", letter, line);
}

/* Mounts the usual hard disk partitions and logs what is on them, so a
 * games_dir that finds nothing can be traced from the log. */
static void mount_drives(void)
{
    static const struct { char letter; const char *dev; } parts[] = {
        {'C', "\\Device\\Harddisk0\\Partition2\\"},
        {'E', "\\Device\\Harddisk0\\Partition1\\"},
        {'F', "\\Device\\Harddisk0\\Partition6\\"},
        {'G', "\\Device\\Harddisk0\\Partition7\\"},
    };
    drives_found[0] = 'D';
    drives_found[1] = 0;
    list_drive('D');
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        char letter = parts[i].letter;
        bool ok = nxIsDriveMounted(letter) || nxMountDrive(letter, parts[i].dev);
        char probe[8];
        snprintf(probe, sizeof probe, "%c:\\", letter);
        DWORD attr = ok ? GetFileAttributesA(probe) : INVALID_FILE_ATTRIBUTES;
        log_printf("drive %c: %s -> %s", letter, parts[i].dev,
                   !ok ? "mount failed" : attr == INVALID_FILE_ATTRIBUTES ? "mounted, not readable" : "ok");
        if (ok && attr != INVALID_FILE_ATTRIBUTES) {
            size_t n = strlen(drives_found);
            drives_found[n] = ' ';
            drives_found[n + 1] = letter;
            drives_found[n + 2] = 0;
            list_drive(letter);
        }
    }
}

/* PAL consoles get 50 Hz unless sega-xbox.ini says refresh=60. */
static void setup_video(void)
{
    static const char *std_names[] = {"?", "NTSC", "NTSC-J", "PAL", "PAL-M"};
    DWORD enc = XVideoGetEncoderSettings();
    int std = (int)((enc & VIDEO_STANDARD_MASK) >> 8);
    bool pal = std == 3;
    int want = settings.refresh ? settings.refresh : (pal ? REFRESH_50HZ : REFRESH_DEFAULT);
    BOOL ok = XVideoSetMode(SCREEN_W, SCREEN_H, 32, want);
    if (!ok && want != REFRESH_DEFAULT) ok = XVideoSetMode(SCREEN_W, SCREEN_H, 32, REFRESH_DEFAULT);
    VIDEO_MODE vm = XVideoGetMode();
    snprintf(video_info, sizeof video_info, "%s %dHz", std >= 1 && std <= 4 ? std_names[std] : "?", vm.refresh);
    log_printf("video: encoder 0x%08X, standard %s, asked %d Hz -> %s %dx%d %d bpp %d Hz", (unsigned)enc,
               std >= 1 && std <= 4 ? std_names[std] : "?", want, ok ? "ok" : "FAILED",
               vm.width, vm.height, vm.bpp, vm.refresh);
}

/* ------------------------------------------------------------ option screens */

enum {
    S_PICTURE = 1, S_TV, S_SOUND, S_RESCAN,
    G_REGION = 40, G_PAD, G_FLICKER, G_AUTO, G_START,
};

static const char *opt_name(const opt_t *o, int i, char *buf, size_t n)
{
    static const char *picture[] = {"Like a TV", "Pixel perfect"};
    static const char *tv[] = {"The console's own", "PAL 50 Hz (asks first)"};
    static const char *onoff[] = {"On", "Off"};
    static const char *region[] = {"Automatic", "USA", "Europe", "Japan"};
    static const char *pad[] = {"Automatic", "3 buttons", "6 buttons"};
    static const char *flicker[] = {"Like the console", "Less flicker"};
    (void)buf; (void)n;
    switch (o->id) {
    case S_PICTURE: return picture[i];
    case S_TV:      return tv[i];
    case S_SOUND:   return onoff[i];
    case G_REGION:  return region[i];
    case G_PAD:     return pad[i];
    case G_FLICKER: return flicker[i];
    }
    return "";
}

/* Runs an options window until B (returns -1) or an action row is chosen
 * (returns its id). sel is kept between calls. */
static int preview_once;                 /* PC preview: draw once and return */

static int run_options(const char *title, opt_t *opts, int n, int *sel_io)
{
    int osel = *sel_io;
    bool was_a = true, was_b = true;     /* the press that opened it doesn't count */
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_CONTROLLERDEVICEADDED)   pad_added(e.cdevice.which);
            if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_removed(e.cdevice.which);
        }
        SDL_GameControllerUpdate();
        uint32_t now = SDL_GetTicks();
        bool a = button_held(SDL_CONTROLLER_BUTTON_A);
        bool b = button_held(SDL_CONTROLLER_BUTTON_B);
        bool up = dir_pressed(IN_UP, now), down = dir_pressed(IN_DOWN, now);
        bool left = dir_pressed(IN_LEFT, now), right = dir_pressed(IN_RIGHT, now);
        if (up) osel = (osel + n - 1) % n;
        if (down) osel = (osel + 1) % n;
        if (left || right) options_change(&opts[osel], left ? -1 : 1);
        if (a && !was_a) {
            if (opts[osel].kind == OPT_ACTION) { *sel_io = osel; return opts[osel].id; }
            if (opts[osel].kind == OPT_CHOICE) options_change(&opts[osel], 1);
        }
        if (b && !was_b) { *sel_io = osel; return -1; }
        was_a = a;
        was_b = b;

        gfx_screen(APP_NAME, APP_VERSION, video_info);
        options_draw(title, opts, n, osel);
        gfx_text(LIST_X0, FOOT_Y, "Left/Right change   A choose   B save and close", COL_DIM, 0);
        flip();
        if (preview_once) { *sel_io = osel; return -1; }
        SDL_Delay(15);
    }
}

#define CHOICE(id_, label_, count_, help_) {OPT_CHOICE, label_, help_, 0, count_, opt_name, 0, 0, 0, id_}
#define ACTION(id_, label_, help_) {OPT_ACTION, label_, help_, 0, 0, NULL, 0, 0, 0, id_}

static void rescan(void);

static void settings_screen(void)
{
    opt_t o[] = {
        CHOICE(S_PICTURE, "Picture", 2, "Like a TV fills the width, as a console does."),
        CHOICE(S_TV, "TV signal for PAL games", 2, "50 Hz for PAL games; the first checks you see it."),
        CHOICE(S_SOUND, "Sound", 2, NULL),
        ACTION(S_RESCAN, "Look for games and BIOS again", "Reads the game and BIOS folders again."),
    };
    int n = sizeof o / sizeof o[0];
    o[0].value = settings.picture ? 1 : 0;
    o[1].value = settings.video_pal ? 1 : 0;
    o[2].value = settings.sound_off ? 1 : 0;
    int was_pal = settings.video_pal, osel = 0;
    for (;;) {
        int r = run_options("Settings", o, n, &osel);
        settings.picture = o[0].value;
        settings.video_pal = !o[1].value ? 0 : was_pal ? was_pal : 2;
        settings.sound_off = o[2].value;
        settings_save_all();
        if (r != S_RESCAN) break;
        rescan();
    }
}

/* Returns true if the game should start now. */
static bool game_options_screen(const game_t *g)
{
    game_cfg_t gc;
    gamecfg_load(g, &gc);
    opt_t o[] = {
        CHOICE(G_REGION, "Region", 4, "Europe runs at 50 Hz like a PAL console."),
        CHOICE(G_PAD, "Controller", 3, "A few old games need a 3-button pad."),
        CHOICE(G_FLICKER, "Sprites", 2, "Less flicker shows every sprite on busy lines."),
        ACTION(G_AUTO, "Set everything back to automatic", NULL),
        ACTION(G_START, "Play the game", NULL),
    };
    int n = sizeof o / sizeof o[0];
    o[0].value = gc.region;
    o[1].value = gc.pad;
    o[2].value = gc.no_sprite_limit;
    char title[112];
    snprintf(title, sizeof title, "Options: %s", g->name);
    int osel = 0, r;
    for (;;) {
        r = run_options(title, o, n, &osel);
        if (r != G_AUTO) break;
        for (int i = 0; i < n; i++) if (o[i].kind == OPT_CHOICE) o[i].value = 0;
    }
    gc.region = o[0].value;
    gc.pad = o[1].value;
    gc.no_sprite_limit = o[2].value;
    gamecfg_save(g, &gc);
    sel_cfg_for = NULL;
    return r == G_START;
}

/* ------------------------------------------------------------ main */

static void move_sel(int delta)
{
    if (!nview) return;
    sel += delta;
    if (sel < 0) sel = 0;
    if (sel >= nview) sel = nview - 1;
    if (sel < top) top = sel;
    if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;
}

static void set_tab(int t)
{
    const game_t *was = selected();
    tab = (t + NTABS) % NTABS;
    sel = top = 0;
    build_view();
    for (int i = 0; was && i < nview; i++)          /* keep the game if it is in this tab too */
        if (&games[view[i]] == was) { move_sel(i); break; }
}

/* Selects the game with this path (and its tab, if it isn't in this one). */
static void select_path(const char *path)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < nview; i++) {
            if (!str_icmp(games[view[i]].path, path)) {
                sel = top = 0;
                move_sel(i);
                top = sel > LIST_ROWS / 2 ? sel - LIST_ROWS / 2 : 0;
                if (top > nview - LIST_ROWS) top = nview > LIST_ROWS ? nview - LIST_ROWS : 0;
                return;
            }
        }
        tab = 0;
        build_view();
    }
}

static void rescan(void)
{
    library_scan_games();
    library_scan_bios();
    sel_cfg_for = NULL;
    build_view();
}

static void launch(const game_t *g)
{
    game_cfg_t gc;
    gamecfg_load(g, &gc);
    emu_config c;
    memset(&c, 0, sizeof c);
    str_copy(c.path, sizeof c.path, g->path);
    str_copy(c.name, sizeof c.name, g->name);
    str_copy(c.bios_dir, sizeof c.bios_dir, settings.bios_dir);
    for (int r = 0; r < 3; r++) str_copy(c.cd_bios[r], EMU_PATH, cd_bios[r]);
    str_copy(c.save_dir, sizeof c.save_dir, settings.save_dir);
    str_copy(c.state_dir, sizeof c.state_dir, settings.state_dir);
    c.region = gc.region;
    c.pad = gc.pad;
    c.no_sprite_limit = gc.no_sprite_limit;
    c.picture = settings.picture;
    c.video_pal = settings.video_pal;
    c.no_sound = settings.sound_off;
    c.state_slot = settings.state_slot;
    c.save_setting = settings_save_value;

    char v[8];
    snprintf(v, sizeof v, "%d", tabs[tab]);
    settings_save_value("tab", v);
    settings_save_value("last_game", g->path);
    log_printf("start: %s (%s)", g->path, sys_name(g->sys));

    draw_loading(g);
    flip();
    char why[96];
    emu_run(&c, why, sizeof why);           /* only comes back if the game couldn't start */
    log_printf("start: %s - %s", g->path, why);
    if (strstr(why, "BIOS"))
        request("Can't start this game", why, "Put the BIOS file in", settings.bios_dir);
    else
        request("Can't start this game", why, NULL, NULL);
}

/* Started again by the emulator after a game (plat_back_to_menu passes a
 * mark in the launch data): no need to hold the start-up screen. */
static bool back_from_game(void)
{
#ifdef NXDK
    unsigned long type = 0;
    const unsigned char *data = NULL;
    if (XGetLaunchInfo(&type, &data) == 0 && data && type == LDT_TITLE)
        return !memcmp(data, EMU_RETURN_MARK, sizeof EMU_RETURN_MARK - 1);
#endif
    return false;
}

int main(void)
{
    log_open(LOG_PATH);
    log_printf("%s %s", APP_NAME, APP_VERSION);
#ifdef NXDK
    log_printf("xbe: %.*s", XeImageFileName->Length, XeImageFileName->Buffer);
#endif

    mount_drives();
    settings_load(SETTINGS_PATH);
#ifdef NXDK
    /* the folders the settings name, ready to be filled (no harm if they exist) */
    CreateDirectoryA(settings.game_dirs[0], NULL);
    CreateDirectoryA(settings.bios_dir, NULL);
    CreateDirectoryA(settings.save_dir, NULL);
    CreateDirectoryA(settings.state_dir, NULL);
#endif
    setup_video();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        log_printf("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow(APP_NAME, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                           SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    screen = win ? SDL_GetWindowSurface(win) : NULL;
    canvas = SDL_CreateRGBSurfaceWithFormatFrom(gfx_fb, SCREEN_W, SCREEN_H, 32, SCREEN_W * 4,
                                                SDL_PIXELFORMAT_ARGB8888);
    if (!screen || !canvas) {
        log_printf("video setup failed: %s", SDL_GetError());
        return 1;
    }
    log_printf("video: window surface %s", SDL_GetPixelFormatName(screen->format->format));

    log_printf("art: %s", gfx_art_init() ? "wallpaper ready" : "couldn't unpack the wallpaper");
    bool returning = back_from_game();
    uint32_t shown_at = SDL_GetTicks();
    draw_splash("Looking for games...");
    flip();

    for (int t = 0; t < NTABS; t++) if (tabs[t] == settings.tab) tab = t;
    rescan();
    if (settings.last_game[0]) select_path(settings.last_game);

    /* first start: the start-up screen stays up for a moment (A skips it) */
    char status[48];
    if (ngames) snprintf(status, sizeof status, "%d game%s found", ngames, ngames == 1 ? "" : "s");
    else snprintf(status, sizeof status, "No games found yet");
    draw_splash(status);
    flip();
    while (!returning && SDL_GetTicks() - shown_at < 2500) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_CONTROLLERDEVICEADDED) pad_added(e.cdevice.which);
        SDL_GameControllerUpdate();
        if (button_held(SDL_CONTROLLER_BUTTON_A) || button_held(SDL_CONTROLLER_BUTTON_START)) break;
        SDL_Delay(20);
    }

    bool running = true, dirty = true;
    bool was_a = true, was_b = true, was_x = true, was_y = true;   /* ignore buttons held at start */
    uint32_t exit_hold = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_CONTROLLERDEVICEADDED)   { pad_added(e.cdevice.which); dirty = true; }
            if (e.type == SDL_CONTROLLERDEVICEREMOVED) { pad_removed(e.cdevice.which); dirty = true; }
            if (e.type == SDL_QUIT) running = false;
        }
        SDL_GameControllerUpdate();
        uint32_t now = SDL_GetTicks();

        bool a = button_held(SDL_CONTROLLER_BUTTON_A) || button_held(SDL_CONTROLLER_BUTTON_START);
        bool b = button_held(SDL_CONTROLLER_BUTTON_B);
        bool x = button_held(SDL_CONTROLLER_BUTTON_X);
        bool y = button_held(SDL_CONTROLLER_BUTTON_Y);

        /* Back + Start held for half a second: back to the dashboard */
        if (button_held(SDL_CONTROLLER_BUTTON_BACK) && button_held(SDL_CONTROLLER_BUTTON_START)) {
            if (!exit_hold) exit_hold = now;
            else if (now - exit_hold > 500) running = false;
            a = false;
        } else {
            exit_hold = 0;
        }

        if (show_request) {
            if ((a && !was_a) || (b && !was_b)) { show_request = false; dirty = true; }
        } else {
            if (dir_pressed(IN_UP, now))    { move_sel(-1); dirty = true; }
            if (dir_pressed(IN_DOWN, now))  { move_sel(1); dirty = true; }
            if (dir_pressed(IN_PGUP, now))  { move_sel(-LIST_ROWS); dirty = true; }
            if (dir_pressed(IN_PGDN, now))  { move_sel(LIST_ROWS); dirty = true; }
            if (dir_pressed(IN_LEFT, now))  { set_tab(tab - 1); dirty = true; }
            if (dir_pressed(IN_RIGHT, now)) { set_tab(tab + 1); dirty = true; }
            bool start = a && !was_a && nview;
            if (x && !was_x && nview) {
                start = game_options_screen(selected());
                dirty = true;
            }
            if (y && !was_y) {
                settings_screen();
                dirty = true;
            }
            if (start) {
                launch(selected());
                dirty = true;
            }
        }
        /* screens opened above may have been left with the button still held */
        was_a = button_held(SDL_CONTROLLER_BUTTON_A) || button_held(SDL_CONTROLLER_BUTTON_START);
        was_b = button_held(SDL_CONTROLLER_BUTTON_B);
        was_x = button_held(SDL_CONTROLLER_BUTTON_X);
        was_y = button_held(SDL_CONTROLLER_BUTTON_Y);

        if (dirty) {
            draw_all();
            flip();
            dirty = false;
        }
        SDL_Delay(15);
    }

    log_printf("exit");
    log_close();
    SDL_Quit();
    return 0;
}
