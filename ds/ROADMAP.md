# Super Mario Galaxy DS: roadmap

Target: the whole of Super Mario Galaxy on a **regular Nintendo DS** (4 MB RAM, 67 MHz ARM9), not DSi only: title,
file select, prologue, the Observatory opening up dome by dome, all galaxies, 120 stars, the ending and what comes after.
The order of events and the unlock rules follow the decompiled game, [Petari](https://github.com/SMGCommunity/Petari).

Base: the game code of [smg-gba](https://github.com/TobiasFriedly/smg-gba), drawn by the DS 3D hardware instead of the
GBA software renderer.

**Where it stands** (2026-12-30): every galaxy except the Grand Finale can be entered, walked through and left with a star. 11 of 42 play much as they should. The other 30
have the original's ground, sky, music, bosses of the domes, power-ups and by now most of their enemies, but not yet everything: some missions still start with their
star in place, because the boss, race or character that brings it is missing. The star ball, the bubble and Bowser's three fights now follow the original. There is no story yet.

| Step | |
|---|---|
| 0 to 3: groundwork, Mario, levels, HUD, menus, sound | done |
| 4: bosses, looks and speed of the galaxies that are in | done, except for checks on a real DS and by a person |
| 5: title, save files, progression | main part done, not yet tried on a real DS |
| 6: a converter for any galaxy, with automatic polygon reduction | works, first new galaxy in; open points under "Known limitations" |
| 7: the way to the ending | **in progress**: playable from Gateway to the credits; domes 1 to 5 have their original bosses, and Bowser fights after the original's code. The story in between is missing |
| 8: the rest of the 120 stars | **in progress**: every level is in, all three rides are the original's, 45 more kinds of enemies and objects since 2026-12-29. What each galaxy still lacks is in the last table |
| 9: after the ending | to do |
| 10: title, file select and maps that look like the original's | title and file select **done** on 2026-12-29 in melonDS, not yet tried on a real DS; dome maps and pause menu to do |
| 11: the pre-rendered cinematics | the film before the last galaxy, the ending and the credits are in; the prologue is missing |
| 12: every power-up | 7 of 8 are in, Boo and Spring since 2026-12-29; flying Mario is missing |
| 13: all the music | **all 74 tracks are in** since 2026-12-29, each level with its own; places that wait for a scene or boss are open, and nobody has listened through it |
| 14: models: a choice of versions, and a detailed Luigi | **built** on 2026-12-28 (melonDS): Luigi as detailed as Mario, and the page in the test ROM; the owner's 235 choices are applied. Open: Luigi's own voice and way of moving, figures that need the original's skeleton |
| 15: every sound effect of the original, Bowser first | **in progress**: lasting sounds and sounds with a place work, 172 more sounds come straight from the disc by name, among them all of Bowser's. Still a large job: about 3,100 on the disc. Luigi has Mario's voice |
| 16: back to the originals: what was designed for this port is replaced by the game's own | **mostly done**: surfing, star ball, bubble, Bowser, all skies. Open: cages, chief and rabbits in Gateway, the added sling stars, the other bosses' rules |
| 17: the scenes inside the game | **begun** on 2026-12-30: converter and player are in, and all three of Bowser's fights have their scenes, the attacks on the stairs included, and so have Kamella and Tarantox in Space Junk (melonDS). Next in line: the other bosses |

The numbers are not an order: 12 and 13 belong to finishing the galaxies (step 8).

**Order of the next work**, set by the owner of the project:

1. ~~Loopdeeloop's original course and the manta ray (step 16)~~, done on 2026-12-28 in melonDS, not yet tried on a real DS
2. ~~The 3D models: comparison page with a choice of versions, and a detailed Luigi (step 14)~~, built on 2026-12-28 in melonDS, not yet tried on a real DS.
   The owner made their choices the same day; they are applied. 44 figures that had been left out were added to the page after that, and chosen on 2026-12-29
3. ~~Title and file select like the original's (step 10)~~, moved forward by the owner, built on 2026-12-29 in melonDS, not yet tried on a real DS
4. ~~Bowser: his own music and sounds (steps 13 and 15), and his fights after the original's code (step 16)~~, built on 2026-12-29 in melonDS
5. ~~The star ball and the bubble (step 16)~~, built on 2026-12-29 in melonDS
6. ~~Boo Mario and Spring Mario (step 12)~~, built on 2026-12-29 in melonDS
7. **Under way:** the galaxies one by one, each with everything it has on the disc: enemies, objects, missions, sounds (step 8 and the last table)
8. **Under way:** the scenes inside the game, bosses first (step 17). Moved forward by the owner on 2026-12-30; Bowser's first two fights have their opening and his defeat

Proposed within point 7, most urgent first (2026-12-30):

- ~~the ground that is missing in Dreadnought 1~~, done on 2026-12-30
- ~~room in RAM for more code~~, done on 2026-12-30 ("Room" under "Known limitations")
- ~~Kamella and Tarantox in Space Junk~~, done on 2026-12-31
- the missions whose star still lies there from the start: the garbage robot in Battlerock and Dreadnought, Kingfin in
  Bonefin, the Undergrunt Gunner in Gold Leaf and Toy Time, and so on; the list is under "Known limitations".
  ~~These three~~, done on 2027-01-01 in melonDS, by the owner's wish: missions that work come first, the whole game is the goal
- ~~faults the owner found in the Star Reactor: the Thwomps, and the moving platform beside one that did not turn as it
  should~~, done on 2027-01-01 in melonDS (step 7, "Platforms that turn on their way")

**Rules for what is drawn**, set by the owner on 2026-12-29:

- **Enemies come first.** Enemies, bosses and what they throw are drawn in the version the owner chose. Where a picture comes close to the 2048 polygons, distant ground
  loses its detail before any of them does
- **Star bits give way before anything else**: near the limit they take their simple version (28 triangles instead of 56) first, on 2026-12-30
- **A Bowser fight shows only its own planet**, the sky and who fights; the triangles this frees go to Bowser
- **30 pictures a second are acceptable**, 60 are the ideal. Details are not given up only to stay at 60
- **Flat things always face the camera**: black holes, glows, flames, smoke
- The star ball is a see-through ball with the star inside. Up close it was solid until 2026-12-31: `objects.py` counted the parts to leave out differently from `galaxy.py`,
  kept the original's outer shell and lost the golden ring. The launch pads had the same fault

**The full game is the goal.** It is complete when all of this is ticked:

- [ ] **All 42 galaxies** and the Observatory, each with *all* its missions, enemies, objects and scenes, not only its level and one star. Today 11 play
      much as they should, 30 have most of their enemies but not all missions, and the Grand Finale is not in at all. One by one in "The whole game in numbers"
- [ ] **All 120 stars** won the original's way, then the Grand Finale's
- [ ] **All 8 power-ups**, in every galaxy that has them (step 12)
- [ ] **All 74 music tracks**, each in its place, and the short pieces (step 13): all are in the port, not yet all in their place
- [ ] **Every sound effect** that the original plays: Mario, Luigi with his own voice, enemies and bosses (attacks above all, Bowser with his own voice and
      music), characters, objects, surroundings and menus (step 15)
- [ ] **Nothing made up where the original has something**: courses, rides, objects, skies (ground rule below, step 16)
- [ ] The story from the prologue to the credits, the events on the Observatory, and playing as Luigi (steps 7, 9 to 11, 14, "Events")
- [ ] **Every scene inside the game**, bosses first (step 17)
- [ ] Played through once by a person on a real DS

Status words: **done** = built and checked in melonDS in DS mode. It also runs on a real DS from a flashcart (see
step 4), where not everything has been checked.

## Ground rule: the game's own assets, not ours

**Whatever was designed for this port gets replaced by the original:** models, courses, objects, pictures, skies, sounds, music, and how things play. Everything
is converted from the user's own disc at build time. Step 16 lists what has to go.

- Something of our own stays only if the original is **absolutely not viable** on the DS: it was tried, also with fewer triangles and smaller pictures,
  and still does not fit the memory, the 2048 polygons or the frame rate. "Quicker to make" is not a reason. What was tried and measured is then noted in step 16
- Reducing an original to fit the DS is fine; inventing something in its place is not
- Where the behaviour has to be written anew, it follows Petari: its states, numbers, distances and times
- Nothing new is designed for this port from here on. If an original is not in yet, it is listed as missing instead
- Not meant by this: what the original has no counterpart for, that is the menus on the lower screen during the game, the stylus as star pointer and buttons for motion controls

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
- [x] The sea has a surface (2026-12-31): Beach Bowl's was never drawn, and Sea Slide's ring of water was missing altogether, to swim in as well. Both have the original's picture,
      waves and path. The original also bends what lies below the surface, which the DS cannot
- [ ] Still without any water: Drip Drop, Bigmouth, Dreadnought's water planet and one in the Galaxy Reactor (`OceanSphere`), Sea Slide's current (`WaterRoad`), Bigmouth's basins (`WaterCube`)
- [x] See-through water, scrolling surfaces, blue view under water
- [x] Buoy Base ocean, candle flames, marble planet glass (compared with the GBA version from the same camera)
- [x] Ground between the flowers in Gusty Garden (the GBA version has these holes too) and black speckles on bushes
- [x] Kamella's barrier flares up and fades as in the original (until 2026-12-31 it coloured the whole picture purple)
- [x] Kamella's barrier and the trapeze ropes, compared with the GBA version (Beach Bowl's trapeze was not in view)
- [x] Buoy Base gets darker with depth
- [x] Objects coming into view are read from the cartridge over several frames, and memory a level leaves over holds
      more cartridge pages. When Mario is put at another object every 100 frames, the slowest frames take 16 ms
- [x] Detailed Mario (700 triangles) and pipes (260), made from the original models by `tools/hires.py`; the simple
      ones remain for far away
- [x] The same for Bee Mario (725 triangles) and Cosmic Mario (480); Fire, Ice and Rainbow Mario use the detailed Mario
- [x] Objects and enemies from the original models (`tools/objects.py`): 187 of 251 by the owner's choice (step 14), among them Goombas, Toads, Lumas, bees, Octoombas and
      Piranha Plants. Up to 340 triangles close by, about as many as the GBA version's figure further away, and their own pictures (1 to 4 KB
      for each figure instead of one 32x32 picture); 16 of them with up to 700. 25 others are the GBA version's figures with up to 1.8 times as many triangles
- [x] Ice and crystals from the original models are see-through, also far away
- [x] The other 38 stay the GBA version's figures: the owner compared them and prefers them. `nitrofs/objects.txt` lists every figure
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
- [x] The music no longer repeats its last moments when a level loads or the game is slow (2026-12-31). The hardware plays a ring of 0.37 s, which was only refilled once a
      picture; when that came too late, it went round again. Now a thread of its own refills it, also in the middle of a slow picture. If the SD card is too slow even
      for that, a second one makes the ring silent, and the music goes on where it stopped. Measured in melonDS, not on a DS: with 60 ms more a picture
      770 ms repeated in 40 s before, none now; with pauses of 0.9 s 6.3 s in 37 s before, none now
- [x] The title camera circles Mario
- [x] Stylus as star pointer: collects star bits, holds on to Pull Stars, shoots star bits with L, picks in the galaxy
      map and mission select (first tap points, second chooses). Cannons: the stylus aims, A shoots. Not tried yet: cannons
- [x] The GBA version's aids for playing without a pointer are off: no Pull Star is picked by itself any more, neither before nor during a flight; star bits do not come
      to Mario by themselves; no pointer appears by itself while he flies; the camera does not jump in front of a hungry Luma that is touched. The first three
      are still options of the test ROM. While a Pull Star holds Mario, the original's cameras for that count, as they do there. Without the stylus, holding L + R
      moves the pointer with the pad, and cannons are aimed with the pad: kept, because they do nothing by themselves
- [x] Tried in melonDS on 2026-12-28 in Gusty Garden: A without the stylus does nothing, a touch takes hold of Mario, letting go lets him drift on. Not yet tried:
      a chain of Pull Stars from end to end, and whether the next star is always in view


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
- [x] Sharper textures: the pictures of every level come from the disc at up to 128x128 (they were 32x32). `tools/pictures.c` shares the texture memory
      among a level's pictures by how much of the level each one covers. It costs no polygons and no time
