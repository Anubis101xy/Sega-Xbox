/* What the Genesis Plus GX core expects from its front end ("osd.h"):
 * settings, file paths, input and file loading. Implemented in glue.c and
 * fileio.c. */
#ifndef _OSD_H_
#define _OSD_H_

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>

#ifdef NXDK
#include "compat.h"
#endif

#define MAX_INPUTS 8
#define MAX_KEYS   8
#ifndef MAXPATHLEN
#define MAXPATHLEN 260
#endif
#ifndef M_PI
#define M_PI 3.1415926535897932385
#endif

#include "config.h"

/* "Reduce sprite flicker" in a game's options lifts the hardware's limit
 * of sprites per line (as the libretro port does). */
#define HAVE_NO_SPRITE_LIMIT
#define MAX_SPRITES_PER_LINE 80
#define TMS_MAX_SPRITES_PER_LINE (config.no_sprite_limit ? MAX_SPRITES_PER_LINE : 4)
#define MODE4_MAX_SPRITES_PER_LINE (config.no_sprite_limit ? MAX_SPRITES_PER_LINE : 8)
#define MODE5_MAX_SPRITES_PER_LINE (config.no_sprite_limit ? MAX_SPRITES_PER_LINE : (bitmap.viewport.w >> 4))
#define MODE5_MAX_SPRITE_PIXELS (config.no_sprite_limit ? MAX_SPRITES_PER_LINE * 32 : max_sprite_pixels)

/* BIOS and add-on ROM paths, filled in from the bios folder (glue.c) */
extern char GG_ROM[260];
extern char AR_ROM[260];
extern char SK_ROM[260];
extern char SK_UPMEM[260];
extern char GG_BIOS[260];
extern char MD_BIOS[260];
extern char CD_BIOS_EU[260];
extern char CD_BIOS_US[260];
extern char CD_BIOS_JP[260];
extern char MS_BIOS_US[260];
extern char MS_BIOS_EU[260];
extern char MS_BIOS_JP[260];

#define osd_input_update segaxbox_input_update
extern int segaxbox_input_update(void);

/* Loads a file, or the first file in a .zip, into buffer. Returns its size
 * (0 on failure); extension gets the last 3 letters of the real file name. */
extern int load_archive(char *filename, unsigned char *buffer, int maxsize, char *extension);

/* The core's debug messages (only with LOGERROR) */
extern void error(char *format, ...);

#endif
