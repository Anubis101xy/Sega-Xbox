# Test ROMs

Small Mega Drive, Master System and Game Gear programs written for Sega Xbox
(public domain), to check the emulator without commercial games:

- colour bars filling the screen
- a white marker that moves one column every frame (smooth timing)
- the pad's buttons as boxes that light up while held (3 and 6 button on
  the Mega Drive, Start on the Game Gear)
- a boot counter in battery RAM: one more box each time the game starts, if
  saving works
- a pause counter on the Master System (its Pause button)
- a PSG tone: 440 Hz, 880 Hz while A (Mega Drive) or button 1 is held

`build.sh` makes `out/md_test.md`, `out/sms_test.sms` and `out/gg_test.gg`.
It needs `binutils-m68k-linux-gnu` and `z80asm`.