- [x] One of the ten hand-made levels (Good Egg) converted from the disc and compared from the same places, both with the sharp textures: the
      hand-made one is better shaped (houses, trees, ruins) and stays; so do the other nine. As many triangles as the hand-made one
      has (24,000) did not even fit in memory with the converter's own data, 17,000 did
- [x] Rosalina from the original model: 879 triangles instead of 248, with her own pictures (`tools/hires.py`)
- [x] The seven bosses from the original models: 690 to 780 triangles instead of 194 to 400, with their own pictures and painted
      shading (`FITTED` in `tools/hires.py`: one recipe each). A level loads only the model its mission needs
      (`stage_load_model`), into the place Rosalina's has in the Observatory. Costs 0.4 to 1.2 ms a frame.
      Not in: Burrows' other three faces and Dino Piranha's petals (figures of their own; his tail is from the original since the figures of step 2)
- [x] Rosalina's right arm: the GBA version plays `wait` and `talk`, leftovers on the disc for an older skeleton without her
      wand, which twisted the arm up. Now `waita` and `talka`, as in the original (`STALE` in `tools/asset_construction/figures.py`,
      so the GBA build has it too). All other figures were checked: their animations fit
- [x] The energy ball of the Observatory (`gx_core` in `render.c`): flowing noise, glow and rings of light in the original's colours.
      It has the original's seven sizes and colours, one per Grand Star; for now always the last, until step 5 counts them
- [x] Memory: the reserve for character meshes never existed, as the compiler removed the `malloc` that measured it. Full
      levels now keep about 190 KB free
- [x] Mario's face: eyelids and irises are painted onto the face, as they sank into it once simplified (black patches around
      the irises, seen best at high resolution); eyebrows and the yellow buttons are simplified on their own (`DETAILS` in
      `tools/hires.py`), as they were lost among the rest
- [x] The launch pads of the Observatory from the original model (260 triangles): the GBA version's had its four pictures mixed up
- [x] The six dome entrances of the Observatory from the original models (`tools/entrances.py`, about 370 triangles each) instead of
      the GBA version's hand-made ones, whose jewels were dark diamonds. The lamps are solid white balls: the original's fade out
      towards the rim. Mario still walks on the old collision ground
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

- [x] Title and choice of a file: six files with stars, star bits and lives; copy and delete. Since 2026-12-29 they look and work like the original's, see
      step 10. The save format has a version number (`source/ds/save.c`), the first version's `smg-ds.sav` is carried over as file 1, and a file
      from a later version is left alone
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
- [ ] Hungry Lumas and the other events: listed under "Events" below
- [ ] Try all of it on a real DS

## 6. A converter for any galaxy (works; first new galaxy: Hurry-Scurry)

The levels in the port came with hand-made recipes for their geometry (`asset_construction/stages/*.pak`). The other 35 galaxies have none.
What is already general: placement, gravity, cameras, rails and areas are read from the disc for any galaxy
(`GalaxyLines` in `tools/asset_construction/stages_galaxy.py`).

- [ ] The glass shell of Deep Dark's marble planet: half of its pieces are missing and the rest is white, as in the GBA version
- [x] Planet models (J3D) straight from the disc to DS display lists, textures to 16 colours
- [x] **Automatic polygon reduction** (`tools/reduce.c`), in place of the hand-made recipes: every model of a level is simplified by a tool that keeps
      outlines, texture seams and painted light, with a number of triangles per level (`galaxies.json`), and a coarser version for the distance
- [x] Collision from the original collision files, reduced too where a level has too much of it
- [x] Checked by converting Good Egg, which exists already, and comparing the two: 154,000 triangles to 12,000, same places to stand on,
      about the same drawing time. Small round planets come out more angular than the hand-made ones
- [x] More than 32 MB: the cartridge window is 64 MB now
- [x] Report per galaxy: which objects the engine does not know yet (`galaxy.py .. --report <Galaxy>`)
- [x] **Hurry-Scurry**: rainbow notes with their time limit, black hole, coin block, falling tiles, its star
- [x] The reduction shares out its triangles by object (2026-12-29): no model takes more than a third, each keeps at least 12, what stands on the ground weighs more
      than decoration, and a hole costs more the more of an object is already gone. Before, single planets had lost nearly everything: one in Dreadnought was left with 18 of
      its 11,426 triangles, one in Melty Molten with 2, while a lattice took 7,308 of 12,000
- [ ] A smallest number of triangles per planet, so that small round planets stay round
- [ ] Cone gravity (`gcone`, Sea Slide): the engine does not know it, the converter leaves it out and says so
- [ ] Moving parts of a level (`part` lines) for converted galaxies
- [ ] Camera types that the converter still replaces by a camera with a fixed direction. In galaxies of the port:
      INWARD_TOWER (Observatory, Beach Bowl, Honeyhive, Freezeflame), WATER_PLANET and WATER_PLANET_BOSS (Beach Bowl),
      MTXREG_PARALLEL (Bugaboom), GROUND, INNER_CYLINDER and TWISTED_PASSAGE (Deep Dark), RAIL_FOLLOW, RAIL_WATCH, TRIPOD_PLANET,
      FOO_FIGHTER, and CHARMED_VECREG outside boss fights. Elsewhere also TRIPOD_BOSS_JOINT, CHARMED_TRIPOD_BOSS,
      RACE_FOLLOW, INWARD_SPHERE, FOO_FIGHTER_PLANET

## 7. The way to the ending

The galaxies without which the story cannot be finished, in the order they are played. 60 stars are needed for the last one, so
small galaxies whose objects are nearly all there come in along the way.

- [x] Flipswitch: panels, electric pieces that travel round the edge, the beam robot (rings to jump over; after a hit, and once the puzzle
      is solved, a spring that throws Mario up), its star. The robot does not have its original animations yet
- [x] Spiked moving platforms are drawn (Flipswitch, Good Egg); they were solid but invisible
- [x] Freezeflame 4 (comet): the race against Cosmic Mario, with the run recorded on the disc, countdown, winning and losing
      (`tools/comets.py`, `levels/races.h`; Honeyhive 4 uses the same code). The 60 floating blocks of ice the race leads over
      were missing from the level; ten of them are there in missions 1 to 3 too. The countdown and "You lose" lost their green strip
- [x] Beach Bowl 3 and 4: the Cyclone Stone had nearly nothing on it. Added: the five rolling stone blocks (`Onimasu`) and the two
      Thwomps that crush Mario, three drums that turn, four blocks that slide, four wedges (the wedges in every mission). In the comet
      mission everything but the wedges is faster, by the original's numbers: Thwomps 2.5 times, the rest twice

- [x] Every level of the way to the ending is converted and can be entered: castle gardens, Gateway, the Bowser and Bowser Jr. galaxies
- [x] Gateway from start to end: three runaways, the meeting place, both groups of enemies, the talking Lumas that open launcher and pipe,
      the inner puzzle of 16 panels, the cage, the Grand Star. Simplified: the enemy chief is one large ordinary enemy, cages are crystals,
      the meeting places are invisible. Checked by a test that puts Mario at each place in order, not played by hand
- [ ] Prologue: Star Festival at Peach's castle (`PeachCastleGardenGalaxy`), then Gateway (`HeavensDoorGalaxy`): rabbits,
      learning to spin, first Grand Star
- [ ] Observatory story: Rosalina, Polari, the first dome, Luigi
- [x] Domes 1 to 4: the original bosses. Models, pictures and movements are converted from the user's disc (`tools/bosses.py`, `hires.py`,
      `machine` in `galaxies.json`); how they fight is written anew for this port, to play like the original. Three hits each, quicker with
      every hit; beating one brings out the Grand Star, which opens the next dome. Who loses all health starts again at the fight
  - [x] Dome 1, Robot Reactor: **Megaleg** (`megaleg.c`). It walks around its planet on three legs and stamps on Mario. Every part is solid and
        has its own gravity: jump onto a foot, run up the leg, lead the Bullet Bills into the glass dome on its head
  - [x] Dome 2, Star Reactor: **Bowser** (`bowser.c`). Shock waves, fire, his rolling shell; lure him onto a blue lens, under which the lava is, then spin
  - [x] Dome 3, Airship Armada: **Bowser Jr.** and his ship (`bowserjr.c`). Cannonballs and Bullet Bills; spin a Koopa on the deck, take its shell
        and throw it. Koopas (`koopa.c`) now also walk in the other galaxies that have them. The ships are linked by sling stars instead of cannons
  - [x] Dome 4, Dark Matter Plant: **Bowser** again, with his later attacks
- [ ] The rest of those four levels: what is left in the table at the end
- [x] Dome 5, Lava Reactor: **King Kaliente** again, in his second look from the disc (`lava_reactor.c`). He throws the first coconut back too, so it
      takes two, two and three returns. After the first hit small flames bounce after Mario, which only star bits put out; at the second his crown
      flies off (in Good Egg too) and meteors fall until he is beaten. On the way: mesh plates that sink under Mario, arches of lava that
      leap over them, the launch star that comes once both Octoombas are gone. Flames and arches are now in Melty Molten and Galaxy Reactor as well
- [x] Platforms, machines and objects converted from the disc were drawn inside out (their far inner walls showed instead of the near outer ones), in every
      converted galaxy; they are the right way round now
- [x] Bowser's Galaxy Reactor: the **last Bowser** on his three planets (`bowser.c`). Peach and Bowser Jr. on the airship, meteors that knock the stairs away
      on the way up, his arrival and roar, then both drop to the first planet, all as the original's scenes (step 17). There he rolls as a boulder and is stopped by a spin at his head; on the second Mario punches the
      springy bulbs at him; the third has the lenses over the lava again. Two hits on each, then the Grand Star. Who loses all health
      starts at the foot of the stairs and gets back to the planet that was reached
- [x] The planets of all three Bowser fights are round (1,500 to 1,800 triangles each, `"fine"` in `galaxies.json`), his flames are his own from the disc
      (`KoopaFire`), and plain fireballs glow red instead of being black stones
- [x] Bowser's shock wave can be seen: the blue ring that runs over the ground from where he lands was drawn 64 times too narrow. New with it: the
      lightning around him, from the disc's own picture (`mr_thunder_00_ia`)
- [x] Bowser's planet as in the original, on 2026-12-30: only the **six blue lenses** where the metal straps cross hurt him (`KoopaPlateDamage`; before, any
      window did). A lens breaks, shows the lava for three seconds and closes again. The glass bears him and reaches under the metal on all sides.
      In domes 2 and 4 the round lids in the glass are there too: green ones hold a coin, brown ones five star bits, once each
- [x] **Bowser in more detail**, on 2026-12-30: 1,459 triangles instead of 860 (8,014 on the disc), sharper mane, shell and mouth. During all three fights only
      the planet they stand on is drawn; the rest of the level is back once he is beaten
- [x] **Star bits scatter**, on 2026-12-30: from small crystals, rocks, enemies and bosses they fly out in a wide ring, fall and bounce, as in the original. The GBA
      version left more than four at once hanging in the air. The ring is wider than the original's, as the owner asked
- [x] **Fire sets Mario alight** as lava does, on 2026-12-30: Bowser's flames, fire bars, geysers, burners, fire bubbles, Kamella's fireballs, Flamekins, Mechakoopas'
      breath and the shells of Bowser Jr.'s ship only pushed him back before
- [x] After the last Grand Star, in the original's order: the epilogue film, the ending film, the credits, with every star of the port the second ending
      film, then the title. Before the first visit to the Galaxy Reactor its film plays. START goes on to the next one
- [ ] Rosalina's talk between the epilogue and the ending (`EpilogueDemoStage`, played by the game itself, not a film), and the hints after the credits

## 8. The rest of the 120 stars

- [x] All of them converted: every level loads and shows, and mission 1 ends with a star in each (missions 2 and 3 checked in five of the
      large galaxies). In Dusty Dune and Melty Molten a crystal cage has to be broken first;
      those two were not played to the star
- [x] Shared objects: platforms that move on rails, turn or wait for Mario, conveyor plates, space mines, fire bars, meteors, lava geysers,
      fire nozzles, sticky walls, sling pods (hang on, pull with the stylus, let go)
- [x] **Platforms that turn on their way** (2027-01-01, melonDS), after `RailRotateMoveObj` in Petari: a platform turns while it travels to the next point of its path and is
      done exactly when it arrives. The green one in the Star Reactor turns Mario upside down and sets him off at the walkway above it, the yellow one turns a quarter.
      The screw of Toy Time's ray gun uses the same code
