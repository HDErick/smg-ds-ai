# Super Mario Galaxy DS: roadmap

Target: the whole of Super Mario Galaxy on a **regular Nintendo DS** (4 MB RAM, 67 MHz ARM9), not DSi only: title,
file select, prologue, the Observatory opening up dome by dome, all galaxies, 120 stars, the ending and what comes after.
The order of events and the unlock rules follow the decompiled game, [Petari](https://github.com/SMGCommunity/Petari).

Base: the game code of [smg-gba](https://github.com/TobiasFriedly/smg-gba), drawn by the DS 3D hardware instead of the
GBA software renderer.

**Where it stands:** 9 of 42 galaxies with their 40 of 120 stars play much as they should. Another 32 (all but the Grand Finale)
can be entered, walked through and left with a star, but without much of what makes them special: story, races, Boo and Spring Mario
and many enemies are missing. Megaleg, Bowser (all three fights) and Bowser Jr.'s airship are in, from the original models. Riding on water, the rolling ball and the bubble are in as this port's own designs. Title, save files and unlocking are in; there is no story yet.

| Step | |
|---|---|
| 0 to 3: groundwork, Mario, levels, HUD, menus, sound | done |
| 4: bosses, looks and speed of the galaxies that are in | done, except for checks on a real DS and by a person |
| 5: title, save files, progression | main part done, not yet tried on a real DS |
| 6: a converter for any galaxy, with automatic polygon reduction | works, first new galaxy in; open points under "Known limitations" |
| 7: the way to the ending | **in progress**: every level is in and Gateway's chain of tasks works, domes 1 to 5 have their original bosses and Bowser can be fought to the end in his Galaxy Reactor; the story, the ending and the credits are missing |
| 8: the rest of the 120 stars | **in progress**: every level is in, so are riding on water, rolling ball and bubble; the other new kinds of play are missing |
| 9: after the ending | to do |
| 10: title, file select and maps that look like the original's | to do, once every galaxy and star is in |
| 11: the pre-rendered cinematics | to do, low priority |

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
- [ ] A smallest number of triangles per planet, so that small round planets stay round
- [ ] Cone gravity (`gcone`, Sea Slide): the engine does not know it, the converter leaves it out and says so
- [ ] Moving parts of a level (`part` lines) for converted galaxies
- [ ] Camera types that the converter still replaces by a camera with a fixed direction. In galaxies of the port:
      INWARD_TOWER (Observatory, Beach Bowl, Honeyhive, Freezeflame), WATER_PLANET and WATER_PLANET_BOSS (Beach Bowl),
      MTXREG_PARALLEL (Bugaboom), GROUND, INNER_CYLINDER and TWISTED_PASSAGE (Deep Dark), RAIL_FOLLOW, RAIL_WATCH, TRIPOD_PLANET,
      FOO_FIGHTER, and CHARMED_VECREG outside boss fights. Elsewhere also TRIPOD_BOSS_JOINT, 2D_SLIDE, CHARMED_TRIPOD_BOSS,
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
  - [x] Dome 2, Star Reactor: **Bowser** (`bowser.c`). Shock waves, fire, his rolling shell; lure him onto a glass plate over the lava, then spin
  - [x] Dome 3, Airship Armada: **Bowser Jr.** and his ship (`bowserjr.c`). Cannonballs and Bullet Bills; spin a Koopa on the deck, take its shell
        and throw it. Koopas (`koopa.c`) now also walk in the other galaxies that have them. The ships are linked by sling stars instead of cannons
  - [x] Dome 4, Dark Matter Plant: **Bowser** again, with his later attacks
- [ ] The rest of those four levels: the enemies, switches and stairs in the table at the end, Dusty Dune, Space Junk and Battlerock
- [x] Dome 5, Lava Reactor: **King Kaliente** again, in his second look from the disc (`lava_reactor.c`). He throws the first coconut back too, so it
      takes two, two and three returns. After the first hit small flames bounce after Mario, which only star bits put out; at the second his crown
      flies off (in Good Egg too) and meteors fall until he is beaten. On the way: mesh plates that sink under Mario, arches of lava that
      leap over them, the launch star that comes once both Octoombas are gone. Flames and arches are now in Melty Molten and Galaxy Reactor as well
- [x] Platforms, machines and objects converted from the disc were drawn inside out (their far inner walls showed instead of the near outer ones), in every
      converted galaxy; they are the right way round now
- [x] Bowser's Galaxy Reactor: the **last Bowser** on his three planets (`bowser.c`). Meteors knock the stairs away behind Mario on the way up; he roars
      and throws Mario to the first planet. There he rolls as a boulder and is stopped by a spin at his head; on the second Mario punches the
      springy bulbs at him; the third has the glass plates over the lava again. Two hits on each, then the Grand Star. Who loses all health
      starts at the foot of the stairs and gets back to the planet that was reached
- [x] The planets of all three Bowser fights are round (1,500 to 1,800 triangles each, `"fine"` in `galaxies.json`), his flames are his own from the disc
      (`KoopaFire`), and plain fireballs glow red instead of being black stones
- [ ] After the last fight: the scenes with Peach and Bowser Jr., the ending, the credits

## 8. The rest of the 120 stars

- [x] All of them converted: every level loads and shows, and mission 1 ends with a star in each (missions 2 and 3 checked in five of the
      large galaxies). In Dusty Dune and Melty Molten a crystal cage has to be broken first;
      those two were not played to the star
- [x] Shared objects: platforms that move on rails, turn or wait for Mario, conveyor plates, space mines, fire bars, meteors, lava geysers,
      fire nozzles, sticky walls, sling pods (hang on, pull with the stylus, let go)
- [x] Poles can be climbed in the converted levels too, and are no longer as thick as they are tall
- [x] Launchers and stars that wait for something the engine lacks are there from the start (`open_ways`, `early_stars` in `galaxy.py`)

Ticked below when a galaxy has its own objects, not only its level:

- [ ] Large galaxies: Ghostly, Gold Leaf, Sea Slide, Toy Time, Dreadnought, Melty Molten
- [ ] Small galaxies: Loopdeeloop, ~~Flipswitch~~, Rolling Green, ~~Hurry-Scurry~~, Bubble Breeze, Honeyclimb, Bonefin, Matter Splatter
- [ ] Hungry Luma galaxies: Sweet Sweet, Sling Pod, Drip Drop, Bigmouth, Sand Spiral, Boo's Boneyard, Snow Cap
- [ ] Trial galaxies: Rolling Gizmo, Loopdeeswoop, Bubble Blast
- [x] Riding on water (Loopdeeloop, Loopdeeswoop): a raft on a course of this port's own; left and right steer, up is faster, down brakes,
      A hops. One lap brings the star. The original's penguin race is not in
- [x] Rolling ball (Rolling Green, Rolling Gizmo): Mario runs on top, the pad rolls, A hops over steps of up to 400 units. Rails, holes, dash
      plates and the last cup work
- [x] Bubble (Bubble Breeze, Bubble Blast; the ones in Gold Leaf were not tried): the stylus blows it away from where it points, or the pad
      pushes, A gets out. Mines and deadly walls burst it. The code is in `rides.c`, the models are this port's own too
- [ ] New kinds of play still missing: Boo and Spring Mario, flying Mario, 2D parts

## 9. After the ending

- [ ] Purple coins on the Observatory, Luigi's missions and letters, the library with Rosalina's story, 120 stars, playing as Luigi,
      Grand Finale (star 121). Details under "Events"

## 10. Menus that look like the original's

Wanted by the project's owner, after every galaxy and star is in. Until then the plain menus of step 5 do the job.

- [ ] Title: the logo on the dark starry sky, instead of over the Observatory
- [ ] File select: the six files as small planetoids in space, each with the head of its character (Mario, Luigi, Yoshi, Toad, Peach
      and so on) to choose from; copy and delete there
- [ ] Rooms and galaxy maps for the domes after the Terrace, and the map of the whole universe
- [ ] Pause menu, star list and messages in the original's style

## 11. Pre-rendered cinematics (low priority)

The disc holds nine films (`MovieData/*.thp`): two for the prologue, one before the last fight, the endings and epilogues, three of them
with a second version for Luigi. Until they are in, the game goes straight on where one would play.

- [ ] Converter: from the user's own disc at build time to a small format for the DS (256x192, fewer pictures a second), with sound
- [ ] Player: reads from the card while it draws, can be skipped. To measure first: how fast flashcards read, and how large the `.nds` gets
      (the films are 2.4 GB on the disc). Leaving them out must stay possible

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
- [ ] Ending and credits; purple comets start only then. Second ending with 120 stars; after it, playing as Luigi. With 120 stars as both,
      Grand Finale opens

## The whole game in numbers

Counted on the disc and in Petari. *Needs*: stars before it opens; Hungry Luma galaxies cost star bits instead. *New objects*: kinds of
objects that no level in the port uses yet (scenery included), a measure of the work.
*In the port*: enter = level and star only; boss = with its original boss (step 7); own ride = with this port's own kind of play (step 8).

| Dome | Galaxy | Name in Petari | Stars | Needs | New objects | In the port |
|---|---|---|---|---|---|---|
| Start | Gateway | `HeavensDoor` | 2 | 0 | 40 | enter |
| 1 Terrace | Good Egg | `EggStar` | 6 | 1 |  | yes |
|  | Honeyhive | `HoneyBeeKingdom` | 6 | 3 |  | yes |
|  | Loopdeeloop | `SurfingLv1` | 1 | 5 | 14 | own ride |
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
|  | Loopdeeswoop | `SurfingLv2` | 1 | green stars | 10 | own ride |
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

**Missions of the galaxies that are in**

- [ ] Both races against Cosmic Mario and Beach Bowl's Cyclone Stone (3 and 4) were checked with Mario put in place by the test build, not
      played from start to finish
- [ ] Speed run comets: the time limit is set only for Good Egg 4; each new galaxy with one needs its time in `missions.c`
- [ ] Not solved by the test bot, so never played to the end here: catching rabbits, the penguin race, opening cages, the ghost races
- [ ] The bot does not always land the last hit on Kamella
- [ ] The four bosses of domes 1 to 4, water, ball and bubble were tried by a bot that is put in place and steers by itself, so how hard and how pleasant they are
      nobody has judged. Not played in one go: the way to each boss, Rolling Green's meadow with the holes, and in Rolling Gizmo the first
      zigzag and the two blocks that move across the last road (they push the bot off). In both bubble levels the bubble was set down near
      the star; the way between, the mines and the stylus wind were not played
- [ ] The bosses of domes 1 to 4 were written from how the original plays, not measured against it: timing, speed and distances differ. They have
      no voices of their own and borrow sounds of other bosses; there are no scenes before and after a fight
- [ ] Megaleg: his way of walking is computed, the original's animations for it are not used; the searchlight, the guard wall and the lower
      cannons are missing. Drawing him whole takes most of what the DS can show, so frames below 60 fps happen while he fills the picture
- [ ] Bowser Jr.: in the back corner of the deck, by the cabin, the camera looks down steeply
- [ ] King Kaliente's second fight was played by a test build that keeps Mario on his plate and hits every coconut, up to the Grand Star. By hand nobody has
      tried it: how fast the plates sink, the flames and the arches move and how often he throws are estimates. Bowser Jr.'s ship that calls him,
      the sparks over the lava and the heat haze are missing. While he, five flames and the meteors are in view, single frames take longer than 1/60 s
- [ ] The last Bowser was played by a test build that puts Mario where each hit is possible, planet by planet, not in one go and not by hand. Two hits on
      each planet are this port's choice (`BOWSER_ROUND`), and so is the flight from planet to planet. The music of the other Bowser fights plays instead of
      the final battle's, and there are no scenes. The way to the stairs was not played. During the flights and in single other frames it drops below 60 fps
- [ ] Fireballs and Bowser's flames are the original's models only: the particles that the original adds around them (fire, smoke, sparks) are missing
- [ ] Good Egg's King Kaliente stands in an empty basin: his pool of lava (`OtaKingMagma`) is not in
- [ ] Koopas outside the airship (Bigmouth, Dreadnought, Dusty Dune, Sea Slide, Space Junk) have not been looked at

**Objects that are not in the engine, galaxies that are in**

- [ ] Several galaxies: lines of coins (`RailCoin`), fish (`FishGroupA` to `F`), treasure chests (`TreasureBox...`),
      water plants, Bloopers (`Gesso`), sea urchins (`Unizo`), gulls, blocks that break into coins or star bits (`SplashCoinBlock`, `SplashPieceBlock`)
- [ ] Good Egg: groups of star bits that follow Mario (`StarPieceFollowGroup`), shooting stars, propellers of the wreck, breaking ice layer, hints for the spin and the pointer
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

- [ ] Only Mario stands on moving platforms; enemies and the camera pass through them. At most 24 different platform shapes in a level
- [ ] Galaxies that reach the limit of 2048 polygons in places, so that far scenery drops out: Bubble Breeze, Robot Reactor, Galaxy Reactor
      (frames up to 26 ms), Ghostly, Toy Time. Odd looks not looked into: Bonefin partly black, large pale surfaces near stars, sparse Melty Molten
- [ ] Poles are stretched as a whole, so the brown foot of a tall one is too long
- [ ] The stalks of the sling pods are not drawn. Pull and shot of a pod were tested by setting its position, not with a stylus

- [ ] Areas for light, bloom, depth of field, blur, lens flares, mirrors, heat haze and echo are ignored in every galaxy
- [ ] Converted galaxies: small round planets are angular; animated scenery needs code or is left out; small separate
      parts can be left out by the reduction; music changes inside a level are ignored; one kind of gravity (cone) is missing
- [ ] Most a converted level can have: 29,000 triangles to stand on, 32,000 points close by, 1,535 points far away. Very large galaxies may have to be split
- [ ] Camera types replaced by a fixed direction: list in step 6
- [ ] Simple models: bushes, flowers and a few figures; Burrows' other three faces, Dino Piranha's tail and petals
- [ ] Below 60 fps at times: the turning drums of Beach Bowl 3 and 4 (single frames up to 23 ms), tower of Buoy Base, two rooms of Freezeflame 3, the crates by Deep Dark's ghost ship. In crowded views the farthest scenery drops out
- [ ] Deep Dark's marble planet: half of the glass shell is missing (as in the GBA version)

**Around the levels**

- [ ] Domes after the Terrace are a list on the lower screen; no story scenes, letters, library or credits yet
- [ ] Prankster comets come from 5 stars and move on by themselves with every star; star bits for the Comet Luma are paid in the pause menu
- [ ] No second player (Co-Star), no motion controls: spin is a button
- [ ] Four sound effects at once; nobody has listened to the boss music on the DS
- [ ] Without SD card access nothing is saved; the lower screen says so. Only the USA disc works, texts are in English
- [ ] Mario's movement was never compared side by side with the original or the GBA version

**Not tried on a real DS** (one flashcart tried in all): four sound effects, Rosalina and the bosses from the original models, the energy ball,
everything of step 5, Hurry-Scurry, Flipswitch, every converted galaxy, the bosses of domes 1 to 5, the last fight, water, ball and bubble

## What each missing galaxy still needs

Kinds of objects that the engine lacks and that are more than still scenery, by their names on the disc. The number is a better measure of the work than the one
in the big table, which counts scenery too. Shortest lists first makes the quickest progress.
*Star there early* lists the missions whose star should be brought out by a boss, a race or something to collect that is not in the engine;
until it is, the converter puts the star at its place from the start.
The fights of domes 1 to 4 bring their own cannons, shells and steps, so some of the names listed there (`TripodBoss...`) are only partly missing.
Kinds that the engine has already, but that `types` in `galaxies.json` does not map yet, are left out (`JetTurtle`, `MarioLauncher`, `AirBubble`, `Teresa...`, `WaterBazooka`, `Syati`).

| Galaxy | Kinds | Names |
|---|---|---|
| Gateway | 13 | BlueStarGuidanceCube, CelestrialSphere, ChildKuribo, DemoRabbit, HeavensDoorInsidePlanetPartsA, KoopaJrNormalShipA, MessageAreaCylinder, MorphItemNeoFoo, PullBackCylinder, PurpleCoinStarter, SpinGuidanceCube, Steam, TicoBaby |
| Loopdeeloop | 10 | FishGroupA, FishGroupB, FishGroupC, Flag, MessageAreaCylinder, OceanRing, OceanRingAndFlag, PenguinCoach, RaceRail, SeaGullGroup |
| Bowser Jr.'s Robot Reactor | 15 | DemoKoopaJrShip, MercatorCube, StarPieceFollowGroup, TripodBossBaseJointPosition, TripodBossBottomKillerCannon, TripodBossCore, TripodBossEyeLight, TripodBossEyeLightBloom, TripodBossGuardWall, TripodBossKillerGenerater, TripodBossKinokoOneUp, TripodBossStepPoint, TripodBossStepStartArea, TripodBossUnderKillerCannon, TripodBossUpperKillerCannon |
| Sweet Sweet | 1 | CircleStrawberry |
| Space Junk (star there early: 1 2 3 4 6) | 40 | BlueStarCupsulePlanet, BlueStarGuidanceCube, BossKameckMoveRail, ChildKameck, ChildKuribo, CoinBox, CollectTico, ExterminationCheckerKuribo, FireBallBeamKameck, FlagKoopaA, FlagKoopaB, IceLayerBreak, IcePlanetLight, JumpSpider, KameckShipLv1, KoopaShipA, KoopaShipB, KoopaShipC, KoopaShipManholeCover, PlaneCircularModeCube, PlanetRocket, ShootingStarArea, SpaceDustL, SpaceSeparatorA, SpaceStickA, SpaceStickB, SpiderAttachPoint, SpiderCoin, SpinGuidanceCube, SpinLeverSwitch, SplashPieceBlock, StarPieceCluster, StarPieceClusterBreak, StarPieceFlow, StarPieceFollowGroup, StrayTico, TombSpider, TreasureBoxCoin, TreasureBoxEmpty, TreasureBoxKinokoLifeUp |
| Rolling Green (star there early: 1) | 5 | FlagTamakoro, StarPieceMother, TamakoroJumpGuidanceCube, TamakoroMoveGuidanceCube, TamakoroTutorial |
| Battlerock (star there early: 1 3 4 6 7) | 22 | BattleShipElevator, BattleShipExplosionMetal, BattleShipExplosionRock, BegomanBaby, BegomanSpike, BombHeiLauncher, BombLauncher, BossBegoman, BreakableCageRotate, BreakableTrash, CrystalCageMoving, IronCannonLauncherPoint, MessageAreaCylinder, Mogu, PlaneCollisionCube, PlaneModeCube, ReverseGravityRoomPlanet, SearchBeamer, SpinGuidanceCube, SplashPieceBlock, StarPieceMother, TicoShop |
| Bowser's Star Reactor | 13 | FlagKoopaCastle, HeavySteeringCube, KoopaBattleMapStair, KoopaBattleMapStairBig, KoopaBattleMapStairTurn, KoopaPowerUpSwitch, KoopaShipA, KoopaShipB, KoopaShipC, KoopaSwitchKeeper, LavaSparksS, PlaneCollisionCube, PlaneModeCube |
| Sling Pod | 3 | IronCannonLauncherPoint, StarPieceFlow, StarPieceMother |
| Bubble Breeze | 6 | BigBubbleCameraBox, BigBubbleMoveLimitterPlane, BigFan, HipDropTimerSwitch, StarPieceMother, UFOKinokoLandingBlackSmoke |
| Ghostly (star there early: 1 2 3 4) | 37 | BasaBasa, BlueStarCupsulePlanet, BombTeresa, ClipAreaSphere, ClipFieldSwitch, DarknessRoomDoorA, EffectTeresa, FallOutFieldDraw, FlagRaceA, IceLayerBreak, IcicleRockLight, JumpSpider, Kabokuri, KeySwitch, MorphItemNeoTeresa, PhantomHolePlanet, PhantomTorch, PlanetRocket, Polta, RaceRail, ShootingStarArea, SpaceDustL, SpinLeverSwitch, SplashCoinBlock, StarPieceFlow, StarPieceMother, StringSpider, TeresaMansionDoorA, TeresaMansionDoorB, TeresaMansionEntranceDoor, TeresaRacePartsB, TeresaRacePartsBallA, TeresaRaceSpaceStickA, TeresaRaceSpaceStickB, TeresaRacer, TicoShop, TrampleStar |
| Bowser Jr.'s Airship Armada | 12 | ChildKameck, FireBallBeamKameck, FlagKoopaA, FlagKoopaB, IronCannonLauncherPoint, KoopaJrKillerShipA, KoopaJrSmallShipA, SearchBeamer, SpinLeverSwitch, SplashPieceBlock, StringSpider, TicoShop |
| Drip Drop (star there early: 1) | 14 | Balloonfish, ChildSkeletalFishBaby, ExterminationSkeletalFishBaby, FishGroupA, FishGroupB, FishGroupC, FishGroupD, OceanSphere, PenguinMaster, SubmarineVolcano, TreasureBoxCrackedEmpty, TreasureBoxCrackedKinokoLifeUp, TreasureBoxCrackedKinokoOneUp, Unizo |
| Dusty Dune (star there early: 6 7) | 36 | AreaMoveSphere, AudioEffectCylinder, BombBird, CollectTico, DesertLandDownSwitch, DesertLandUpSwitch, DesertMovingLand, DesertMovingLandSmall, DharmaSambo, ExtraWallCheckArea, EyeBeamer, Kanina, KaninaRed, Karon, MercatorCube, PhantomBonfire, PlaneCollisionCube, PlaneModeCube, SamboHead, SandBreezeL, SandBreezeS, SandCapsulePressGround, SandUpDownKGBaseEffect, SandUpDownTowerTopEffect, SandUpDownTriRock, SpinGuidanceCube, SplashPieceBlock, StrayTico, SunakazeKun, TreasureBoxBlueChip, TreasureBoxYellowChip, TwisterSan, TwisterSanSlim, UFOSandObstacleAEffect, UFOSandObstacleBEffect, UFOSandObstacleCEffect |
| Bowser's Dark Matter Plant | 13 | ClipAreaBottomBox, ClipFieldSwitch, DarkMatterCube, DarkMatterCylinder, FallOutFieldDraw, FlagKoopaCastle, Karon, KoopaBattleMapStairTurnAppear, KoopaPowerUpSwitch, LavaSparksS, PlaneCollisionCube, PlaneModeCube, ShootingStarArea |
| Honeyclimb | 2 | ExtraWallCheckArea, StarPieceMother |
| Bigmouth (star there early: 1) | 22 | CircleShell, FishGroupA, FishGroupC, FishGroupD, FishGroupE, FishGroupF, ForbidJumpCube, GoldenTurtle, Jellyfish, JellyfishElectric, Kanina, KaninaRed, OceanSphere, PenguinMaster, SkeletalFishBaby, TeresaWater, TreasureBoxGoldEmpty, WaterCube, WaterDropBottom, WaterDropTop, WaterPlant, WhirlPoolAccelerator |
| Gold Leaf (star there early: 1 3) | 23 | BigBubbleCameraCylinder, BigBubbleMoveLimitterCylinder, BirdLouseS, BumpAppearPlanet, CircleShell, DeadLeaves, DesertLandUpSwitch, FallRedLeaf, FallsCube, ForbidTriangleJumpCube, ForestWaterfallL, ForestWaterfallS, GhostPlayer, HipDropGuidanceCube, MagicBell, Poihana, Pompon2Plant, Pompon4Plant, PowerStarAppearPoint, RainCloud, SplashPieceBlock, StarPieceFollowGroup, TrickRabbitFreeRun |
| Sea Slide (star there early: 1 2 3) | 30 | CircleShell, CollectTico, DashRing, FireworksA, FishGroupA, FishGroupB, FishGroupC, FishGroupD, Flag, GhostPlayer, Kanina, KaninaRed, OceanRing, PenguinMaster, PenguinRacer, PenguinRacerLeader, RaceRail, RainCloud, SeaGullGroup, Snakehead, SnakeheadSmall, SpinGuidanceCube, StrayTico, StringSpider, SubmarineSteam, TreasureBoxEmpty, Unizo, WaterPlant, WaterRoad, WhirlPoolAccelerator |
| Toy Time (star there early: 1 2 3) | 26 | BasaBasa, ChoConveyorPlanetB, ChooChooTrain, CircleStrawberry, ClockworkHandle, CollectTico, ElectricBazooka, FireBallBeamKameck, FirePressure, IceMeramera, MechaKoopaPartsArmLeft, MechaKoopaPartsArmRight, MechaKoopaPartsCaterpillar, MechaKoopaPartsRollerA, MechanicKoopaMini, MiniMechaKoopaPartsFan, MorphItemNeoHopper, OnimasuPivot, PhantomBonfire, RingBeamer, SearchBeamer, SnowS, SplashPieceBlock, StarPieceFlow, StarPieceMother, StrayTico |
| Bowser Jr.'s Lava Reactor | 3 | DemoKoopaJrShip, HazeCube, LavaSparksS |
| Bonefin (star there early: 1) | 10 | BirdLouseL, BirdLouseS, ChildSkeletalFishBaby, ForbidTriangleJumpCube, OceanSphere, SkeletalFishBoss, SkeletalFishBossRail, SubmarineSteam, SubmarineVolcano, TreasureBoxKinokoOneUp |
| Sand Spiral | 6 | BasaBasa, EnvColorCube, FireBallBeamKameck, MorphItemNeoTeresa, SandBreezeS, SpaceDustL |
| Dreadnought (star there early: 3 4 6) | 32 | BeamGoRoundPlanet, BegomanLauncher, BegomanSpike, BegomanSpring, BegomanSpringHide, BombHei, BombHeiLauncher, BombLauncher, BossBegoman, BreakableTrash, EyeBeamer, ForbidWaterSearchCube, IronCannonLauncher, IronCannonLauncherPoint, MechanicKoopaMini, MercatorCube, Mogu, NutShipFleetBridge, OceanSphere, PlaneCollisionCube, PlaneModeCube, QuarterRollGravityRoomArrow, RingBeamer, SpaceShipStep, SplashPieceBlock, SpringJetWater, StarPieceFollowGroup, TicoShop, TreasureBoxCoin, TreasureBoxEmpty, TreasureBoxKinokoOneUp, UFONormalB |
| Matter Splatter | 7 | ClipAreaDropLaser, ClipAreaSphere, ClipFieldSwitch, FallOutFieldDraw, FireBallBeamKameck, MorphItemNeoHopper, PlaneModeCube |
| Melty Molten (star there early: 2 3 6) | 37 | AudioEffectCylinder, BloomSphere, CollectTico, DinoPackunVs2, FallingSmallRock, FlagTamakoro, ForbidTriangleJumpCube, HazeCube, LavaBreakBridge, LavaBreakColumn, LavaBreakRockA, LavaBreakRockB, LavaBreakRockC, LavaBreakRockD, LavaFallDownColumnA, LavaFallDownColumnB, LavaHomeVolcanoFallingRock, LavaHomeVolcanoFlow, LavaObstacleRockHomeA, LavaObstacleRockHomeB, LavaObstacleRockShell, LavaProminenceWithoutShadow, LavaSpaceStickA, LavaSpaceStickB, LavaSparksS, Meramera, MeteorStrikeEnvironment, PlaneCollisionCube, PlaneModeCube, PowerStarAppearPoint, QuakeEffectAreaCube, SmokeEffectColorAreaCube, StarPieceFlow, StarPieceFollowGroup, StrayTico, TamakoroTutorial, TicoShop |
| Boo's Boneyard (star there early: 1) | 10 | Banekiti, BigFanNoLeg, FlagRaceA, MorphItemNeoTeresa, PlaneModeCube, RaceRail, StarPieceFlow, TeresaRacePartsBallA, TeresaRaceSpaceStickA, TeresaRacer |
| Snow Cap (star there early: 1) | 9 | SnowBlockA, SnowCapsulePlanet, SnowFloor, SnowMan, SnowS, SnowplowSwitch, TreasureBoxEmpty, TrickRabbitFreeRunChild, TrickRabbitFreeRunCollect |
| Bowser's Galaxy Reactor | 20 | AssemblyBlockPartsIceB, AssemblyBlockPartsIceC, AssemblyBlockPartsIceD, AssemblyBlockPartsIceE, AssemblyBlockPartsTimerA, FlagKoopaCastle, HazeCube, Karon, KoopaPowerUpSwitch, KoopaRestarterVs3, KoopaSwitchKeeper, KoopaViewSwitchKeeper, LavaBreakRockD, LavaSparksS, MagnumKiller, OceanSphere, PlaneModeCube, SnowS, SpaceStickB, TwisterSanSlim |
| Rolling Gizmo (star there early: 1) | 4 | BombHeiLauncher, FlagTamakoro, StarPieceMother, TamakoroTutorial |
| Loopdeeswoop | 8 | FireworksA, FishGroupA, FishGroupB, FishGroupC, OceanRingAndFlag, PenguinCoach, RaceRail, SeaGullGroup |
| Bubble Blast | 3 | BigBubbleCameraBox, BigBubbleMoveLimitterPlane, StarPieceFollowGroup |
| Grand Finale | 11 | CirclePurpleCoinGroup, FlagPeachCastleA, FlagPeachCastleB, FlagPeachCastleC, KinopioAstro, PenguinCoach, PenguinMaster, PenguinRacer, PenguinRacerLeader, PhantomBonfire, PurpleRailCoin |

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
