# Genesis Plus GX core

The `core/` folder of [Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX)
by Eke-Eke and Charles MacDonald, from commit
`2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0` (11 November 2026).

Licence: `LICENSE.txt` in this folder. Free for non-commercial use;
redistributed builds must include their source.

Changes: none to the code. Left out: `cd_hw/libchdr/tests` and zstd's
`build` folder (build scripts for other systems).

What the core expects from a front end (`osd.h`, `config.h`, settings,
`load_archive`, input) is in `port/` and documented there. Build options are
in `core/genplus.mk`: 16-bit (RGB565) rendering, Ogg CD audio through
Tremor, CHD images through libchdr, and no SSE2 in the MP3 decoder (the
Xbox's Pentium III has SSE only).