- [x] **Gravity that moves with a platform**: the disc ties areas of gravity to platforms; they used to stay where the level begins. Now they travel and turn along (Star Reactor,
      Dusty Dune's sinking sand, the beams of light in the Galaxy Reactor, Toy Time, Space Junk)
- [x] **Thwomps** in every galaxy that has them: 17 in Beach Bowl, Star Reactor, Dusty Dune, Dreadnought, Melty Molten and Galaxy Reactor. Only Beach Bowl had any before.
      Size, height, pause and switch come from the disc, and so do their sounds
- [x] The camera that looks across a way and slides along it (`2D_SLIDE`): Star Reactor, Battlerock, Dark Matter Plant, Dusty Dune, Galaxy Reactor
- [ ] Of these still open: areas for cameras that are tied to a platform stay where the level begins; no shadow under a Thwomp that falls; `SW_SLEEP` of platforms and Thwomps is ignored;
      the screw of Toy Time's ray gun sets off when the level begins (in the original it seems to wait for a small scene). Nobody has played this way by hand yet: a program put Mario
      on the platforms and beside the Thwomps
- [x] Poles can be climbed in the converted levels too, and are no longer as thick as they are tall
- [x] Launchers and stars that wait for something the engine lacks are there from the start (`open_ways`, `early_stars` in `galaxy.py`)

Ticked below when a galaxy has its own objects, not only its level:

- [ ] Large galaxies: Ghostly, Gold Leaf, Sea Slide, Toy Time, Dreadnought, Melty Molten
- [ ] Small galaxies: ~~Loopdeeloop~~, ~~Flipswitch~~, Rolling Green, ~~Hurry-Scurry~~, Bubble Breeze, Honeyclimb, ~~Bonefin~~, Matter Splatter
- [ ] Hungry Luma galaxies: Sweet Sweet, Sling Pod, Drip Drop, Bigmouth, Sand Spiral, Boo's Boneyard, Snow Cap
- [ ] Trial galaxies: Rolling Gizmo, ~~Loopdeeswoop~~, Bubble Blast
- [ ] Grand Finale (`PeachCastleFinal`): the only galaxy of the 42 that is not converted yet
- [ ] Missions 2 to 6 of every converted galaxy, with their comets and hidden stars. A hidden star that has no start of its own on the disc now loads the mission it lies in
      (Space Junk, Battlerock, Ghostly, Dusty Dune, Gold Leaf, Sea Slide, Dreadnought); so far only Dreadnought's has been tried
- [x] Riding the manta ray (Loopdeeloop, Loopdeeswoop) on the original's courses: practice stretch, race and star. A swims faster, left and right lean
      over, up as well makes the bend sharper, B jumps
- [x] The star ball (Rolling Green, Rolling Gizmo, Melty Molten) and the bubble (Bubble Breeze, Bubble Blast, Gold Leaf) are the original's now, see step 16
- [x] **Enemies**, new on 2026-12-29 (`critters.c`): Dry Bones, crabs, jumping spiders, Mechakoopas, both kinds of tops, Flamekins and their icy kin, pokey heads, sleeping cats, urchins, wrench-throwing
      moles, both jellyfish, puffers, Boos on land and under water, Bob-ombs with their launchers, Goombas in groups. What they do, their speeds and distances follow Petari
- [x] **Topmaniac** in Battlerock 3 and Dreadnought 3 (`topmaniac.c`)
- [x] **Things to find** (`finds.c`): treasure chests, cages to blow up, shells to swim with, lost Lumas, rings and givers of star bits, spin switches, rubbish piles, groups of Goombas that bring a star
- [x] What only worked in Honeyhive and Gusty Garden works in every galaxy (`garden.c`): switches to pound, trampolines, vines, lily pads, climbing plants, swings, beetles, Wigglers. New with it: the
      timed switch, the clouds that carry only a bee, and the land of sand in Dusty Dune that rises and sinks with its switches (mission 3 can be played through again)
- [x] Quicksand: Mario goes under within about a second, and A holds him up a little, as in the original; before, it killed at once
- [x] Machines, ships and platforms that were left out because they have an animation are there now, standing still
- [ ] New kinds of play still missing: 2D parts, flying

Power-ups are step 12, music is step 13.

## 9. After the ending

- [ ] Purple coins on the Observatory, Luigi's missions and letters, the library with Rosalina's story, 120 stars, playing as Luigi,
      Grand Finale (star 121). Details under "Events"

## 10. Menus that look like the original's

Title and file select were moved forward by the project's owner and built on 2026-12-29 (`source/ds/menu.c`, `tools/menu.py`, `tools/sky.c`,
`tools/menu_sounds.py`). Everything comes from the disc; what happens when follows Petari (`TitleSequenceProduct`, `FileSelector`, `FileSelectItem` and others).

- [x] **Both screens show the sky in 3D**, 30 pictures a second each: the 3D hardware draws them in turns, and the finished picture is caught and shown on
      the other one. This is the only place where the lower screen has 3D; once a file starts it is the upper screen only, as always
- [x] The original's sky (`CometNearOrbitSky`) with its comet, painted anew from its layers in as many colours as the memory for pictures holds
- [x] Title: the logo above, "Press A" below, the white flash, and the logo leaving when A is pressed or the screen is touched. The choice of a file has only
      the sky above, as decided by the owner
- [x] File select on the lower screen: six small planets, a head for each file in use (Mario, Luigi, Yoshi, Toad, Peach) that turns, blinks and can be spun with
      the stylus; make, copy (also over another file), change the head, erase, each with the original's windows and questions; stars, star bits, crowns, date,
      misses, and the switch between Mario and Luigi for a finished file. By stylus or by buttons
- [x] Music of both places in stereo from the original's streams, with the percussion that joins in near a file; the original's 21 sounds; and the short melodies when a
      planet is pointed at or chosen, whose notes follow the chord the music has reached
- [x] Fades to black and white cover the 3D scene as well, in the whole game: before, only sky and counters went dark
- [x] Back to the title from everywhere: after the credits, "Save and quit" and game over. A large level is taken out of memory first, else the title found no room (seen after the last galaxy)
- Known differences: the clouds on the sky and the picture inside the letters of the logo stand still; the gleams on the logo are plain stars; there are no Mii
  heads, as a DS has none; a melody keeps the chord it began with
- Measured in melonDS: 13.5 ms at most for a picture of the upper screen, 6.3 ms for the lower one, 1248 KB of memory, no gap in the sound
- [ ] Try it on a real DS: the turns of the two screens, and four or more voices at once
- [ ] Rooms and galaxy maps for the domes after the Terrace, and the map of the whole universe
- [ ] Pause menu, star list and messages in the original's style

## 11. Pre-rendered cinematics

The disc holds nine films (`MovieData/*.thp`): two for the prologue, one before the last fight, the endings and epilogues, three of them
with a second version for Luigi. The two of the prologue wait for the beginning of the game; the game goes straight on where they would play.

- [x] Converter (`tools/film.c`, `tools/films.py`): from the user's own disc at build time to a format of this port, made to be small: 256x144 pictures (the
      whole width, with black bars), 15 a second, one channel of sound at 21 kHz. The four films take 5.0 MB instead of 1,130 MB, the credits
      with their photos and music 0.9 MB. `QUALITY` in `tools/films.py` sets the size: 6 more halve that of the pictures
- [x] Player (`source/ds/film.c`): the sound sets the time, pictures that come too late are left out. On average it needs 40 of the 67 ms that a picture has
      (melonDS, film before the last galaxy). Subtitles below the picture. `FILMS=none bash build.sh` leaves the films out
- [x] Credits: names roll over the lower screen, the photos are on the upper one. The original shows some photos two at a time; here they take turns
- [ ] Films that fill the top screen, without the black bars: an idea of the owner, for later. An eighth of the picture would go on the left and on the right, so words at the
      edges (credits) could be cut off; a third more picture to store and to draw in time, and the subtitles need another place
- [ ] The two films of the prologue (`FILMS` in `tools/films.py` takes them as they are), once the game begins with it
- [ ] On a real DS: whether the card and the processor are fast enough

## 12. Every power-up

All eight of the original, each with its own model from the disc, its way of moving, its music, its time limit and the way it is lost,
in **every** galaxy that has it. Where each is placed was read from the disc. Galaxies in *italics* are converted ones where nobody has checked yet that it is there
and works.

| Power-up | Item on the disc | In the engine | Where it is needed |
|---|---|---|---|
| Bee | `MorphItemNeoBee` | yes | Honeyhive, *Honeyclimb, Gold Leaf, Sea Slide, Sand Spiral* |
| Fire | `MorphItemNeoFire` | yes | Freezeflame, Deep Dark, *Dusty Dune, Snow Cap* |
| Ice | `MorphItemNeoIce` | yes | Beach Bowl, Freezeflame, Deep Dark |
| Rainbow Star (starman) | `BenefitItemInvincible` | yes | Good Egg, Honeyhive, Gusty Garden, Deep Dark, *Battlerock, Ghostly, Gold Leaf, Dusty Dune, Sand Spiral* |
| Boo | `MorphItemNeoTeresa` | yes | *Ghostly, Boo's Boneyard, Sand Spiral* |
| Spring | `MorphItemNeoHopper` | yes | Beach Bowl, *Toy Time, Matter Splatter* |
| Red star, flying | `MorphItemNeoFoo` | **no** | *Gateway's second star*, then the Observatory |
| Life Mushroom (6 health) | `BenefitItemLifeUp` | yes | Good Egg, Honeyhive, Gusty Garden, Freezeflame, Deep Dark, *Space Junk, Battlerock, Ghostly, Dusty Dune, Toy Time, Bonefin, Dreadnought, Melty Molten, Lava Reactor, all three Bowser galaxies* |

- [x] Boo Mario: floats while A is held, turns see-through with a spin and passes through bars, is changed back by light. Numbers from Petari, tried in Ghostly, Boo's Boneyard and Sand Spiral
- [x] Spring Mario: bounces all the time, A at the right moment jumps very high. Numbers from Petari, tried in Toy Time and Matter Splatter
- [x] Luigi in both suits, on 2026-12-29
- [ ] Both: water changing them back, launch stars, the bee mushroom while one is worn: built, but not looked at
- [ ] Flying Mario: spin in the air to fly, time limit; his purple coins on the Observatory
- [ ] Rainbow, Bee and Fire Mario and the Life Mushroom checked in every galaxy in italics
- [ ] The scene that explains each one the first time
- [ ] A last pass over all 42 galaxies: every power-up that the disc places is there and can be used

## 13. All the music

Goal: **all 74 streamed tracks of the disc** (`AudioRes/Stream`), each where the original plays it, and the short sequenced pieces too. The places
are from Petari (`AudStageBgmWrap`, `AudStageBgmTable`, `SoundUtil`). **All 74 are in** since 2026-12-29 (`tools/music.py`), and 41 of the short pieces. The table says where
the original plays them; what is still open stands below it.

