Sega Xbox - test build 0.2.1
Made by Anubis101xy with Claude

A Sega emulator for the original Xbox: Mega Drive / Genesis, Mega-CD /
Sega CD, Master System, Game Gear and SG-1000.
https://github.com/Anubis101xy/sega-xbox

Install
  1. Copy the 'Sega Xbox' folder to the Xbox, e.g. F:\EMU\Sega Xbox.
     Don't put it in another emulator's folder: they all use default.xbe.
  2. Start it once: it makes these folders next to default.xbe, and
     sega-xbox.ini where they can be changed. Then fill them:
       games   your games, in sub-folders if you like (three levels deep):
               .md .gen .bin .smd   Mega Drive / Genesis
               .cue .iso .chd       Mega-CD / Sega CD (.cue with its tracks)
               .sms .gg .sg .sc     Master System, Game Gear, SG-1000
               .zip                 any of the cartridge games, zipped
       bios    Mega-CD BIOS files, any names (they are recognised by their
               contents), or bios_CD_U.bin, bios_CD_E.bin, bios_CD_J.bin.
               Each region's CD games need that region's BIOS.
  3. Start default.xbe from your dashboard again (or press Y and
     "Look for games and BIOS again").
  Games kept somewhere else: add games_dir= lines to sega-xbox.ini, e.g.
  games_dir=F:\Roms\Mega Drive (up to 8).

Test ROMs
  games\Sega Xbox test ROMs has three small test programs (made for Sega
  Xbox, public domain): colour bars, a marker moving one step a frame, the
  pad's buttons lighting up as boxes, a tone (higher while you hold X in
  the Mega Drive one - its A button - and A in the others), and a row that
  gains a box each time the game is started, if battery saves work. Start one first to check picture,
  sound and controls.

Start-up
  The start-up screen stays up for a couple of seconds the first time (A
  skips it); coming back from a game it only shows while the games are
  found. Starting a game shows a loading card until the game's picture.

Game list controls
  D-pad / left stick up and down   choose a game
  Left / right                     system: All, Mega Drive, Mega-CD,
                                   Master System, Game Gear, SG-1000
  L / R triggers                   page up / down
  A                                play
  X                                this game's options: region, 3 or 6
                                   button pad, less sprite flicker
  Y                                settings: picture, TV signal for PAL
                                   games, sound, look for games again
  Back + Start (hold)              back to the dashboard

Game controls (Mega Drive pad layout)
  D-pad / left stick   d-pad
  X  A  B              A  B  C          (Master System: A = 1, B = 2)
  White  Y  Black      X  Y  Z          (L and R triggers are X and Z too)
  Start                Start            (Master System: Pause)
  Left stick click     Mode
  Back                 game menu: save and load states (10 slots, left/right
                       picks the slot), picture, TV signal (PAL 50 Hz),
                       reset, quit to the game list
  The first pad found is player 1, whichever port it is in.

Saves
  Battery saves go in saves (one .srm per game), written within a few
  seconds of the game saving and when you open the game menu or quit.
  Mega-CD backup RAM is saves\scd_U.brm / scd_E.brm / scd_J.brm (one per
  region, like a real console) and cart.brm for the RAM cartridge.
  Save states go in states (.st0 to .st9).

Settings (sega-xbox.ini next to default.xbe)
  games_dir= (up to 8), bios_dir=, save_dir=, state_dir=
  refresh=auto, 50 or 60 for the game list.
  picture=tv fills the width of the screen like a real console, whether the
  game is 256 or 320 pixels wide. picture=pixel keeps every pixel the same
  size (256-pixel games are narrower). The Game Gear keeps its own shape.
  video=pal50 sends PAL 50 Hz to the TV while a PAL game runs, also on an
  NTSC console, so PAL games scroll smoothly. Nothing is written to the
  EEPROM. Turn it on in Settings or the game menu: the first time it asks
  if you can see the picture and goes back by itself if you don't press A.
  sound=on/off.
  sega-xbox.log is written each run; send it if something goes wrong. It
  has the time each frame takes every ten seconds, which shows whether a
  game is too slow for the Xbox.

Licence: the front end is MIT (LICENSE). Emulation by Genesis Plus GX
(LICENSE-GenesisPlusGX.txt): free for non-commercial use only.
