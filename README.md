# NCAA Football 06, native Windows build

The original Xbox game (`DEFAULT.XBE`), statically recompiled to C with
[xboxrecomp](https://github.com/sp00nznet/xboxrecomp) and built as an x64
Windows program. The game's own Direct3D runs recompiled; the graphics commands
it writes are drawn with Direct3D 11. Window and controllers: SDL3. The game's
data is read from the unpacked disc in `../game_files`; none of it is in the exe.
Started from the NHL 2K5 port's program.

## Setting up from this repository

This repository holds no game files and no code made from them. You need your own
copy of the game (the original North American Xbox disc); the C code of the game
itself (`src/recomp/gen`) is generated on your machine and is never committed.

You need Windows, Visual Studio with the C++ desktop tools, CMake 3.20 or later,
Python 3.10 or later with `pip install capstone`, SDL3's Visual C++ development
package (3.4.10 used here) and the Dear ImGui sources (1.91.9b). For PowerShell:

1. In an empty folder, get the parts side by side:

       git clone https://github.com/dennis48326/SATURDAYNIGHTLIGHTS.git ncaa06
       git clone https://github.com/sp00nznet/xboxrecomp.git
       git -C xboxrecomp checkout e71693bb389e604cefd2f39dc35cc18b1a8ff5c2
       git -C xboxrecomp apply ../ncaa06/toolkit/xboxrecomp.patch
       Copy-Item -Recurse ncaa06/analysis analysis

2. Unpack your own disc image into `game_files` beside them:

       cd xboxrecomp
       py -3 -m tools.xiso unpack <disc image>.iso -o ../game_files

3. Generate the game's code (still in xboxrecomp; `analysis/regen.sh` is the same
   for Git Bash, without the first line):

       py -3 -m tools.xbe_parser ../game_files/DEFAULT.XBE --json ../game_files/default_analysis.json
       py -3 -m tools.disasm ../game_files/DEFAULT.XBE --text-only --extra-sections "D3D,XGRPH,XNET,XONLINE,D3DX,DSOUND,XPP,DOLBY" --seed-functions ../analysis/seed_functions.json
       py -3 -m tools.func_id ../game_files/DEFAULT.XBE
       py -3 -m tools.abi_analysis ../game_files/DEFAULT.XBE
       cd ..
       py -3 analysis/apply_xdk_names.py
       cd xboxrecomp
       py -3 -m tools.recomp ../game_files/DEFAULT.XBE --all --split 250 --gen-dir ../ncaa06/src/recomp/gen --exclude-manual ../ncaa06/src/hle.c

4. Build (about 15 minutes the first time):

       cd ../ncaa06
       cmake -S . -B build -A x64 -DNCAA_SDL3_DIR=<SDL3 folder>/cmake -DNCAA_IMGUI_DIR=<Dear ImGui folder>
       cmake --build build --config RelWithDebInfo --parallel --target ncaa06

5. Start `build/RelWithDebInfo/ncaa06.exe`.

## Status (2026-12-28)

Works, seen in test runs driven by a scripted pad:

- EA and THX intros, title, menus, Play Now with team and controller select,
  studio intro, coin toss, kickoff, plays, penalties, field goals.
- About ten minutes of one game in one sitting, no crash, 60 fps.
- A profile saves and is loaded at the next start.
- Sound: recorded and measured (steady level, no clipping), not listened to.

Not checked yet: a whole game to the end, halftime and quarter changes,
dynasty and the other modes past their first screens (Race for the Heisman
opens), online, the keyboard, real controllers, more than one player,
antialiasing, vibration.

## Playing

`build/RelWithDebInfo/ncaa06.exe` opens the launcher; KICKOFF (or Enter, or START on
a gamepad) starts the game, Escape in the game goes back to the launcher. It finds
`game_files` in a folder above it. Saves are in `../saves`. F11: full screen. What the program prints goes to
`ncaa06.log` beside the exe.

A controller works as the Xbox pad. Keyboard: arrows = D-pad, WASD = left stick,
IJKL = right stick, Z X C V = A B X Y, Q E = White Black, 1 3 = triggers,
Enter = START, Backspace = BACK, Shift / Ctrl = stick clicks.