| Tracks (`SMG_..._strm` or `_multi`) | Where |
|---|---|
| title, fileselect, staffroll | title, file select, credits |
| ev_prolo01, ev_prolo01_b, ev_prolo02, ev_prolo03, ev_prolo04, ev_prolo05 | prologue, castle, Rosalina's picture book (01, 01_b), Grand Finale (02) |
| ev_epilogue_b | after the last fight |
| astroout01, astroout02, astroout03, first_astro, second_astro | the Observatory: three versions as it lights up, and the returns after the first Grand Stars |
| astrodome, astrodome02, astrodome03, astrodome04 | the domes, a Bowser galaxy appearing, the last dome; library |
| galaxy01, galaxy01_tomb | Good Egg; small tombs, Robot Reactor, Lava Reactor |
| galaxy02, galaxy02_hurry | Melty Molten; speed run and daredevil comets |
| galaxy03, galaxy04 | Beach Bowl, Sea Slide, Loopdeeloop, Loopdeeswoop; Buoy Base |
| galaxy05, galaxy06 | Bigmouth, Deep Dark under water; Ghostly and Deep Dark |
| galaxy08, galaxy09 | Space Junk; Space Junk, Airship Armada |
| galaxy10, galaxy10_hurry | Honeyhive, Gold Leaf; Honeyhive 3 |
| galaxy11 | Battlerock, Dreadnought |
| galaxy12 | Bubble Breeze, Bubble Blast, Sling Pod, Matter Splatter, Boo's Boneyard, parts of others |
| galaxy13 | Flipswitch, Hurry-Scurry, Sand Spiral, parts of others |
| galaxy14, galaxy16 | Gusty Garden; Freezeflame |
| galaxy15, galaxy15_hurry | Star Reactor, Dark Matter Plant; the stairs to Bowser |
| galaxy17 | Sweet Sweet, Rolling Green, Rolling Gizmo, Honeyclimb |
| galaxy18, galaxy_inter | pipes and caves; Ghostly's start, parts of others |
| galaxy19, galaxy22, galaxy23, galaxy27 | Dusty Dune; Toy Time; Bonefin and Drip Drop; Snow Cap and part of Toy Time |
| galaxy20, galaxy21 | Cosmic Mario and fast foe comets; purple coin comets |
| galaxy24, galaxy25, galaxy26 | Gateway, and the Observatory before it lights up |
| galaxy28 | Bowser's Galaxy Reactor |
| boss01a, boss01b | Bugaboom, King Kaliente, Topmaniac |
| boss02a, boss02b | Megaleg |
| boss03a, boss03b | Dino Piranha, Tarantox |
| boss04 | Kamella |
| boss05a, boss05b | Major Burrows; parts of Gold Leaf and Toy Time |
| boss06a, boss06b | Bowser Jr.'s airship |
| boss07, boss10 | Bowser; the last Bowser (step 15 says when which one plays) |
| boss08 | the giant mechanical Bowser in Toy Time |
| boss09a, boss09b | Kingfin, Bouldergeist |
| ev_race, ev_race02, ev_rabbit, ev_kinotan | races, chasing rabbits, the Toad brigade |
| ev_kuppabt01 | meeting Bowser |
| ev_starchance, ev_starchance02 | a Power Star or Grand Star has appeared |

- [x] Every track of the disc, whole and with its loop, converted at build time: 22 kHz, one channel, 74 MB in all. Read from the card
      while it plays and unpacked by the processor (how sound is kept: step 15, "Room")
- [x] Each level with its own by mission and by comet (`level_music.c`), and changes inside a level by area (`ChangeBgmCube`, `tools/music_areas.py`)
- [x] The tracks with two pairs of channels play both in step, so that layers can come and go (Bowser's fights, the ball's speed)
- [x] The bosses' own: Bowser `boss07` with its states and `boss10`, Megaleg, Bowser Jr., King Kaliente, Topmaniac
- [x] The short pieces that the disc holds as notes: 41 of them, most still waiting for the scene they belong to
- [ ] Not in their place yet: under water (the second layers of `galaxy03` and `galaxy04`), Rainbow Star and flying, the marble planet, the second race, Bouldergeist, the
      mechanical Bowser, the Observatory as it lights up, prologue and picture book
- [ ] Listened to in every galaxy: right track, clean loop, loudness against the sounds

## 14. Models: a choice of versions, and Luigi

**A choice for the figures still made from the GBA version.** The owner of the project judges them by eye. The automatic conversion had kept the
GBA figure for 62 of 199, because it failed a check or looked worse in a quick look; with the owner's choices 64 keep it, but partly others.

- [x] A comparison page in the test ROM ("Compare models" in its menu): one figure at a time, large and turning, with its animations. Left and right switch
      between GBA figure, rounded GBA figure, automatic conversion of the original, and a second conversion with more triangles and larger pictures.
      SELECT shows all four side by side, then as small as they are in play. Below: triangles, memory and what spoke against it
- [x] The checks that sort a conversion out only leave a note there, so that the failed ones can be seen too
- [x] The choice is kept in a list, `figures.json` (name, version), that the converter follows. The page writes it to the SD card; put that file in `ds/` and build
      again. Without a card (melonDS as it comes), START lists the choices to note down. Without an entry the old rule holds: the original's shape if
      nothing speaks against it, else the rounded GBA figure
- [x] Tried in melonDS on 2026-12-28: choose, save to a virtual card, start again, build with that file. All 191 figures of the page were looked at once (the other
      8, bosses and Rosalina among them, have a detailed model of their own). At the start of every level: runs, memory suffices. Not tried on a real DS
- [x] **The owner's choices**, made on 2026-12-28 for all 191 figures of the page and kept in `figures.json`: 119 originals, 10 detailed originals, 24 rounded
      GBA figures, 38 GBA figures. 68 differ from what the converter would have taken. They can be changed at any time on the same page
- [x] The chosen versions were hardly ever seen in play at first: the game took a simpler one while a figure was still about 70 pixels tall, and for 68 of them that was the
      GBA figure. Now a figure is drawn as chosen until it is about 18 pixels tall, then a simpler version *of the same model*. The GBA figures help out
      only where a scene is too full, and only for as long as it is
- [x] Time and polygons with these choices: measured in all levels, ten different places in each. Buoy Base has 24 to 38 of 400 pictures late (34 with the automatic choice),
      Star Reactor 38 to 65 (64), all others 0 to 7
- [x] **Figures that were never on the page** got their place on 2026-12-28, 44 of them, at its beginning: bushes and flowers that are set down as objects, the trapeze, the
      screw switch, the valve, the water gun, the cannon (three parts), the pole (one choice for its eight lengths), the small galaxies in the domes, and moving parts of
      levels (doors, lifts, stairs, seesaws, floating platforms and crates). The page has 235 figures now.
      **The owner chose all of them on 2026-12-29**: 158 originals, 16 detailed originals, 23 rounded, 38 of the GBA version. Two earlier choices changed with it (the air
      bubble and the broken honey crystal, both to the original)
- [x] The original's air bubble is see-through: its picture only shows how it bends what lies behind, taken as it is it was a solid ball
- [x] What the GBA version has cut into up to eleven pieces is one model as an original, with a lighter one of its own far away
- [x] Mistakes of the GBA version found on the way and gone with the originals: the cannon was **invisible** (its picture is all holes), half of the fire bar's balls too, and
      the rising water and lava of Freezeflame's volcano could not be seen from above (their faces pointed down). Choosing "GBA" for one of these brings its mistake back
- [x] Measured again with all of that in all levels: Buoy Base 24 of 400 pictures late, Star Reactor 58, all others 0 to 10, so about as before.
      The two detailed towers of Buoy Base leave out their smallest parts far away; without that it was 45
- [ ] Left out, because the game bends or draws them by itself in every picture: vines and stalks, the ropes of the trapeze, beams, the bubble. And the climbing wall of
      Freezeflame's volcano: in one piece it is more than one model can hold, so it stays the GBA version's 18 pieces
- [ ] The rising water of the volcano is solid instead of see-through
- [ ] The ten levels taken over from the GBA version (Observatory, Good Egg, Honeyhive and so on) keep its hand-made ground and scenery. A choice level by level, like that
      for the figures, is open
- [x] Crystals and ice (crystal cages, crystal box, ice around Mario and others) showed black sides as originals, because all they have is a picture of their
      surroundings. They are drawn see-through now, and what is locked inside can be seen
- [ ] Chosen originals that lose something and have not been judged in play: the taken Power Star is solid instead of see-through, the Fire Flower without its
      rings, the wooden barrier of Honeyhive 2 without its exact shape
- [ ] Figures whose shape differs too much from the GBA one to use its animation (Launch Star, Hungry Luma, Wiggler, hills, switches): fitted to the original's own
      skeleton instead, as Mario and the bosses are

**Luigi, as detailed as Mario.** Measured on the disc: Luigi 5,228 triangles, Mario 4,877, so the same recipe (`FITTED`, `hires.py`) should give the
same 700 triangles for about the same memory and time.

- [x] Playing as Luigi: his own detailed model in Mario's place, 728 triangles, with eyes, eyebrows and buttons, at any distance. Only one of the two is loaded, so it
      costs nothing extra. His own animations for running, stopping, jumping, spinning and standing are the original's; the others he shares with Mario there too.
      His head stands next to the lives
- [x] Switching: "Play as" in the pause menu on the Observatory once every star is won, and at any time in the test ROM's menu. It stays switched in the save file
- [x] His suits: Bee Luigi from the original's own model, Fire and Ice Luigi
- [x] Boo and Spring Luigi, together with Mario's (step 12); not looked at yet
- [ ] He still plays exactly like Mario. In the original he jumps higher and runs faster but stops badly (Petari: `MarioConstTable`)
- [ ] **His own voice;** he has Mario's now. In the original both share the same 87 calls: when Luigi plays, the sound driver is told to use the other set of
      samples (Petari: `AudSystem::switchToLuigi` writes 20 to port 12). So each of Mario's clips needs a second version converted with that setting
- [ ] The slipping when he stops, with its sound (`SE_PM_LV_LUIGI_WALK_SLIP`)
- [ ] What he says as a character you meet (`SE_SV_LUIGI_...`: frightened, thanks, sorry, calling and others), and Peach calling him instead of Mario
- [ ] What others say to him: texts that name Mario where the original has a version for Luigi
- [ ] The letters with a picture of where he is, and the scene of his rescue in Ghostly ("Events")
- [ ] The original gives him a game of his own from the first star on, in the file next to Mario's, instead of a switch (step 9)
- [ ] The simpler figure used for films on the title and in a few scenes is still Mario's
- [x] Luigi as a character you meet (`LuigiNPC`): from the small model by the original's artists (`LuigiNPCLow`, 691 triangles), with a simpler one further away
- [x] Battlerock 7: Luigi was missing, because the code expected him in the sixth mission of every galaxy. His star still lies there from the start (the saucer that frees him is missing)

## 15. Every sound effect

Goal: **every sound the original plays is heard in the port, at the same moment.** This is a large job, so it is split into parts that can each be finished and
listened to on their own. Counted in Petari's list (`AudSoundId.hpp`): 3,216 names, about 100 of them empty places, so **about 3,100 sounds**. The port has the GBA version's
**259** effects, some of which it never uses, and since 2026-12-29 **172** more that are asked for by the original's own names (`sounds.json`, `tools/sounds.py`). "Lasting" sounds go on for as long as something does (names with `LV_`).

| Part, in the order of work | Names (`SE_...`) | Lasting | What |
|---|---|---|---|
| A. Lasting sounds made possible | - | about 780 | see "What the port has to learn first" |
| B. Bowser, then the other bosses | BV 199, BM 414 | 137 | voices; steps, attacks, hits, defeat |
| C. Enemies | EM 545, EV 91 | 156 | the table below, then the enemies that are not in yet |
| D. Mario and Luigi | PV 87, PM 158 | 39 | voices, Luigi's as well; footsteps on each kind of ground, swimming, skating, sinking, sliding, suits, falling |
| E. Objects | OJ 890 | 300 | switches, platforms, launch stars, cannons, doors, coins, machines |
| F. Characters | SV 271 | 9 | Penguins 60, Toads 31, Rosalina 21, Luigi 19, Lumas, bees, rabbits, Peach and others |
| G. Menus and signals | SY 222, DM 23 | 17 | pointer, choosing, pause, counters, star found, lives, comets, title, file select |
| H. Surroundings | AT 56 | 52 | wind, water, lava, birds, engine hum, by place |
| I. Scenes | SM 238 | 75 | come with the story scenes (steps 7 and 11) |
| J. Speaker of the Wii Remote | RS 22 | 3 | the notes of the note chase and its timer; on the DS from the normal speakers |

A new galaxy, enemy or power-up brings its sounds along when it comes in; only then does it count as finished.

**What the port has to learn first**

- [x] Sounds that last: they repeat, follow what makes them, get quieter with distance, change pitch with speed and stop with it (`sound_hold`)
- [ ] More than six at once (`SND_EFFECTS`). The DS has 16 channels, music included. Which ones matter most, and at most how many of one kind, has to be decided for each group
- [x] Left and right by where the sound comes from (`sound_play`, `sound_here`)
- [x] Sounds tied to a step of an animation (footsteps, landing): read from the disc next to the animations (`cues` in `sounds.json`); used by Bowser so far
- [ ] Sounds that depend on the ground: grass, wood, metal, ice, sand, water
- [x] No recipes any more: the build finds the notes and samples for a name by itself, so a new sound only needs its name in the code
- [ ] Room on the card: the 220 effects made from the disc so far take 4.9 MB, 22 KB each on average, so 3,100 would be about 70 MB. They are compressed already: music and
      effects are kept in the GBA version's 4-bit format, 17 bytes for 32 samples. The DS's own (IMA ADPCM) needs 16, so changing over would save only 6 percent. What
      saves more: a lower rate where nobody hears it (16 kHz: 27 percent, 11 kHz: half), and a sample kept once where several effects only play it at another pitch
      or loudness. The effects need a file of their own on the card, as the music has: the window they are in may be 72 MB and has about 61 (test ROM 68)
