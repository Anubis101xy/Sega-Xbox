# Sega Xbox

A Sega 8 and 16-bit emulator for the original Xbox, built with
[nxdk](https://github.com/XboxDev/nxdk) around the
[Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX) core.
Same idea as [Amiga Xbox](https://github.com/Anubis101xy/amiga-xbox): boot
straight into a game list, press A, play.

Plays Mega Drive / Genesis, Mega-CD / Sega CD, Master System, Game Gear and
SG-1000 games. No 32X (the core doesn't do it).

Made by Anubis101xy with Claude.

## Status

| Stage | What | State |
|---|---|---|
| 1 | Game list with a tab per system, Mega-CD BIOS check, controller in any port | **this build** |
| 1 | Emulator: picture, sound, battery saves, save states, in-game menu, PAL 50 Hz | **this build** |
| 1 | Start-up and loading screens on the Anubis101xy wallpaper | **this build** |
| 2 | Box art and screenshots in the list, favourites, recently played | next |
| 3 | Two players on one list, cheats, more picture options | |

Nothing has been run on a real Xbox yet: everything here was tested with the
PC build below and the test ROMs in `tools/testroms`.

## Download

Every push to `main` is built by GitHub Actions. The newest build is on the
[`latest` release](../../releases/tag/latest) as `SegaXbox.zip`; see the
`README.txt` inside for install steps.

## Building

Needs clang, lld, llvm, bison, flex, cmake and make (see nxdk's
[prerequisites](https://github.com/XboxDev/nxdk/wiki/Install-the-Prerequisites)).

```sh
git clone --recursive https://github.com/Anubis101xy/sega-xbox
cd sega-xbox
eval $(nxdk/bin/activate -s)
make
```

The XBE is written to `bin/default.xbe`.

### Testing on a PC

`tools/host/Makefile` builds the same emulator and game list for Linux
without a window:

```sh
make -f tools/host/Makefile emu_test preview
tools/testroms/build.sh                       # needs binutils-m68k-linux-gnu and z80asm
SEGA_DUMP=60 SEGA_FRAMES=120 SEGA_WAV=1 build/host/emu_test tools/testroms/out/md_test.md
build/host/preview GAMES_DIR BIOS_DIR list.ppm
```

`emu_test` saves chosen frames as images and the sound as a WAV file, and
can press pad buttons at set frames (see `port/plat_host.c`). `preview`
draws the game list, settings or options screen to an image.

The test ROMs are written for this project (public domain): colour bars, the
pad's buttons, a tone that changes while a button is held, and a boot counter
in battery RAM.

## Layout

- `src/main.c` - video setup, controller input, game list and option screens
- `src/library.c` - settings file, game folder scan (zips and .cue sheets), Mega-CD BIOS identification
- `src/gamecfg.c` - each game's own options (region, controller, sprite flicker)
- `src/gfx.c` - drawing into a 640x480 buffer, the wallpaper background; `src/font8x8.h` is from [font8x8](https://github.com/dhepper/font8x8) (public domain)
- `art/` - the Anubis101xy wallpaper; `tools/make_art.py` turns it into `src/art_wallpaper.h`
- `port/glue.c` - what the core expects from a front end: settings, frame loop, sound timing, pads, saves, in-game menu
- `port/plat_xbox.c` - Xbox video (16-bit), sound, controllers and timing; `port/plat_host.c` is the PC test version
- `port/screen.c` - scales a game picture onto the 640x480 screen without interlace flicker
- `port/fileio.c`, `port/zip.c` - loading games, also from .zip
- `core/genplus/` - the Genesis Plus GX core, unchanged (see its README.md)

## Licence

The front end (`src/`, `port/`, `tools/`) is under the MIT licence, see
`LICENSE`. The wallpaper in `art/` (and `src/art_wallpaper.h` made from it)
is Anubis101xy's own artwork and isn't covered by that licence. The Genesis Plus GX core in `core/genplus/` has its own licence
(`core/genplus/LICENSE.txt`): free for non-commercial use, and builds must
come with their source. So Sega Xbox, built with the core, can't be sold or
used commercially either.
