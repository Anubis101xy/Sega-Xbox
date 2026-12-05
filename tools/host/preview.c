/* Renders the game list to a PPM image on the PC, using the real drawing
 * and scanning code with stand-ins for the Xbox libraries.
 * usage: preview GAMES_DIR BIOS_DIR OUT.ppm
 *   TAB=0-5 the system tab, SEL=n the selected row,
 *   REQUEST=1 the "can't start" box, SCREEN=settings|options|splash|loading */
#include "../../port/emu.h"
#include <stdio.h>
void emu_run(const emu_config *c, char *why, int why_size)
{
    (void)c;
    snprintf(why, why_size, "No Mega-CD BIOS for USA found");
}
#define main app_main
#include "../../src/main.c"
#undef main
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s GAMES_DIR BIOS_DIR OUT.ppm\n", argv[0]);
        return 1;
    }
    snprintf(video_info, sizeof video_info, "NTSC 60Hz");
    settings.ngame_dirs = 1;
    str_copy(settings.game_dirs[0], MAX_PATH, argv[1]);
    str_copy(settings.bios_dir, MAX_PATH, argv[2]);
    pads[0] = &host_pad;
    gfx_art_init();
    tab = getenv("TAB") ? atoi(getenv("TAB")) : 0;
    rescan();
    move_sel(getenv("SEL") ? atoi(getenv("SEL")) : 0);
    if (getenv("REQUEST")) launch(selected());
    draw_all();
    const char *scr = getenv("SCREEN");
    if (scr && !strcmp(scr, "splash")) {
        char status[48];
        snprintf(status, sizeof status, "%d games found", ngames);
        draw_splash(status);
    } else if (scr && !strcmp(scr, "loading")) {
        draw_loading(selected());
    } else if (scr) {                   /* settings or options, drawn once */
        preview_once = 1;
        if (!strcmp(scr, "settings")) settings_screen();
        else game_options_screen(selected());
    }
    FILE *f = fopen(argv[3], "wb");
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t c = gfx_fb[i];
        unsigned char rgb[3] = {(unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
