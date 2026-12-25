# Super Mario Galaxy DS: roadmap

Target: a **regular Nintendo DS** (4 MB RAM, 67 MHz ARM9), not DSi only.
Base: the game code of [smg-gba](https://github.com/TobiasFriedly/smg-gba), drawn by the DS 3D hardware
instead of the GBA software renderer.

Status words: **done** = built and checked in melonDS in DS mode. It also runs on a real DS from a flashcart (see step 4), where not everything has been checked.

## 0. Groundwork (done)

- [x] GBA version builds on Windows without WSL
- [x] Stage converter (`tools/convert.py`): geometry to DS display lists, textures to 16 colours
- [x] Viewer: all nine levels load and draw at 60 FPS from their starting points
- [x] Sweep of 128 camera views per level (table below)

## 1. Mario playable in the Observatory (done in melonDS)

- [x] Data on demand: reads of the cartridge area raise an exception and are served from a 320 KB page cache
      (`source/ds/rom.c`). `tools/keep_base.py` prepares the compiled game code so that this also works in melonDS
- [x] Game logic linked and running on the ARM9
- [x] Input, timing and vblank on DS hardware
- [x] Stage and character drawing with the DS 3D hardware, driven by the game's own camera
- [x] Mario walks, jumps and stands on the ground; the camera follows
- [ ] Movement compared side by side with the GBA version (same input, same positions)

## 2. Enemies, objects, more levels (done in melonDS, except where unticked)

- [x] Character textures and poses streamed through a cache
- [x] Triangle strips and per-level detail limits
- [x] Level changes during play: 9 levels x 6 mission slots loaded in turn (54 loads), at most 1986 of 2671 KB of
      memory in use
- [x] Scenery that belongs to certain missions only
- [x] See-through water, scrolling surfaces, blue view under water
- [x] Buoy Base ocean, candle flames, marble planet glass (compared with the GBA version from the same camera)
- [x] Ground between the flowers in Gusty Garden (the GBA version has these holes too) and black speckles on bushes
- [x] Kamella's barrier and the trapeze ropes, compared with the GBA version (Beach Bowl's trapeze was not in view)
- [x] Buoy Base gets darker with depth
- [x] Objects coming into view are read from the cartridge over several frames, and memory a level leaves over holds
      more cartridge pages. When Mario is put at another object every 100 frames, the slowest frames take 16 ms
- [x] Detailed Mario (640 triangles) and pipes (260), made from the original models by `tools/hires.py`; the simple
      ones remain for far away
- [x] The same for Bee Mario (665 triangles) and Cosmic Mario (480); Fire, Ice and Rainbow Mario use the detailed Mario
- [x] 184 objects and enemies with up to 1.8 times as many triangles, rounded after the original models
      (`tools/objects.py`). Used close by, and given up first when a scene gets too heavy. Drawing took at most 5% longer
      in the three scenes compared. Not improved: bushes, flowers and a few figures that did not follow their animation
- [x] Draw distance adapts to the load: full level detail up to 4 times as far, objects up to 5200 units (was 3200)

## 3. HUD, menus, sound (done in melonDS, except where unticked)

- [x] HUD on the top screen, in place on 256x192
- [x] Lower screen: galaxy, mission and controls; the pause menu (START)
- [x] Title, conversations, galaxy map, mission select, star-get sequence, game over
- [x] Skies, fades, black bars and the round wipe, all done by the 2D hardware
- [x] Music: what the sound hardware puts out was recorded inside the emulator and matches the decoded track
- [x] Sound effects play (one at a time, as on the GBA); the same recording check gave 85% in its one usable sample
- [x] Saving to `smg-ds.sav` on the SD card: stars, lives, star bits, coins. Needs a flashcart or emulator with DLDI
- [x] Someone listened: "sounds seem to work"
- [x] The title camera circles Mario
- [x] Stylus as star pointer: collects star bits, holds on to Pull Stars, shoots star bits with L, picks in the galaxy
      map and mission select (first tap points, second chooses). Cannons: the stylus aims, A shoots. Not tried yet: cannons