- [x] Memory while playing: nothing is loaded whole. Each voice has a short buffer that is filled from the card (16 KB for each of 3 for music, 8 KB for each of 6 for
      effects, 96 KB in all), however long the sound is. The original plays most effects, and 41 short pieces of music, from notes and samples; here they are played once at
      build time and kept as a recording, since the samples would have to lie in the DS's 4 MB, and one effect can need several of its 16 channels
- [ ] Worth trying: the effects heard all the time (coins, jump, steps) in the DS's own format and always in memory. They would start without reading the card and cost
      the processor nothing. Not for music and long effects: the hardware cannot easily play that format from a buffer that is refilled
- [ ] A few versions of effects heard all the time, so that they do not sound the same every time, as in the original
- [ ] A list of all names with "in", "missing" or "never played", made by a tool, so that progress can be counted. The leftovers of the port's 259 go

**New enemies and objects bring their own sounds.** Everything of step 8 that came in on 2026-12-29 (`critters.c`, `finds.c`, `topmaniac.c`, rides, clouds, sand land) uses the original's
from the start. The table below is about the enemies that the engine had before.

**B and C in detail: enemies and bosses**

Checked in the code against Petari on 2026-12-28, not by ear. **Most enemies make no sound until they are hit or beaten**, and then nearly all share
the same two (`SFX_ENEMY_HIT`, `SFX_ENEMY_DEFEAT`). When one gets Mario, only Mario's own cry is heard. The GBA version already has it so.

**Enemies: noticing Mario, charging, attacking, hitting him**

| Enemy | Now | Missing (names in Petari, `SE_EM_...` and `SE_EV_...`) |
|---|---|---|
| Goomba | hit, beaten | notices Mario (`KURIBO_FIND`), runs at him (`LV_KURIBO_DASH1`), steps, dizzy, gets up |
| Piranha Plant (small) | hit, beaten | threatens (`LV_PACKUNPETIT_THREAT`), snaps (`BITE`), has bitten (`ATK_SUCCESS`) |
| Piranha Plant (large) | hit, beaten | winds up (`LV_HHPACKUN_PRE_ATTACK`), attacks (`ATTACK`), strikes the ground (`STRIKE`) |
| Octoomba (rock) | beaten | comes out, hides, spits (`OTAROCK_FIRE_OUT`) and its voice before that |
| Octoomba (walking) | hit, beaten | attacks (`TAKOBO_ATTACK`, voice too), peeps out, spins |
| Mandibugs, small and large | beaten; hit only for the small ones | notice, sign before the charge, charge (`LV_STINKBUG_S_DASH`, `..._L_DASH`), have hit (`ATK_SUCCESS`), panic |
| Wiggler | hit, beaten | gets angry, runs angrily (`LV_HANACHAN_MOVE_ANGRY`), steam, calms down |
| Pokey | hit, beaten | comes up, attacks (`SFSAMBO_ATTACK`), swings its head, hides |
| The small ones that cling to Mario (`Karikari`) | hit | notice, jump, cling (`LV_KARIKARI_CLING`), scratch, let go |
| Bullet Bill | beaten | being fired, flying (`LV_KILLER_FLY`), exploding; Buoy Base's homing ones have theirs |
| Flying bugs (`KoteBug`), `Petari`, `Takohei`, `Karipon`, needle plants, Baron Brrr's small helpers | beaten, or nothing | all of their own |
| Electric rolling balls (`Birikyu`) | nothing | crackling and rolling. Thwomps (`Dossun`) have all of theirs |
| Boo | laugh, stop, beaten | moving, has caught Mario (`TERESA_ATTACK_SUCCESS`) |
| Koopa | borrowed from Kamella's shells | appears, has hit Mario, stomped, gets up (`NOKONOKO_...`, `NOKOLAND_...`) |
| Topman kinds, moles, jellyfish, Bob-ombs, Bloopers, Cataquacks, bats, eels and other enemies not in the engine yet | - | come with the enemy |

- [ ] The missing ones of the table, warning sounds first: what is heard *before* an attack matters most for playing
- [ ] A sound when an attack has hit Mario, for every enemy where the original has one
- [ ] Sounds that last as long as something does (names with `LV_`): dashes, crackling, rolling. The means for it is in
      (`sound_hold`) and Bowser, Megaleg and others use it; still to do for most enemies, and a limit for groups of them
- [ ] Sounds tied to steps of an animation (footsteps, landing): the disc keeps those next to the animations
- [ ] Enemies of the converted galaxies are held against this list when they come in (step 8)

**Bowser: his own since 2026-12-29**

- [x] His voice, steps, waves, fire, shell, boulder and tail, the lenses and the lava, all from the original by name, those of his animations at the picture where the disc has them
- [x] His music: the level, the stairs, `boss07` with its states (normal, he flees, his tail burns, he is thrown away), `boss10` on the last planet, silence when he is beaten, then the
      Grand Star's. Megaleg, Bowser Jr. and King Kaliente have their own tracks too
- [x] The scenes before and after his fights (step 17), with their sounds
- [ ] His laugh when Mario loses
- [ ] Listened to by a person
- [ ] The other bosses: Megaleg and Bowser Jr. borrow all their sounds too (Baron Brrr, Bugaboom, other enemies). Dino Piranha and King Kaliente have only the two shared ones.
      Kamella, Baron Brrr, Major Burrows and Bugaboom have at least part of their own

- [ ] Listened to by a person: loudness against the music, and nothing important drowned out when many enemies are near

## 16. Back to the originals

What this port made up, or put in from another place in the game, and what belongs there. Looked up on the disc and in Petari; none of it has been tried on the DS yet.
Triangles are the original's, before reduction. Rides come first, and before any new kind of play from step 8.

**Models, courses and objects of our own**

| What | Now | The original | Viable? |
|---|---|---|---|
| Loopdeeloop's course | **done**: the closed course (396 pieces, about 158,000 units) and the practice stretch, with trough, waves and flags | `OceanRingAndFlag`, `OceanRing` | yes: 3 to 6 ms for the water, the picture as a whole takes 8 to 12 |
| Loopdeeswoop's course | **done**, with the loop, where down turns along, and the waterfall | `OceanRingAndFlag` | yes, but a few pictures are dropped at the loop and the waterfall |
| What stands along both | **done**: gates, signs, steps, victory stand, practice stretch, the penguin coach | the same models, reduced | yes |
| The ray | **done**: `SurfRay` with 700 of its 2,492 triangles and its own animations, and Mario's for surfing | - | yes |
| Riding on water | **done** after `SurfRay` in Petari: speeds, steering, waves, jump, falling, camera, countdown, goal, time limit of 180 s in Loopdeeswoop, back to the start of the race after a fall | tilting the remote; here the pad | yes |
| Rolling Green, Rolling Gizmo, Melty Molten: the ball | **done**: a see-through ball with the star inside, which stays upright and faces the camera | `Tamakoro` | yes: the glass is a picture that faces the camera |
| How the ball rolls | **done** after `Tamakoro` in Petari: weight, speed, jump, holes, rails, dash plates, cup, music that follows the speed. The pad stands in for tilting the remote | - | yes |
| Bubble Breeze, Bubble Blast, Gold Leaf: the bubble | **done**: a soft see-through ball with the disc's pictures; it wobbles and bursts | `BigBubble` | yes |
| How the bubble moves | **done** after `BigBubble` in Petari: stylus or pad, sizes, limits | - | yes |
| How Bowser fights | **done** after `Koopa...` in Petari, state by state | - | yes. Left out: the armour of his tail as models of its own, short pauses of the whole scene, the scenes |
| Cages in Gateway | the crystal cage of other levels, made larger | `CapsuleCage` (3,120), `HeavensDoorInsideCage` (2,512) | bars lose their shape when reduced: draw them as part of the level, or as flat see-through pictures of the original |
| The enemy chief in Gateway | an ordinary Goomba, enlarged | `KuriboChief` (2,762) | yes, reduced |
| Meeting places in Gateway | invisible | Lumas and Rosalina, talking | yes, with the story (step 7) |
| Rabbits in Gateway | the original's model, moving stiffly without its animations; running away made up | `TrickRabbit` with its animations, `RunawayRabbit` in Petari | yes |
| Ways between the ships of the Airship Armada | sling stars and flights added here (`ways` in `galaxies.json`); those in Bowser's levels are gone | the cannons on the ships | yes |

- [x] Loopdeeloop, then Loopdeeswoop: course, water, ray, race and surroundings. Tested by a bot in melonDS from boarding to the star, with a fall, with the time
      running out and with the coach. A few numbers are our own: how fast the pad leans over, and that the camera stays out of the water
- [ ] Still missing there: what the coach says and his lessons on the practice stretch, the record time, steering by stylus, fish and gulls
      (`FishGroupA` to `C`, `SeaGullGroup`), `FireworksA`, the ray's own sounds (`SE_SM_SURF_RAY_...`; it borrows Mario's for now), its splashes and shadow
- [ ] Played by a person: is it too hard with the pad? Mainly the waterfall in Loopdeeswoop, where the ray flies off the course at full speed
- [x] Rolling Green and Rolling Gizmo: star ball
- [x] Bubble Breeze and Bubble Blast: bubble, and the fans that blow it away. In Boo's Boneyard they carry Boo Mario
- [x] More poses for bosses, and blending from one to the next, so that they no longer move in steps
- [ ] Gateway: cages, chief, rabbits, meeting places
- [ ] The cannons of the Airship Armada, instead of the added sling stars
- [x] The falling stairs (`KoopaBattleMapStair`) in the Star Reactor and the Galaxy Reactor: a step that is hit shakes, sinks slowly with Mario on it and fades, all with
      the disc's own times for each step. Before, it dropped almost at once and was gone after 1.7 seconds instead of 7. The curved steps of the Star Reactor fall as well now
- [x] Bowser himself above the stairs of the Star Reactor (2026-12-31, melonDS): his scene (`DemoBattleStairsStart`) when Mario comes on to the stairs, the faster music after it,
      a meteor out of his mouth at each step in its time, and his leaps to the next two places and to the platform. If Mario is on the platform before him, the meeting begins at once.
      After a life lost on the stairs he shoots without the scene. START skips it
- [ ] There: the fire bars and the Thwomp behind Mario stay after the scene; in the original its switch (1010) sends them to sleep. With several meteors in the air about 30 pictures a second
- [ ] `shapes.py` and `own`, `ways` in `galaxies.json` are gone, or what is left has its reason noted here

**Rules of play made up for the bosses.** Their models are the original's, their fights were written by eye. Petari has the code of all of them: `TripodBoss...`, `Koopa...`,
`KoopaJrShip`, `OtaKing`.

- [ ] Megaleg: his own walking animations instead of computed steps, the guard wall, the searchlight, all cannons
- [x] Bowser, three times: order, times and distances of his attacks. The two hits on each of the last planets are still our choice
- [ ] Bowser Jr.'s airship, King Kaliente's second fight, Koopas: the same

**The game's own things in the wrong place**

- [x] **Skies:** every galaxy has its own, painted from the disc's model at build time (`tools/skies.py`), all around at once with 256 colours.
      That includes the levels of the GBA version, whose small skies are no longer used
- [ ] Skies look blocky on the DS: 512 x 256 pixels for the whole way around, so each is almost three pixels wide on the screen. More does not fit into the picture memory at once.
      Idea, not tried: twice the size on the cartridge, and only the part around the view in memory, brought in piece by piece as the camera turns
- [x] **Fire and smoke** around projectiles are the original's particles (`tools/fires.py`), **flat glows** its own pictures that face the camera (`tools/cards.py`), and the black hole whirls
- [x] The numbers on the prize ring of `TimerCoinBlock` and the detail of discs and rings come from the disc too
- [ ] **Stars that stand there from the start**, because what brings them is missing (`early_stars`; the galaxies are listed in the last table)
- [ ] **Music** is step 13, **sounds** of enemies and bosses are step 15, figures still made from the GBA version are step 14, dome maps are step 10

