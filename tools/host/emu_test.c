/* Runs a game on a PC without a window, for testing (see port/plat_host.c).
 * usage: emu_test GAME [bios_dir] [save_dir]
 * SEGA_REGION=1-3, SEGA_PAD=1|2, SEGA_PIXEL=1, SEGA_FLICKER=1 set the game options. */
#include "../../port/emu.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s GAME [bios_dir] [save_dir]\n", argv[0]);
        return 1;
    }
    emu_config c;
    memset(&c, 0, sizeof c);
    snprintf(c.path, sizeof c.path, "%s", argv[1]);
    snprintf(c.name, sizeof c.name, "host test");
    snprintf(c.bios_dir, sizeof c.bios_dir, "%s", argc > 2 ? argv[2] : ".");
    snprintf(c.save_dir, sizeof c.save_dir, "%s", argc > 3 ? argv[3] : ".");
    snprintf(c.state_dir, sizeof c.state_dir, "%s", argc > 3 ? argv[3] : ".");
    const char *cd[3] = {"bios_CD_U.bin", "bios_CD_E.bin", "bios_CD_J.bin"};
    for (int i = 0; i < 3; i++) snprintf(c.cd_bios[i], EMU_PATH, "%s/%s", c.bios_dir, cd[i]);
    c.region = getenv("SEGA_REGION") ? atoi(getenv("SEGA_REGION")) : 0;
    c.pad = getenv("SEGA_PAD") ? atoi(getenv("SEGA_PAD")) : 0;
    c.picture = getenv("SEGA_PIXEL") ? 1 : 0;
    c.no_sprite_limit = getenv("SEGA_FLICKER") != NULL;
    char why[96];
    emu_run(&c, why, sizeof why);
    fprintf(stderr, "emu_run returned: %s\n", why);
    return 2;
}
