# Super Mario Galaxy DS: roadmap

Target: the whole of Super Mario Galaxy on a **regular Nintendo DS** (4 MB RAM, 67 MHz ARM9), not DSi only: title,
file select, prologue, the Observatory opening up dome by dome, all galaxies, 120 stars, the ending and what comes after.
The order of events and the unlock rules follow the decompiled game, [Petari](https://github.com/SMGCommunity/Petari).

Base: the game code of [smg-gba](https://github.com/TobiasFriedly/smg-gba), drawn by the DS 3D hardware instead of the
GBA software renderer.

**Where it stands:** 7 of 42 galaxies, 38 of 120 stars, and the Observatory with one working dome. Title,
save files and unlocking are in; there is no story yet. Steps 6 to 10 are the way from there to the full game.

| Step | |
|---|---|
| 0 to 3: groundwork, Mario, levels, HUD, menus, sound | done |
| 4: bosses, looks and speed of the galaxies that are in | done, except for checks on a real DS and by a person |
| 5: title, save files, progression | main part done, not yet tried on a real DS |
| 6: a converter for any galaxy, with automatic polygon reduction | **in progress** |
| 7 to 9: story, the rest of the 120 stars, after the ending | to do |
| 10: title, file select and maps that look like the original's | to do, once every galaxy and star is in |

Status words: **done** = built and checked in melonDS in DS mode. It also runs on a real DS from a flashcart (see
step 4), where not everything has been checked.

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
- [x] Up to four sound effects at once besides the music (the GBA version has one). Each has its own hardware channel. Mario's jump
      and hurt sounds replace each other, and when all four are taken the least important, oldest one makes room.
      Recorded in the emulator: all four heard together with the music, nothing clipped
- [x] Saving to `smg-ds.sav` on the SD card: stars, lives, star bits, coins. Needs a flashcart or emulator with DLDI
- [x] Someone listened: "sounds seem to work"
- [x] The title camera circles Mario
- [x] Stylus as star pointer: collects star bits, holds on to Pull Stars, shoots star bits with L, picks in the galaxy
      map and mission select (first tap points, second chooses). Cannons: the stylus aims, A shoots. Not tried yet: cannons


## 4. Bosses and polish of the galaxies that are in (done in melonDS, except where unticked)

Every fight has to start, take damage, end, and hand over its star, with its cutscenes, music and frame rate checked.

Played by a bot in melonDS (`-DBOSS_BOT`, below), from Mario walking into the arena to the star in the Observatory:

- [x] Dino Piranha (Good Egg 1, speed run 4)
- [x] King Kaliente (Good Egg 3)
- [x] Mandibug stack (Honeyhive 2) and Bugaboom (Honeyhive 3)
- [x] Baron Brrr (Freezeflame 1). Fell to 30 fps: the search for the ground asked too much of the collision each tick
- [x] Major Burrows (Gusty Garden 2, daredevil run 4). The camera ran into the planet: its two camera types were missing
      in the level converter
- [x] Kamella (Deep Dark 1, daredevil run 4), except that the bot does not always land the last hit. Fell to 30 fps: switches walked all objects, the camera sent out 40 rays a frame
- [x] Drawing time won back, about 15% in ordinary views: each command word goes out with its parameters in one `stm` (follows the
      hardware rule below, and works on a real DS), objects are sent as triangle strips, textures and hidden
      ground are looked up directly, unchanging objects keep their converted points
- [x] The other missions toured by the bot: Mario next to every group of objects, no crashes, stars taken where he can
      reach them. All six purple coin missions: the star comes with the last coin
- [x] Light and shadows on the levels: the original models carry a colour painted at every corner (the GBA version leaves it
      out). `tools/light.py` and `light.c` fit it to the simpler DS levels, and the 3D hardware multiplies it with the texture.
      Lava and the outer ground of Freezeflame have none in the original either
- [x] Rounder ground: up to 30% more triangles, placed where the original surface bends or its light changes. Good Egg 15%,
      Freezeflame 20%, Buoy Base none, because memory or time is used up there. Points move at most 12 units (Mario is about
      155 tall), as he still walks on the simple collision ground
- [x] The light and the rounder ground on a real DS
- [x] Rosalina from the original model: 879 triangles instead of 248, with her own pictures (`tools/hires.py`)
- [x] The seven bosses from the original models: 690 to 780 triangles instead of 194 to 400, with their own pictures and painted
      shading (`FITTED` in `tools/hires.py`: one recipe each). A level loads only the model its mission needs
      (`stage_load_model`), into the place Rosalina's has in the Observatory. Costs 0.4 to 1.2 ms a frame.
      Not in: Burrows' other three faces, Dino Piranha's tail and petals (the game draws those as figures of their own)
- [x] Rosalina's right arm: the GBA version plays `wait` and `talk`, leftovers on the disc for an older skeleton without her
      wand, which twisted the arm up. Now `waita` and `talka`, as in the original (`STALE` in `tools/asset_construction/figures.py`,
      so the GBA build has it too). All other figures were checked: their animations fit
- [x] The energy ball of the Observatory (`gx_core` in `render.c`): flowing noise, glow and rings of light in the original's colours.
      It has the original's seven sizes and colours, one per Grand Star; for now always the last, until step 5 counts them
- [x] Memory: the reserve for character meshes never existed, as the compiler removed the `malloc` that measured it. Full
      levels now keep about 190 KB free
- [ ] The four effects, Rosalina, the bosses and the energy ball on a real DS
- [ ] A few places still drop below 60 fps: around the tower of Buoy Base, two rooms of Freezeflame 3
- [ ] Played by a person: the tour does not solve a mission (rabbits, penguin race, cages, ghost races),
      and nobody has listened to the boss music on the DS
- [x] Runs on a real DS from a flashcart (one tried). First try (2026-12-24, one flashcart): black screen, the first second of the
      Observatory music repeating. Not reproduced in melonDS, also not with the game read from a slow virtual SD card or
      with memory full of junk. Changed after it: the card is set up only once, failed card accesses are
      tried again, no save is written before something changes, the 3D command queue is never written to when full, and
      the lower screen lists the start-up steps and reports where the game hangs (`ds_step`, `watch` in `system.c`)
      Second try, with the freeze report: a picture with broken level geometry, then "3D hardware stuck" (status 08950100),
      card reads all fine. `fifo_words` sent several commands with one `stm`, which the real hardware does not allow (one
      command word per store instruction, says GBATEK); a polygon left incomplete then locks the 3D hardware up. melonDS
      does not have that rule. Changed to one store per word, and with that it works on the DS
- [x] Public fork, without any game assets: [smg-ds-ai](https://github.com/HDErick/smg-ds-ai)

## 5. The frame of the game: menus, save files, progression (main part done)

Comes before new galaxies, so that each one added later drops into its place.

- [x] Title screen with the original's logo (`tools/title.py`), then **file select** on the lower screen: six files with stars,
      star bits and lives; copy and delete. The save format has a version number (`source/ds/save.c`), today's `smg-ds.sav` is
      carried over as file 1, and a file from a later version is left alone
- [x] One table of all 42 galaxies: dome, stars, comet missions, needed star count (`source/game/game/progress.c`; written
      by hand from the disc's star table and Petari's `GameEventFlagTable` and `GalaxyCometScheduler`)
- [x] Galaxies not in the port yet are shown as such. Their stars do not block the way: the needed counts are lowered
      by the stars that cannot be had yet, and go back to the original as galaxies come in.
      `tools/progress_check.c` plays the rules 20,000 times at random and fails if a game gets stuck
- [x] Missions unlock one after the other; hidden stars and comets stay hidden until found
- [x] Prankster comets by Petari's timetable (now from 5 stars instead of 13; purple comets after the last Grand Star). The
      original only moves them on for 20 star bits at the Comet Luma. Here every star brought back does it too, and the 20
      star bits are paid in the pause menu, until the Luma is in
- [x] All six domes open with their Grand Star (or the stars that stand for it); the energy ball grows with them
- For now the domes after the Terrace show a list on the lower screen; their rooms and maps are in step 10
- [ ] The Observatory's lights come on dome by dome
- [x] Pause menu and star list; the test menu, the level key and "everything open" are a build option (`-DTEST_MENU`)
- [ ] Event flags: Grand Stars and opened galaxies are kept; first visits, tutorials and star bits given to Lumas are not yet
- [ ] Hungry Lumas: 400 to 1600 star bits for the seven galaxies they turn into (none of those is in the port yet)
- [ ] Try all of it on a real DS

## 6. A converter for any galaxy (in progress)

The levels in the port came with hand-made recipes for their geometry (`asset_construction/stages/*.pak`). The other 35 galaxies have none.
What is already general: placement, gravity, cameras, rails and areas are read from the disc for any galaxy
(`GalaxyLines` in `tools/asset_construction/stages_galaxy.py`).

- [ ] The glass shell of Deep Dark's marble planet: half of its pieces are missing and the rest is white, as in the GBA version
- [ ] Planet models (J3D) straight from the disc to DS display lists, textures to 16 colours
- [ ] **Automatic polygon reduction**, in place of the hand-made recipes: every model of a level is simplified by a tool that keeps
      outlines, texture seams and painted light, with a budget per level so that no view goes over the limits measured below
- [ ] Collision from the original collision files
- [ ] Checked by converting a galaxy that exists already and comparing the two
- [ ] More than 32 MB: new levels, models and music as files of their own instead of in the 32 MB cartridge window
- [ ] Report per galaxy: which objects the engine does not know yet
- [ ] Camera types that the converter still replaces by a camera with a fixed direction. In galaxies of the port:
      INWARD_TOWER (Observatory, Beach Bowl, Honeyhive, Freezeflame), WATER_PLANET and WATER_PLANET_BOSS (Beach Bowl),
      MTXREG_PARALLEL (Bugaboom), GROUND, INNER_CYLINDER and TWISTED_PASSAGE (Deep Dark), RAIL_FOLLOW, RAIL_WATCH, TRIPOD_PLANET,
      FOO_FIGHTER, and CHARMED_VECREG outside boss fights. Elsewhere also TRIPOD_BOSS_JOINT, 2D_SLIDE, CHARMED_TRIPOD_BOSS,
      RACE_FOLLOW, INWARD_SPHERE, FOO_FIGHTER_PLANET

## 7. The way to the ending

The galaxies without which the story cannot be finished, in the order they are played. 60 stars are needed for the last one.

- [ ] Prologue: Star Festival at Peach's castle (`PeachCastleGardenGalaxy`), then Gateway (`HeavensDoorGalaxy`): rabbits,
      learning to spin, first Grand Star
- [ ] Observatory story: Rosalina, Polari, the first dome, Luigi
- [ ] Dome 1: Bowser Jr.'s Robot Reactor (Megaleg)
- [ ] Dome 2: Bowser's Star Reactor (Bowser 1), with Space Junk and Battlerock for the stars
- [ ] Dome 3: Bowser Jr.'s Airship Armada
- [ ] Dome 4: Bowser's Dark Matter Plant (Bowser 2), with Dusty Dune
- [ ] Dome 5: Bowser Jr.'s Lava Reactor (King Kaliente again)
- [ ] Bowser's Galaxy Reactor (Bowser 3), ending, credits

## 8. The rest of the 120 stars

- [ ] Large galaxies: Ghostly, Gold Leaf, Sea Slide, Toy Time, Dreadnought, Melty Molten
- [ ] Small galaxies: Loopdeeloop, Flipswitch, Rolling Green, Hurry-Scurry, Bubble Breeze, Honeyclimb, Bonefin, Matter Splatter
- [ ] Hungry Luma galaxies: Sweet Sweet, Sling Pod, Drip Drop, Bigmouth, Sand Spiral, Boo's Boneyard, Snow Cap
- [ ] Trial galaxies: Rolling Gizmo, Loopdeeswoop, Bubble Blast
- [ ] New kinds of play they need: ray surfing, star ball, Boo and Spring Mario, flying Mario, bubble, 2D parts

## 9. After the ending

- [ ] Purple coins on the Observatory, Luigi's missions and letters, the library with Rosalina's story, 120 stars, playing as Luigi,
      Grand Finale (star 121)

## 10. Menus that look like the original's

Wanted by the project's owner, after every galaxy and star is in. Until then the plain menus of step 5 do the job.

- [ ] Title: the logo on the dark starry sky, instead of over the Observatory
- [ ] File select: the six files as small planetoids in space, each with the head of its character (Mario, Luigi, Yoshi, Toad, Peach
      and so on) to choose from; copy and delete there
- [ ] Rooms and galaxy maps for the domes after the Terrace, and the map of the whole universe
- [ ] Pause menu, star list and messages in the original's style

## The whole game in numbers

Counted on the disc and in Petari. *Needs*: stars before it opens; Hungry Luma galaxies cost star bits instead. *New objects*: kinds of
objects that no level in the port uses yet (scenery included), a measure of the work.

| Dome | Galaxy | Name in Petari | Stars | Needs | New objects | In the port |
|---|---|---|---|---|---|---|
| Start | Gateway | `HeavensDoor` | 2 | 0 | 40 |  |
| 1 Terrace | Good Egg | `EggStar` | 6 | 1 |  | yes |
|  | Honeyhive | `HoneyBeeKingdom` | 6 | 3 |  | yes |
|  | Loopdeeloop | `SurfingLv1` | 1 | 5 | 14 |  |
|  | Flipswitch | `FlipPanelEx` | 1 | 7 | 5 |  |
|  | Bowser Jr.'s Robot Reactor | `TriLegLv1` | 1 | 8 | 41 |  |
|  | Sweet Sweet | `BeltConveyerEx` | 1 | 7, 400 bits | 13 |  |
| 2 Fountain | Space Junk | `StarDust` | 6 | 9 | 58 |  |
|  | Rolling Green | `TamakoroExLv1` | 1 | 11 | 13 |  |
|  | Battlerock | `BattleShip` | 7 | 12 | 66 |  |
|  | Bowser's Star Reactor | `KoopaBattleVs1` | 1 | 15 | 24 |  |
|  | Hurry-Scurry | `BreakDownPlanet` | 1 | 18 | 2 |  |
|  | Sling Pod | `CocoonEx` | 1 | 400 bits | 12 |  |
| 3 Kitchen | Beach Bowl | `HeavenlyBeach` | 6 | 16 |  | yes |
|  | Bubble Breeze | `CubeBubbleExLv1` | 1 | 19 | 19 |  |
|  | Ghostly | `Phantom` | 6 | 20 | 70 |  |
|  | Bowser Jr.'s Airship Armada | `KoopaJrShipLv1` | 1 | 23 | 22 |  |
|  | Buoy Base | `OceanFloaterLand` | 2 | 30 |  | yes |
|  | Drip Drop | `TearDrop` | 1 | 600 bits | 10 |  |
| 4 Bedroom | Gusty Garden | `CosmosGarden` | 6 | 24 |  | yes |
|  | Freezeflame | `IceVolcano` | 6 | 26 |  | yes |
|  | Dusty Dune | `SandClock` | 7 | 29 | 79 |  |
|  | Bowser's Dark Matter Plant | `KoopaBattleVs2` | 1 | 33 | 49 |  |
|  | Honeyclimb | `HoneyBeeEx` | 1 | 42 | 11 |  |
|  | Bigmouth | `FishTunnel` | 1 | 800 bits | 9 |  |
| 5 Engine Room | Gold Leaf | `ReverseKingdom` | 6 | 34 | 30 |  |
|  | Sea Slide | `OceanRing` | 6 | 36 | 26 |  |
|  | Toy Time | `Factory` | 6 | 40 | 78 |  |
|  | Bowser Jr.'s Lava Reactor | `FloaterOtaKing` | 1 | 45 | 9 |  |
|  | Bonefin | `SkullShark` | 1 | 55 | 12 |  |
|  | Sand Spiral | `TransformationEx` | 1 | 1000 bits | 14 |  |
| 6 Garden | Deep Dark | `OceanPhantomCave` | 6 | 46 |  | yes |
|  | Dreadnought | `CannonFleet` | 6 | 48 | 68 |  |
|  | Matter Splatter | `DarkRoom` | 1 | 50 | 14 |  |
|  | Melty Molten | `HellProminence` | 6 | 52 | 92 |  |
|  | Boo's Boneyard | `TeresaMario2D` | 1 | 1200 bits | 14 |  |
|  | Snow Cap | `SnowCapsule` | 1 | 1600 bits | 8 |  |
| Centre | Bowser's Galaxy Reactor | `KoopaBattleVs3` | 1 | 60 | 47 |  |
| Trials | Rolling Gizmo | `TamakoroExLv2` | 1 | green stars | 21 |  |
|  | Loopdeeswoop | `SurfingLv2` | 1 | green stars | 10 |  |
|  | Bubble Blast | `CubeBubbleExLv2` | 1 | green stars | 18 |  |
| After 120 | Grand Finale | `PeachCastleFinal` | 1 | 120, twice | 11 |  |

841 kinds of objects in all are new, most of them scenery that the converter of step 6 has to take care of. Many are shared.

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

- Without SD card access nothing is saved; the lower screen says so.

## Test options

`DEFS="..." OUT=name bash build.sh`: `-DSTATS` (numbers on the lower screen),
`-DTEST_MENU` (everything open, the GBA version's test menu, SELECT = next level, nothing announced), `-DFROM_TITLE` (`AUTOTEST` starts at the title),
`-DFIRST_STAGE=n -DFIRST_MISSION=n`,
`-DAUTOTEST={frame,keys},...`, `-DTEST_OPEN=statement`, `-DLOOK_AT=type,which,distance,height,seconds[,lift]`, `-DCORE_LOOK=n` (energy ball, 0 to 6),
`-DLOOK_MARIO=distance,height,sideways`, `-DAUTOTOUCH={frame,x,y},...` (x < 0: lifted), `-DTEST_TICK=statement`,
`-DHOP=frames`, `-DSTATS -DSLOW` (the slowest frames), `-DOLD_MODELS`, `-DGALLERY=firstpage` (old and new objects side by side), `-DTITLE_SPEED=n`, `-DSWEEP=first,count`, `-DSTATS -DSOUND_TEST=1463` (1232 for effects).

`-DSTATS -DBOSS_BOT`: the game plays by itself. In a mission with a boss it fights and takes the star; in any other it stands
Mario next to the objects one after the other, notes where frames take longer than 16 ms (`SLOW id/ms`), then goes for the
star, and carries on with the next mission. `-DBOT_NO_SWITCH`: the fight is started by Mario walking into its area instead of
by its switch. `-DBOT_CAMERA`: camera numbers every second. `-DBOT_STAY`: Mario stays at the object whose id is the fourth
number of `bot_mission` (`source/game/boss_bot.c`).

`-DSTATS -DSAMPLE=microseconds`: a profiler, for frames whose game logic takes longer than that (`-DSAMPLE_DRAW`: whose drawing does).
Lists pieces of 128 bytes of code and how often the processor was found there; `i` means instruction memory.

## Not for publishing

The ISO, the toolchain, `nitrofs/`, `build/`, `*.nds` and the GBA build output contain game data or
third-party packages. They stay out of any public repository.