- [ ] A last look through the port for anything else that is not from the original. The list above comes from going through the port's code and settings, not from comparing every place in the game

## 17. The scenes inside the game

The original stops the game for short scenes that it plays with its own models: the camera moves, characters act, black bars or a wipe come in. They are not films
(step 11), so they cost hardly any space. The fights feel bare without them, Bowser's most of all. All of it is on the disc: 89 recorded camera moves (`.canm`), and 138 scenes
described in tables (`DemoSheet`: who acts, camera, player, sounds, wipes, times), next to the animations of the characters.

**The first one is in** (2026-12-30, melonDS): Bowser meeting Mario in his Star Reactor, `DemoKoopaVs1Start`. Once Mario comes near him on the platform the scene starts by
itself: the disc's camera, both figures' animations, music, sounds and Bowser's lines. Then both drop to the planet and the fight begins; the launch star that this port had
added there is gone. After losing a life it goes straight to the planet. START skips it.

**The end of that fight is in too** (2026-12-30, melonDS), `DemoKoopaVs1Down`: after the last hit both fall from the planet to the platform, land in smoke, Bowser says his
last words, leaps up and vanishes in a flash. Then the Grand Star rises from the middle of the platform to its original place, where it had been moved to the planet before.

**The second fight has both as well** (2026-12-31, melonDS): `DemoKoopaVs2Start`, in which he comes down from the sky, talks and leaps up with Mario, and the same defeat as
in the first with its own words. After a lost life the fight starts again on the planet at once. Lines of text that were wider than the speech bubble are broken anew
(also one of a Toad in the Gusty Garden). The sling star that this port had added there is gone, and its Grand Star is back at its original place.
The eight steps up to his platform (`KoopaBattleMapStairTurnAppear`) were missing, so that nobody could walk to this fight; they now appear, four at a time, when the two Lumas are
freed from their crystals. A test build climbed them with the pad alone, from the last restart place up to the scene.

**The last fight has all of its scenes** (2026-12-31, melonDS): Peach and Bowser Jr. on the airship at the foot of the stairs (`DemoKoopaMeetPeach`), the start of the attacks
on the stairs (`DemoKoopaBattleStairsVs3Start`), his arrival and roar (`DemoKoopaVs3Start`), the falls to the second planet and into the sun (`DemoKoopaFall`, `DemoKoopaFallSun`)
and his defeat (`DemoKoopaVs3Down`), after which the Grand Star rises. Peach is converted from the disc in two versions: 1,000 triangles where Bowser is not in the picture,
400 where he is, because those shots reach the 2,048 polygons that the DS can show.

- [x] Converter: camera moves, scene tables, animations and texts from the disc at build time (`scenes.json`, `tools/scenes.py`). A new scene is a line in `scenes.json` plus
      the place in the game that starts it
- [x] Player (`scenes.c`): runs a scene by its table, holds Mario's controls, black bars, dialogue, sounds and music, START skips
- [x] Smoke and flashes that come once, from the original's particles (`tools/fires.py`, `puff_at()`)
- [ ] Player: wipes, effects by the disc's own list (now each scene's are named in the code), and skipping only once a scene has been seen (now it can always be skipped)
- [x] Bowser's first fight: the opening
- [x] All three fights: the Grand Star rises on its own side of the planet; before, star and camera could go through the ground
- [x] Bowser's first fight: his defeat
- [ ] Small flaws of these two: a one-pixel black line flickers on his lower lip in the opening's second close look; in the defeat the planet's glow does not die down (`Death`),
      the dark beams of the flash and the whirl of his last turn (`KoopaVanish` 00 01, `KoopaSpin`) are missing, and the flash is coarse
- [x] Bowser's second fight: the opening and his defeat; scenes can be turned to any side
- [x] Bowser's last fight: Peach on the airship, the start of the stairs with the attacks on them, his arrival and roar, the falls from planet to planet and into the sun, his defeat
- [ ] The Grand Star's own camera move (`GrandStar`)
- [ ] Open in the last fight: in the shots with Bowser and the airship the polygon limit is reached, so far scenery is left out and frames take up to 1/30 s; his angrier pose
      on the last planet (`PowerFinal`) is in but was never seen in a test. The climb: a test build got from the foot
      to Bowser with the pad alone, once the steps fell as slowly as in the original; how hard it is somebody has to judge by hand
- [ ] The short pauses and close looks in his fights: hitting the lava, growing angrier (`KoopaDemoPowerUp`)
- [ ] Bowser Jr.: his ship calling Megaleg and King Kaliente and leaving again (`KoopaJrShip`), and with Peach (`KoopaJr`)
- [x] Kamella: both fights (Space Junk 2, Deep Dark 1) with opening, growing angrier and defeat; her staff turns into the star
- [x] Tarantox (Space Junk 3) after the original's states: the cocoon, his arrival, both rounds with acid, glands, eye and back, the three weak spots, the scene between the rounds, his end; the web
      swings and tears, the sticky balls are pulled with the stylus, coins in balls and in the rock lumps
- [ ] Open with Tarantox: frames take 1/30 s during the fight; the camera comes very close for a moment when he turns over. Tested with shots a program aimed, nobody has played it by hand yet
- [ ] The bosses that are in: Dino Piranha, King Kaliente (both fights), Bugaboom, Major Burrows, Megaleg: start, growing angrier, defeat
- [x] Kingfin (Bonefin) after the original's states: his opening, three rounds with zero, two and four helpers, his two returns, cracked bones in the last round, his end.
      He follows his original paths and bends along them. Only shells hurt him; they turn towards his head. His planet has its round sea
- [x] The Undergrunt Gunner in Gold Leaf 3 (water) and Toy Time 3 (electric balls that follow Mario), three pounds on the glass, then the star
- [x] The robot with the rubbish in Battlerock 6 and Dreadnought 6: question with yes and no, half a minute, fifteen heaps, and another try after a lost one
- [ ] Open with these three: nobody has played them by hand yet. Kingfin's stone columns do not break and his small fish (`ChildSkeletalFishBaby`) are missing; the robot has no broom, and the
      other robots of its kind in both galaxies say nothing yet; Deep Dark's gunner still has the simpler figure
- [x] While the robot's clock runs only its planet is drawn: about 250 polygons and 2 ms less a picture in Dreadnought, so the heaps and Bob-ombs keep their detail
- [ ] Speed with these three: about 30 frames a second in Kingfin's later rounds, on the gunner's cake in Toy Time and where the robot is; in Battlerock the picture still touches the 2048 polygons for moments
- [ ] **Bouldergeist** (`Polta`), Ghostly 3 and 4: both fights, his rock hands, his scenes and his music. Not begun
- [ ] Topmaniac: his start
- [ ] Stars: a Power Star appearing and being taken, the Grand Star, the return to the Observatory (`DemoAstroReturn`, six ways)
- [ ] The Observatory: domes and beacon lighting up, Rosalina, Polari, the library, letters (with "Events")
- [ ] Small scenes in the levels: something opens, appears or breaks and the camera shows it. Which level has which is in `DemoSheet`
- [ ] The beginning: the festival, the castle, Gateway (with step 7 and the two films of step 11)
- [ ] Each scene checked for the DS's 2048 polygons: close looks show large models

## Events

What happens between the stars, mostly on the Observatory. Conditions from Petari (`GameEventFlagTable`, `EventUtil`,
`FindingLuigiEventScheduler`). They come in with the step that brings the galaxies they depend on (7 to 9); those marked *now*
need nothing that is missing.

**Hungry Lumas.** Each waits until its dome's Grand Star is won and one certain star is found. It is fed star bits with the pointer,
a few at a time; the amount is kept in the save file. Once full, it turns into its galaxy, with a scene of its own.

| Galaxy | Star bits | Grand Star | Also needs |
|---|---|---|---|
| Sweet Sweet | 400 | 1 | 7 stars |
| Sling Pod | 400 | 2 | Space Junk 3 |
| Drip Drop | 600 | 3 | Beach Bowl 1 |
| Bigmouth | 800 | 4 | Dusty Dune 1 |
| Sand Spiral | 1000 | 5 | Ghostly 1 and Sea Slide 2 |
| Boo's Boneyard | 1200 | 6 | Ghostly 1 and Gateway 2 |
| Snow Cap | 1600 | 6 | Melty Molten 1 |

- [ ] *Now:* feeding, the counter above the Luma, the change into a galaxy, and star bits given kept in the save file
- [ ] Hungry Lumas inside levels, which turn into a new planet

**Lumas and Rosalina**

- [ ] *Now:* Comet Luma: explains the comets, and moves them on for 20 star bits (paid in the pause menu until then)
- [ ] *Now:* the Luma that sells a mushroom or an extra life for star bits
- [ ] Rosalina: what she says after each Grand Star, before the last galaxy and after the ending; the beacon and the domes lighting up
- [ ] Polari: the map, his lessons about domes, travelling and star bits, the news of new galaxies
- [ ] Library: opens with the third Grand Star; its chapters follow at 24, 28, 32, 40, 49 and 58 stars, the last ones after the ending
- [ ] Red star: flying Mario on the Observatory, from the second Gateway star
- [ ] Green stars (Battlerock 7, Buoy Base 2, Dusty Dune 7): with all three, the launch star to the Trial Galaxies

**Toads and Luigi**

- [ ] Toad brigade: rescued in Honeyhive 1, gathers on the Observatory from 7 stars; what they say changes with every Grand Star
- [ ] Luigi: rescued in Ghostly 1, then goes missing three times. A letter with a picture tells where he is: Good Egg 6, Battlerock 7, Honeyhive 6
- [ ] Letters: Peach's with extra lives, and those of the others

**First times and endings**

- [ ] *Now:* explained once: each of Mario's suits, life and 1-up mushrooms
- [ ] Lessons for riding on water, the ball and the bubble
- [ ] Opening scenes: the prologue, and the first arrival in a galaxy
- [x] Ending and credits; purple comets start only then. Second ending with every star of the port
- [ ] After it, playing as Luigi. With 120 stars as both,
      Grand Finale opens

## The whole game in numbers

Counted on the disc and in Petari. *Needs*: stars before it opens; Hungry Luma galaxies cost star bits instead. *New objects*: kinds of
objects that no level in the port uses yet (scenery included), a measure of the work.
*In the port*: enter = level and star only; boss = with its original boss (step 7); own ride = with a stand-in designed for this port, to be replaced by the original (step 16).