## 4. All levels, bosses, polish

- [ ] Every level and boss played through
- [x] Runs on a real DS from a flashcart (one tried). First try (2026-12-24, one flashcart): black screen, the first second of the
      Observatory music repeating. Not reproduced in melonDS, also not with the game read from a slow virtual SD card or
      with memory full of junk. Changed after it: the card is set up only once, failed card accesses are
      tried again, no save is written before something changes, the 3D command queue is never written to when full, and
      the lower screen lists the start-up steps and reports where the game hangs (`ds_step`, `watch` in `system.c`)
      Second try, with the freeze report: a picture with broken level geometry, then "3D hardware stuck" (status 08950100),
      card reads all fine. `fifo_words` sent several commands with one `stm`, which the real hardware does not allow (one
      command word per store instruction, says GBATEK); a polygon left incomplete then locks the 3D hardware up. melonDS
      does not have that rule. Changed to one store per word, which costs up to 2 ms a frame. With that it works on the DS
- [ ] Win the time back by sending each command word and its parameters with one `stm`
- [x] Public fork, without any game assets: [smg-ds-ai](https://github.com/HDErick/smg-ds-ai)

## Measured: how close each level is to the DS limits

Per frame the DS draws at most 2048 polygons and 6144 vertices. Past that, it drops whatever is sent last
(here, the farthest scenery). 32 positions x 4 directions per level, stage geometry only, triangle strips,
full-detail distance 3500 unless noted:

| Level | Most polygons | Most vertices | Slowest frame | Views over the limit |
|---|---|---|---|---|
| Observatory | 349 | 907 | 2.1 ms | 0 |
| Honeyhive | 859 | 2149 | 4.8 ms | 0 |
| Good Egg | 1092 | 2815 | 6.2 ms | 0 |
| Honeyhive tower | 1293 | 3271 | 6.2 ms | 0 |
| Beach Bowl at 3500 | **2048** | 4861 | 11.4 ms | **10 of 128** |
| **Beach Bowl at 2000 (used)** | 1263 | 3034 | 6.5 ms | 0 |
| Freezeflame | 1483 | 3650 | 7.5 ms | 0 |
| Buoy Base | 518 | 1368 | 3.6 ms | 0 |
| Deep Dark at 3500 | **2048** | 6014 | 14.9 ms | **6 of 128** |
| **Deep Dark at 2000 (used)** | 1416 | 4110 | 7.7 ms | 0 |
| Gusty Garden | 555 | 1401 | 3.7 ms | 0 |

A 60 FPS frame lasts 16.7 ms, and game logic and characters need part of it. The distances per level in
`stages[]` (`source/ds/render.c`) are where it starts; `gx_tune` then moves it with the load. Crowded places (the crates
by Deep Dark's ghost ship) still reach the limit for a frame now and then, and can drop below 60 FPS.

## Known problems

- SELECT jumps to the next level: a test key kept from the GBA version, as is the "Galaxy Test Menu".
- Without SD card access nothing is saved; the lower screen says so.

## Test options

`DEFS="..." OUT=name bash build.sh`: `-DSTATS` (numbers on the lower screen), `-DFIRST_STAGE=n -DFIRST_MISSION=n`,
`-DAUTOTEST={frame,keys},...`, `-DTEST_OPEN=statement`, `-DLOOK_AT=type,which,distance,height,seconds`,
`-DLOOK_MARIO=distance,height,sideways`, `-DAUTOTOUCH={frame,x,y},...` (x < 0: lifted), `-DTEST_TICK=statement`,
`-DHOP=frames`, `-DSTATS -DSLOW` (the slowest frames), `-DOLD_MODELS`, `-DGALLERY=firstpage` (old and new objects side by side), `-DTITLE_SPEED=n`, `-DSWEEP=first,count`, `-DSTATS -DSOUND_TEST=1463` (1232 for effects).

## Not for publishing

The ISO, the toolchain, `nitrofs/`, `build/`, `*.nds` and the GBA build output contain game data or
third-party packages. They stay out of any public repository.