The launcher's pages: GAME DAY (game files, unpacking a disc image, sound), DISPLAY,
GRAPHICS, CONTROLS, SCHOOL COLORS (the launcher's own). It keeps them in `ncaa06.ini`
beside the exe, `name=value` lines:

| name | value |
|---|---|
| `game`, `saves` | folders |
| `window` | window size, such as `1280x960` |
| `fullscreen` | `1` |
| `resolution` | render scale: `auto` (default), `1`, `2`, ... |
| `msaa`, `aniso` | `2`, `4`, `8`; up to `16` |
| `aspect` | `4:3` (default), `16:9` (the game's own widescreen: a wider camera), `stretch` |
| `mute` | `1` |
| `launcher` | `0`: straight into the game (`--launcher` opens it anyway, `--no-launcher` skips it) |
| `colors` | the launcher's colors: `cardinal-gold`, `blue-maize`, ... (`kSchools`) |

## Building

`analysis/` is used from the folder above this one (step 1 copies it there). Git Bash: `analysis/regen.sh` makes the game's C code
(`src/recomp/gen`, about 6 minutes), `analysis/build.sh` builds (about 10 the
first time). The toolkit in `../xboxrecomp` is upstream plus
`toolkit/xboxrecomp.patch`.

Never commit `game_files`, the disc image or `src/recomp/gen`.

## Speed

60 fps in play at 3x with 8x antialiasing and 16x filtering (Ryzen 9 3900X, RTX 2080
SUPER): in 4 minutes of plays 99% of the frames came within 17.4 ms of the one before,
43 of 14,242 later than 25 ms. The graphics card is about a third busy; the speed
depends on the processor, not on these settings. About once a play, at the cut to the
play selection, the picture stands for some 0.2 s: the game's own database queries
(0x55E30, 0x515F0), with nothing being drawn. Not solved.

`analysis/bench.sh <name> <scale> [VAR=value ..]` measures plays (`NCAA_FRAME_LOG=1`,
[FRAMEF] lines) and `analysis/benchsum.py` sums them up. What made the frames even:

- The game and the drawing run side by side (`hle.c`, KickOff): every kickoff waited
  until all drawing so far was done. `NCAA_FLUSH_WAIT=1`: the old way.
- A frame is shown at the vblank, not when its drawing ends, and one that is late
  waits for the next (`RECOMP_FLIP_PACING=edge`); the walk stops at a held flip.
  The vblank a frame began in was never noted in the DMA walk, so that rule had not
  worked.

## What this game needed

- `lifter.py`: jump tables of more than 256 entries (its script engine's has 566).
- `analysis/seed_functions.json`: functions reached only through tables of
  pointers (`analysis/scan_gaps.py write` finds them): the controller driver's
  start, the C library's maths cases.
- `NtQueryInformationFile` class 6 and `NtQueryVolumeInformationFile` class 1.
  Without them GetFileInformationByHandle failed, and the game's copies of its
  data on the cache drive were 6 bytes long: it hung after START.
- The semaphore the GPU writes is found through the game's own D3D device.
- 2D blits and frames the CPU writes (the movies).
- Triangles cut at the near plane are cut in double precision: the field's
  layers lie one or two depth units apart.
- No depth writes with the depth test off: the sky and ground hid the field.
- Batches at one depth are drawn at exactly that depth (`depth_range` in
  `gfx_d3d11.c`): Direct3D's rounding made the field's layers flicker through
  each other and broke the players' shadows into shards. `NCAA_OLD_DEPTH=1`
  brings the fault back for comparison.
- Fixed-function draws get their fog input (`ffp_fog_distance`), and drawing from
  arrays leaves the last vertex's attributes as the current values
  (`keep_last_vertex`, as the hardware and xemu do): the receiver icons before
  the snap were flat fog colour without both.
- The user's video settings in `AvSendTVEncoderOption`'s TV word: without the
  widescreen bit Direct3D refused the game's widescreen device, and with 16:9 it
  waited for ever on a black screen.
- Leaving (`main.c`, `leave_filter` and `leave_game`): the runtime cannot be set up
  twice in one process, so Escape waits for a save being written (at most 15 s),
  starts `ncaa06.exe --launcher` and ends this process.

## Testing

`analysis/play.sh start | do A | see <name> | stop` drives a running game with a
scripted pad and takes screenshots; `analysis/to_game.sh` goes to a kickoff.
`src/launcher.cpp` (+ `varsity.inc` the lettering, `disc_image.inc`): tests with
`NCAA_LAUNCHER_TEST`, `_SHOT`, `_MOUSE`, `_IMAGE` (`launcher.h`), and `NCAA_LAUNCHER_NEXT`,
the `_TEST` of the launcher after Escape. `analysis/roundtrip.sh`: launcher, game, Escape,
launcher, Escape while loading, close.

`analysis/build.sh` links in `build/test` and copies to `build/RelWithDebInfo`, so a
running game doesn't stop a build; test runs use `build/test` and their own saves
(`analysis/test_saves`). `analysis/icons.sh <name>` takes the receiver icons (black
button held). `NCAA_PICK_TEX=<from>-<to>` makes NCAA_PICK follow a texture.
`analysis/pairs.sh <prefix> <count>` takes pairs of back-to-back frames through a
drive and `analysis/framediff.py` shows what changed between two (flicker).
`NCAA_PICK=<frame>:<x>,<y>` lists every draw over a pixel with the colour and
depth it left. `RECOMP_MISSING_FILES=1` logs file reads.

## Licence

MIT, see `LICENSE`. It covers this repository's own code, not the game, which belongs
to its publishers. Parts by others keep their own terms: `toolkit/` (the xboxrecomp
patch: MIT, with some files LGPL-2.1-or-later; the licences are in that folder) and
`src/recomp_manual.c`, which started as xboxrecomp's template (MIT,
`toolkit/LICENSE.xboxrecomp`).