| Dome | Galaxy | Name in Petari | Stars | Needs | New objects | In the port |
|---|---|---|---|---|---|---|
| Start | Gateway | `HeavensDoor` | 2 | 0 | 40 | enter |
| 1 Terrace | Good Egg | `EggStar` | 6 | 1 |  | yes |
|  | Honeyhive | `HoneyBeeKingdom` | 6 | 3 |  | yes |
|  | Loopdeeloop | `SurfingLv1` | 1 | 5 | 14 | yes |
|  | Flipswitch | `FlipPanelEx` | 1 | 7 | 5 | yes |
|  | Bowser Jr.'s Robot Reactor | `TriLegLv1` | 1 | 8 | 41 | boss |
|  | Sweet Sweet | `BeltConveyerEx` | 1 | 7, 400 bits | 13 | enter |
| 2 Fountain | Space Junk | `StarDust` | 6 | 9 | 58 | enter |
|  | Rolling Green | `TamakoroExLv1` | 1 | 11 | 13 | own ride |
|  | Battlerock | `BattleShip` | 7 | 12 | 66 | enter |
|  | Bowser's Star Reactor | `KoopaBattleVs1` | 1 | 15 | 24 | boss |
|  | Hurry-Scurry | `BreakDownPlanet` | 1 | 18 | 2 | yes |
|  | Sling Pod | `CocoonEx` | 1 | 400 bits | 12 | enter |
| 3 Kitchen | Beach Bowl | `HeavenlyBeach` | 6 | 16 |  | yes |
|  | Bubble Breeze | `CubeBubbleExLv1` | 1 | 19 | 19 | own ride |
|  | Ghostly | `Phantom` | 6 | 20 | 70 | enter |
|  | Bowser Jr.'s Airship Armada | `KoopaJrShipLv1` | 1 | 23 | 22 | boss |
|  | Buoy Base | `OceanFloaterLand` | 2 | 30 |  | yes |
|  | Drip Drop | `TearDrop` | 1 | 600 bits | 10 | enter |
| 4 Bedroom | Gusty Garden | `CosmosGarden` | 6 | 24 |  | yes |
|  | Freezeflame | `IceVolcano` | 6 | 26 |  | yes |
|  | Dusty Dune | `SandClock` | 7 | 29 | 79 | enter |
|  | Bowser's Dark Matter Plant | `KoopaBattleVs2` | 1 | 33 | 49 | boss |
|  | Honeyclimb | `HoneyBeeEx` | 1 | 42 | 11 | enter |
|  | Bigmouth | `FishTunnel` | 1 | 800 bits | 9 | enter |
| 5 Engine Room | Gold Leaf | `ReverseKingdom` | 6 | 34 | 30 | enter |
|  | Sea Slide | `OceanRing` | 6 | 36 | 26 | enter |
|  | Toy Time | `Factory` | 6 | 40 | 78 | enter |
|  | Bowser Jr.'s Lava Reactor | `FloaterOtaKing` | 1 | 45 | 9 | boss |
|  | Bonefin | `SkullShark` | 1 | 55 | 12 | enter |
|  | Sand Spiral | `TransformationEx` | 1 | 1000 bits | 14 | enter |
| 6 Garden | Deep Dark | `OceanPhantomCave` | 6 | 46 |  | yes |
|  | Dreadnought | `CannonFleet` | 6 | 48 | 68 | enter |
|  | Matter Splatter | `DarkRoom` | 1 | 50 | 14 | enter |
|  | Melty Molten | `HellProminence` | 6 | 52 | 92 | enter |
|  | Boo's Boneyard | `TeresaMario2D` | 1 | 1200 bits | 14 | enter |
|  | Snow Cap | `SnowCapsule` | 1 | 1600 bits | 8 | enter |
| Centre | Bowser's Galaxy Reactor | `KoopaBattleVs3` | 1 | 60 | 47 | boss |
| Trials | Rolling Gizmo | `TamakoroExLv2` | 1 | green stars | 21 | own ride |
|  | Loopdeeswoop | `SurfingLv2` | 1 | green stars | 10 | yes |
|  | Bubble Blast | `CubeBubbleExLv2` | 1 | green stars | 18 | own ride |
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

## Known limitations

Everything known to be missing, simplified or untested, apart from the galaxies and events that are not in yet. For the galaxies that
are in, the missing objects were found by looking for each object of the disc at its place in the finished level.
What this port made up in place of an original is listed in step 16.

**Missions of the galaxies that are in**

- [ ] Both races against Cosmic Mario and Beach Bowl's Cyclone Stone (3 and 4) were checked with Mario put in place by the test build, not
      played from start to finish
- [ ] Speed run comets: the time limit is set only for Good Egg 4; each new galaxy with one needs its time in `missions.c`
- [ ] Not solved by the test bot, so never played to the end here: catching rabbits, the penguin race, opening cages, the ghost races
- [ ] The bot does not always land the last hit on Kamella
- [ ] The bosses of domes 1 to 4, water, ball and bubble were tried by a bot that is put in place and steers by itself, so how hard and how pleasant they are
      nobody has judged. Not played in one go: the way to each boss, Rolling Green's meadow with the holes, and in Rolling Gizmo the first
      zigzag and the two blocks that move across the last road (they push the bot off). In both bubble levels the bubble was set down near
      the star; the way between, the mines and the stylus wind were not played
- [ ] Megaleg and Bowser Jr. were written from how the original plays, not measured against it: timing, speed and distances differ. They
      borrow sounds of other bosses (step 15); there are no scenes before and after their fights (step 17)
- [ ] Megaleg: his way of walking is computed, the original's animations for it are not used; the searchlight, the guard wall and the lower
      cannons are missing. Drawing him whole takes most of what the DS can show, so frames below 60 fps happen while he fills the picture
- [ ] Bowser Jr.: in the back corner of the deck, by the cabin, the camera looks down steeply
- [ ] King Kaliente's second fight was played by a test build that keeps Mario on his plate and hits every coconut, up to the Grand Star. By hand nobody has
      tried it: how fast the plates sink, the flames and the arches move and how often he throws are estimates. Bowser Jr.'s ship that calls him,
      the sparks over the lava and the heat haze are missing. While he, five flames and the meteors are in view, single frames take longer than 1/60 s
- [ ] The last Bowser was played by a test build that puts Mario where each hit is possible, planet by planet, not in one go and not by hand. Two hits on
      each planet are this port's choice (`BOWSER_ROUND`). The way to the stairs was not played. During the flights and in single other frames it drops below 60 fps
- [ ] Particles are in for projectiles and flames only; dust, sparks, splashes and the many others of the original are missing or the GBA version's
- [ ] Films: fast scenes show blocks, as they are kept small. Nobody has listened to their sound on the DS yet
- [ ] Good Egg's King Kaliente stands in an empty basin: his pool of lava (`OtaKingMagma`) is not in
- [x] Dreadnought 1: Mario fell around the first planet and never landed; repaired on 2026-12-30. The planet (`BeamGoRoundPlanet`) keeps its ground in a second file,
      which the original hangs on two joints of the model, once for each half; `tools/galaxy.py` now does the same (`HALVES`)
- [ ] The electric beams of that planet (`BeamGoRoundBeam`, 16 of them, which hurt Mario) are not in yet
- [ ] Ground-pound switches: their ground also has a second file, of which only one triangle is taken; not looked into
- [ ] **Ghostly: a crash reported by the owner** on 2026-12-30, not found, and set aside at the owner's wish. All six missions ran in melonDS with Mario put next to one object after the other, as Luigi, as Boo
      Mario, reloaded many times, and entered from the title. Memory is the suspect: in the worst case only 6 to 17 KB of 2.2 MB stay free there. Still to try: a real DS, flying
      by launch and pull stars, losing a life. The mission, and any text on the lower screen, would help
- [ ] Ghostly 2: Mario falls near the start and was never seen to land in a test (2026-12-30); perhaps missing ground, as in Dreadnought
- [ ] 16 star bits at once, just thrown, take about 4 ms of a picture's time, 47 about 7 ms; the picture rate can drop to 30 for a moment
- [ ] Room: the data read from the card (`.window`) may be 76 MB (can grow to 96, each 4 MB cost 1 KB of RAM). The game has about 63 MB, the test ROM with all versions of the models about 73. What stays in
      RAM (`.main`) went down on 2026-12-30 from 1.33 to about 1.2 MB, the build stops at 1,250,000 bytes: small tables are read from the card too, models no longer need their
      whole pictures in RAM while loading, and unused parts of the C library are out. Tables of shapes to touch must stay in RAM, or fights get slow.
      Before this, Good Egg 1 stopped in the test ROM with "short read" for want of memory
- [ ] The breath of the Mechakoopas sets Mario alight in the code, but no test has shown it: the one in Dreadnought was not there to be tried
- [ ] Koopas outside the airship (Bigmouth, Dreadnought, Dusty Dune, Sea Slide, Space Junk) have not been looked at
- [ ] The new enemies walk straight towards Mario and back home; the original's way around obstacles is not in. They do not fall off edges, they stop there
- [ ] Clouds carry their full rain to the end of its length, also through ground
- [ ] Missions whose star still lies there from the start, by what is missing: Battlerock 7 (Luigi), Ghostly 1 (Luigi), 2 (Boo race), 3 and
      4 (Bouldergeist), Drip Drop (eel's children), Dusty Dune 6 (cage), Gold Leaf 1 (rabbit), Sea Slide 1 (Guppy) and 2 (penguin race), Toy Time 1 (mechanical Bowser), Boo's Boneyard (Boo race), Snow Cap (rabbits)

**Objects that are not in the engine, galaxies that are in**

- [ ] The new enemies and finds of step 8 work in the converted galaxies only so far; the first ten levels still lack them (treasure chests, urchins, jellyfish, crabs, moles)
- [ ] Several galaxies: lines of coins (`RailCoin`; in the converted galaxies they are there), fish (`FishGroupA` to `F`), water plants, Bloopers (`Gesso`), gulls, blocks that break into coins or star bits (`SplashCoinBlock`, `SplashPieceBlock`)
- [ ] Good Egg: shooting stars, propellers of the wreck, breaking ice layer, hints for the spin and the pointer
- [ ] Honeyhive: small bugs (`BirdLouseL`, `BirdLouseS`), waterfalls, falling leaves, some plants, areas that limit wall jumps and bee climbing
- [ ] Beach Bowl: penguin coach and pupils, Cataquacks (`Poihana`), eels (`Snakehead`), bats (`BasaBasa`), swinging rope, all 14 shells to swim with (`JetTurtle`; the engine has them, Deep Dark uses them), spring mushroom, timed ground-pound
      switches, waterfalls, mirror surface
- [ ] Freezeflame: fire and ice enemies (`Meramera`, `IceMeramera`), snowmen and snow piles, land urchins and their launcher, lava geysers and sparks,
      blocks that push out of walls (`Tsukidashikun`), heat haze
- [ ] Buoy Base: laser balls (`BallBeamer`), the spring top (`BegomanSpring`), the propeller on the sea floor, hint areas
- [ ] Deep Dark: jellyfish, crabs, electric and bony fish, mines (`Kiraira`), two of the Boos, targets of the arrow switches, fire bars, dash rings, whirlpools, levers to spin
- [ ] Gusty Garden: moles (`Mogu`), flying needle plants, pokey heads (`SamboHead`), iron cannons, weather vanes, streams of star bits
- [ ] Observatory: Toads, travelling Lumas, Polari, the domes' entrances and lights, the parts that turn, torch lights, return scenes after a star

**Levels and drawing**

- [ ] The start of Good Egg and of Flipswitch: the slowest frames take 17 to 19 ms, with the old models and textures too
- [ ] The DS has no smaller versions of a texture for the distance, so fine patterns sparkle a little far away
- [ ] An idea for far more detail, not tried: draw each scene in two halves in turn and show them together, at 30 pictures a second. **Only if all 3D
      stays on the upper screen**; the lower one will not show any. The usual way uses both screens' hardware and a 128 KB memory bank per half,
      which the textures need now, so whether it can work at all has to be found out first
- [ ] Other figures of the GBA version with mirror-like materials may have their pictures mixed up like the launch pad had: not checked
- [ ] Only Mario stands on moving platforms; enemies and the camera pass through them. At most 24 different platform shapes in a level
- [ ] Galaxies that reach the limit of 2048 polygons in places, so that far scenery drops out: Bubble Breeze, Robot Reactor, Galaxy Reactor
      (frames up to 26 ms), Ghostly, Toy Time. The robot's place in Battlerock reaches it too
- [x] Large pale surfaces near stars were the glow around a Power Star (`PowerStarHalo`), taken for a solid object; Melty Molten's flat sky was its sun, taken for ground.
      Both are out of the levels now
- [ ] So the glow that shows a Power Star from far away is missing everywhere (`PowerStarHalo`)
- [x] Ghostly's dark room was reduced to 319 triangles, which showed as a green wedge; it has a larger share now. About 51 KB of memory are left there, the least known of all levels
- [x] Close things were cut off too far from the camera in small levels: Boo Mario vanished in Boo's Boneyard. The limit is now the same 26 units everywhere
- [x] All 45 levels one after the other on 2026-12-29, mission 1, about 7 seconds each with the test bot: every one loads, and a picture takes 3.8 to 14.5 ms on average.
      Of 400 pictures late (over 1/60 s): Deep Dark 125, Star Reactor 41, Loopdeeloop 40, Castle Gardens 40, Beach Bowl 35, all others 0 to 15
- [ ] Single long pictures in that round: Robot Reactor 89 ms, Buoy Base 49 ms, Star Reactor 42 ms. Why Deep Dark is late this often has not been looked into
- [x] Changing directly from one large level to another could stop with "no memory for level data", for example from Honeyhive to Good Egg through the test menu.
      Pieces of the old level's figures stayed in memory. They are now cleared first; all levels were loaded in turn
- [ ] Honeyhive 2: a small triangular gap in the ground by the wooden barrier, seen from close by. Not looked into
- [x] Poles are built like the original's (2026-12-31): foot and knob keep their size and only the shaft between them is stretched. Before, all of it was, and the brown
      foot became a beam. The flags that hang on poles are there too: Rolling Green, Rolling Gizmo, Melty Molten, Sea Slide
- [ ] The other flags are still missing: airships, castles, Bowser's levels, the race courses, and Loopdeeloop's, which has a stick of its own. The flags' waves are simple ones;
      the original moves every point of the cloth by wind and gravity. No sound of the cloth, no handstand on top of a pole yet
- [ ] The stalks of the sling pods are not drawn. Until 2026-12-31 the stylus did not take hold of a pod at all, in no galaxy; that is mended, and
      pull and shot were tested with a simulated stylus
- [x] Things the disc places in two layers at once stood there twice (the saucers of Battlerock and others); mended in the converter. **Ghostly still has the old state** and gets it with its next conversion

- [ ] Areas for light, bloom, depth of field, blur, lens flares, mirrors, heat haze and echo are ignored in every galaxy
- [ ] Converted galaxies: small round planets are angular; animated scenery needs code or is left out; small separate
      parts can be left out by the reduction; one kind of gravity (cone) is missing
- [ ] Most a converted level can have: 29,000 triangles to stand on, 32,000 points close by, 1,535 points far away. Very large galaxies may have to be split
- [ ] Camera types replaced by a fixed direction: list in step 6
- [ ] Simple models: the figures named in step 2; Burrows' other three faces, Dino Piranha's petals
- [ ] Below 60 fps at times: the turning drums of Beach Bowl 3 and 4 (single frames up to 23 ms), tower of Buoy Base, two rooms of Freezeflame 3, the crates by Deep Dark's ghost ship. In crowded views the farthest scenery drops out
- [ ] Deep Dark's marble planet: half of the glass shell is missing (as in the GBA version)

**Around the levels**

- [ ] Domes after the Terrace are a list on the lower screen; no story scenes, letters or library yet
- [ ] Prankster comets come from 5 stars and move on by themselves with every star; star bits for the Comet Luma are paid in the pause menu
- [ ] No second player (Co-Star), no motion controls: spin is a button
- [ ] Nobody has listened to the boss music on the DS
- [ ] The Wii Remote's rumble has no counterpart: a Rumble Pak in the GBA slot could do it, not tried
- [ ] Without SD card access nothing is saved; the lower screen says so. Only the USA disc works, texts are in English
- [ ] Mario's movement was never compared side by side with the original or the GBA version

**Not tried on a real DS** (one flashcart tried in all): four sound effects, Rosalina and the bosses from the original models, the energy ball,
everything of step 5, the sharper textures and the figures from the original models, Hurry-Scurry, Flipswitch, every converted galaxy, the bosses of domes 1 to 5, the last fight, water, ball and bubble, the films and the credits

## What each missing galaxy still needs

Kinds of objects that the engine lacks and that are more than still scenery, by their names on the disc. The number is a better measure of the work than the one
in the big table, which counts scenery too. Shortest lists first makes the quickest progress.
*Star there early* lists the missions whose star should be brought out by a boss, a race or something to collect that is not in the engine;
until it is, the converter puts the star at its place from the start.
The fights of domes 1 to 4 bring their own cannons, shells and steps, so some of the names listed there (`TripodBoss...`) are only partly missing.
Areas for light and cameras, flags and other things without a part in the game are left out of the list.

| Galaxy | Kinds | Names |
|---|---|---|
| Gateway | 7 | CelestrialSphere, DemoRabbit, KoopaJrNormalShipA, MorphItemNeoFoo, PurpleCoinStarter, Steam, TicoBaby |
| Loopdeeloop | 4 | FishGroupA, FishGroupB, FishGroupC, SeaGullGroup |
| Bowser Jr.'s Robot Reactor | 8 | DemoKoopaJrShip, TripodBossBottomKillerCannon, TripodBossCore, TripodBossGuardWall, TripodBossKillerGenerater, TripodBossKinokoOneUp, TripodBossUnderKillerCannon, TripodBossUpperKillerCannon |
| Sweet Sweet | 1 | CircleStrawberry |
| Space Junk | 9 | CoinBox, IceLayerBreak, IcePlanetLight, SpaceDustL, SpaceStickA, SpaceStickB, SplashPieceBlock, StarPieceCluster, StarPieceClusterBreak |
| Rolling Green | 0 | nothing known |
| Battlerock (star there early: 7) | 7 | BattleShipExplosionMetal, BattleShipExplosionRock, BegomanBaby, CrystalCageMoving, SearchBeamer, SplashPieceBlock, TicoShop |
| Bowser's Star Reactor | 2 | KoopaPowerUpSwitch, LavaSparksS |
| Sling Pod | 0 | nothing known |
| Bubble Breeze | 2 | BigBubbleCameraBox, UFOKinokoLandingBlackSmoke |
| Ghostly (star there early: 1 2 3 4) | 19 | BasaBasa, BombTeresa, DarknessRoomDoorA, EffectTeresa, IceLayerBreak, IcicleRockLight, Kabokuri, KeySwitch, PhantomTorch, Polta, SpaceDustL, SplashCoinBlock, StringSpider, TeresaMansionDoorA, TeresaMansionDoorB, TeresaMansionEntranceDoor, TeresaRacer, TicoShop, TrampleStar |
| Bowser Jr.'s Airship Armada | 7 | ChildKameck, FireBallBeamKameck, KoopaJrSmallShipA, SearchBeamer, SplashPieceBlock, StringSpider, TicoShop |
| Drip Drop (star there early: 1) | 9 | ChildSkeletalFishBaby, ExterminationSkeletalFishBaby, FishGroupA, FishGroupB, FishGroupC, FishGroupD, OceanSphere, PenguinMaster, SubmarineVolcano |
| Dusty Dune (star there early: 6) | 17 | BombBird, DharmaSambo, EyeBeamer, PhantomBonfire, SandBreezeL, SandBreezeS, SandCapsulePressGround, SandUpDownKGBaseEffect, SandUpDownTowerTopEffect, SandUpDownTriRock, SplashPieceBlock, SunakazeKun, TwisterSan, TwisterSanSlim, UFOSandObstacleAEffect, UFOSandObstacleBEffect, UFOSandObstacleCEffect |
| Bowser's Dark Matter Plant | 4 | DarkMatterCube, DarkMatterCylinder, KoopaPowerUpSwitch, LavaSparksS |
| Honeyclimb | 0 | nothing known |
| Bigmouth | 13 | CircleShell, FishGroupA, FishGroupC, FishGroupD, FishGroupE, FishGroupF, OceanSphere, PenguinMaster, SkeletalFishBaby, WaterDropBottom, WaterDropTop, WaterPlant, WhirlPoolAccelerator |
| Gold Leaf (star there early: 1) | 12 | BirdLouseS, CircleShell, DeadLeaves, FallRedLeaf, ForestWaterfallL, ForestWaterfallS, GhostPlayer, MagicBell, Pompon2Plant, Pompon4Plant, SplashPieceBlock, TrickRabbitFreeRun |
| Sea Slide (star there early: 1 2) | 21 | CircleShell, DashRing, FireworksA, FishGroupA, FishGroupB, FishGroupC, FishGroupD, GhostPlayer, PenguinMaster, PenguinRacer, PenguinRacerLeader, SeaGullGroup, Snakehead, SnakeheadSmall, StringSpider, SubmarineSteam, Syati, TalkSyati, WaterPlant, WaterRoad, WhirlPoolAccelerator |
| Toy Time (star there early: 1) | 11 | BasaBasa, CircleStrawberry, ClockworkHandle, FireBallBeamKameck, FirePressure, MiniMechaKoopaPartsFan, PhantomBonfire, RingBeamer, SearchBeamer, SnowS, SplashPieceBlock |
| Bowser Jr.'s Lava Reactor | 2 | DemoKoopaJrShip, LavaSparksS |
| Bonefin | 5 | BirdLouseL, BirdLouseS, ChildSkeletalFishBaby, SubmarineSteam, SubmarineVolcano |
| Sand Spiral | 4 | BasaBasa, FireBallBeamKameck, SandBreezeS, SpaceDustL |
| Dreadnought | 9 | BegomanLauncher, EyeBeamer, IronCannonLauncher, OceanSphere, QuarterRollGravityRoomArrow, RingBeamer, SplashPieceBlock, SpringJetWater, TicoShop |
| Matter Splatter | 1 | FireBallBeamKameck |
| Melty Molten | 19 | FallingSmallRock, LavaBreakColumn, LavaBreakRockA, LavaBreakRockB, LavaBreakRockC, LavaBreakRockD, LavaFallDownColumnA, LavaFallDownColumnB, LavaHomeVolcanoFallingRock, LavaHomeVolcanoFlow, LavaObstacleRockHomeA, LavaObstacleRockHomeB, LavaObstacleRockShell, LavaProminenceWithoutShadow, LavaSpaceStickA, LavaSpaceStickB, LavaSparksS, MeteorStrikeEnvironment, TicoShop |
| Boo's Boneyard (star there early: 1) | 2 | Banekiti, TeresaRacer |
| Snow Cap (star there early: 1) | 8 | SnowBlockA, SnowCapsulePlanet, SnowFloor, SnowMan, SnowS, SnowplowSwitch, TrickRabbitFreeRunChild, TrickRabbitFreeRunCollect |
| Bowser's Galaxy Reactor | 8 | KoopaPowerUpSwitch, LavaBreakRockD, LavaSparksS, MagnumKiller, OceanSphere, SnowS, SpaceStickB, TwisterSanSlim |
| Rolling Gizmo | 0 | nothing known |
| Loopdeeswoop | 5 | FireworksA, FishGroupA, FishGroupB, FishGroupC, SeaGullGroup |
| Bubble Blast | 1 | BigBubbleCameraBox |
| Grand Finale | 11 | CirclePurpleCoinGroup, FlagPeachCastleA, FlagPeachCastleB, FlagPeachCastleC, KinopioAstro, PenguinCoach, PenguinMaster, PenguinRacer, PenguinRacerLeader, PhantomBonfire, PurpleRailCoin |

## Test options

`DEFS="..." OUT=name bash build.sh`: `-DSTATS` (numbers on the lower screen),
`-DTEST_MENU` (everything open, START = the GBA version's test menu with all levels and missions, SELECT = next level, nothing announced, save file `smg-ds-test.sav`), `-DFROM_TITLE` (`AUTOTEST` starts at the title),
`-DFIRST_STAGE=n -DFIRST_MISSION=n`,
`-DAUTOTEST={frame,keys},...`, `-DTEST_OPEN=statement`, `-DLOOK_AT=type,which,distance,height,seconds[,lift]`, `-DCORE_LOOK=n` (energy ball, 0 to 6),
`-DLOOK_MARIO=distance,height,sideways`, `-DAUTOTOUCH={frame,x,y},...` (x < 0: lifted), `-DTEST_TICK=statement` (no `{...}` at its very end: the command line drops such braces),
`-DHOP=frames`, `-DSTATS -DSLOW` (the slowest frames), `-DOLD_MODELS`, `-DGALLERY=firstpage -DGALLERY_HOLD=ticks` (each object as in the GBA version, the new one, and its simpler version for further away), `-DSWEEP=first,count`, `-DLAP=first,count` (with `-DSTATS -DSTATS_EVERY=99999999`: ten places in each level, then a table of late pictures, average and longest time in 1/10 ms, polygons), `-DSTATS -DSOUND_TEST=1463` (1232 for effects).

`-DSOUND_GAPS`: how long the music had nothing new to play (with `-DSTATS`, `-DMENU_STATS` or `-DFILM_STATS`).
Title and file select: `-DMENU_KEYS={frame,keys},...`, `-DMENU_TOUCH={frame,x,y},...` (x < 0: lifted), `-DMENU_SKIP=n` (frames before the first picture),
`-DMENU_FILES` (every file in use, each with its own head; overwrites the card's), `-DMENU_STATS=n` (stop there and report), `-DMENU_TIME=n`.

`-DFIGURE_LIST=picture` (what each figure costs in that picture), `-DSHOW_FIGURES={names,...}` (these figures in rows before the camera), `-DFIRE_TEST={kind}` (two of these fires), `-DNO_MUSIC`, `-DSOUND_TEST=period`.

`-DFILM_STATS`: a film ends with a report of how long its pictures took and how many came too late; `-DFILM_COUNT=n`: only its first n pictures;
`-DFILM_SKIP=n`: START is pressed after n.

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
