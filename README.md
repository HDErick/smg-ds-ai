# SMG DS

> [!WARNING]
> **This project is not anywhere near finished.** Large parts of the game are missing or incomplete, and there are known bugs,
> including missions that cannot be played yet. **Please don't build it unless you know what you are doing**: the build is long,
> needs several toolchains, and can break from one change to the next. What works and what doesn't is in [ds/ROADMAP.md](ds/ROADMAP.md).

A native **Nintendo DS** port of [smg-gba](https://github.com/TobiasFriedly/smg-gba), the GBA version of Super Mario Galaxy.
It targets a **regular DS** (4 MB of memory), not only the DSi.

The game code is the one from smg-gba. This fork replaces its software renderer with the 3D hardware of the DS and adds:

- 256x192 picture, 2D hardware for skies, fades and the HUD
- more detailed Mario (also as Bee, Fire, Ice, Boo, Spring and Cosmic Mario), Rosalina, bosses, pipes, objects and enemies, and a longer draw distance
- the original's painted light and shadows on the levels, and rounder ground
- the glowing energy ball of the Comet Observatory
- the skies, fire and smoke of the original, and its see-through star ball and bubble
- the original's title screen and choice of a file, in 3D on both screens, with its music and sounds; six save files; and galaxies, domes and comets that open up as in the original
- the stylus as star pointer, and the menus of the game itself on the lower screen
- all 74 music tracks of the original, each where it belongs, and sound effects that last, follow what makes them and fade with distance

**This project contains only code. It contains no assets.** Every model, texture, sound and line of text is made on your computer
from your own copy of the game during the build. No ROM is offered here: please don't ask for one, and don't share the `.nds` you build,
because it contains data from the game.

The DS port was written with an AI assistant (Claude), hence the name.

## Status

- **Early and unfinished**: a work in progress, not a playable release.
- Every level that is in so far loads in **melonDS 1.1 in DS mode**, which does not mean that it can be finished. It also **runs on a real DS**
  from a flashcart (one tried so far). If the game stops, the lower screen shows where; a photo of that helps.
- Not every level and boss has been played through.
- Details, known problems and test options: [ds/ROADMAP.md](ds/ROADMAP.md)

## What you need

- YOUR OWN PERSONAL legal dump of **SMG (USA)** as an `.iso` file
- about 10 GB of free space: 4.7 GB for the dump, 3 GB for the build (half of it films), the rest for the tools
- [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the packages `gba-dev` and `nds-dev`
  (the DS version is built from the finished GBA version, so both are needed)
- `git`, `make`, `python3` and a C compiler for your own computer. No extra Python packages are needed

Tested with devkitARM gcc 16.1.0, libnds 2.0.2, calico 1.2.0 and Python 3 on Windows 11 (second way below).
Older devkitPro versions without calico don't work.

## 1. Install the tools

### Windows, with WSL

1. Open **Windows PowerShell** with **Run as administrator** and run:

       wsl --install -d Ubuntu

   Restart the PC if it asks for that, run the command again, and choose a user name and password.
2. Follow the Linux steps below in the Ubuntu window.

### Windows, without WSL

1. Install devkitPro with its [Windows installer](https://github.com/devkitPro/installer/releases/latest). Choose GBA and NDS development.
2. Open **MSYS2** from the devkitPro folder of the start menu (`C:\devkitPro\msys2\msys2_shell.bat`) and run:

       pacman -Syu
       pacman -S --needed gba-dev nds-dev gcc make python git

   If the window asks to be closed after the first command, open it again and repeat both.
3. Do everything below in this MSYS2 window. Drive `F:` is `/f` there.

### Linux (Ubuntu or Debian)

    sudo apt update
    sudo apt install -y build-essential python3 curl wget git
    curl -fsSLO -A "dkp apt" https://apt.devkitpro.org/install-devkitpro-pacman
    chmod +x install-devkitpro-pacman
    sudo ./install-devkitpro-pacman
    sudo dkp-pacman -S gba-dev nds-dev

Then open a new terminal.

### macOS

    xcode-select --install

Install `devkitpro-pacman-installer.pkg` from https://github.com/devkitPro/pacman/releases/latest, then:

    sudo dkp-pacman -S gba-dev nds-dev

The Linux, WSL and macOS ways use the same scripts, but the DS build has not been tried there yet.

## 2. Build for the DS

1. Get the code:

       git clone https://github.com/HDErick/smg-ds-ai.git
       cd smg-ds-ai

2. Put your dump into this folder and name it `baserom_us.iso`.
   Windows Explorer hides file extensions: name it just `baserom_us` there.
   If the dump is somewhere else, add `ISO=/path/to/your.iso` to the next command instead.
3. Build:

       make ds

   With `make -j4 ds` some steps run at the same time.

The result is **`ds/smg-ds.nds`** (about 173 MB). The first build takes the better part of an hour: it downloads the disc tool `nodtool`,
unpacks and checks your disc, builds the GBA version, and converts everything for the DS. Later builds only repeat what changed.
`FILMS=none make ds` leaves out the films of the ending and the credits, which saves 6 MB.

To try any level at once, build `smg-ds-test.nds`, in `ds/`: `OUT=smg-ds-test DEFS=-DTEST_MENU bash build.sh`. Everything is open in
it and START opens a test menu: Choose level, then a mission (LEFT and RIGHT turn the pages); Jump to planet / point; Power-ups;
Test options such as no damage; Play as Mario or Luigi. It has a save file of its own.

**Compare models** in that menu shows each enemy, character and object in up to four versions: the GBA version's figure, the same rounded off, the original's
converted automatically, and that with more detail. LEFT and RIGHT change the version, UP and DOWN the figure, A chooses (again: takes it back), L and R change
the animation, SELECT shows them side by side, START lists your choices, the stylus turns the figure. The choices go into `figures.json` on the SD card; put that
file into `ds/` and build again, and the game uses them.

`make` alone builds the GBA version (`build/galaxy.gba`); see [README-GBA.md](README-GBA.md). `make clean` removes everything that was built.

## 3. Play

Open `ds/smg-ds.nds` in [melonDS](https://melonds.kuribo64.net) in **DS** mode, or copy it to a flashcart (works on the one tried so far).

Saving needs an SD card: on a flashcart it is there, in melonDS turn on **Config > Emu settings > DLDI > Enable DLDI**.
Without one the game runs, but the lower screen says that nothing is saved.

| Control | Action |
|---|---|
| D-pad | Move |
| A | Jump, talk |
| B | Spin |
| R | Crouch |
| L + D-pad | Camera |
| Stylus | Star pointer: touch star bits to collect them; hold it on a Pull Star to fly there (nothing is picked by itself) |
| Stylus + L | Shoot star bits |
| START | Menu; in films and credits: skip |

## When something goes wrong

- **`... is missing: install devkitPro's nds-dev packages`**: repeat the devkitPro step, then open a new terminal.
  If devkitPro is not in `/opt/devkitpro`, add `DEVKITPRO=/your/folder` to the `make` command.
- **`arm-none-eabi-gcc: No such file or directory`**: the same.
- **`curl: (22) The requested URL returned error: 403`**: copy the `curl` command exactly, including `-A "dkp apt"`.
- **The disc check fails**: only the USA version works, as a plain `.iso`.
- More help for WSL and the GBA part: [README-GBA.md](README-GBA.md)

## How the DS version is put together

- `src/`, `tools/`, `asset_construction/`: the GBA version, unchanged except for a fix in `tools/asset_compiler/main.c` and room for more kinds of objects in `tools/asset_compiler/stage_extras.c`
- `ds/build.sh`: copies `src/`, lays `ds/source/game/` over it, applies the small edits in `ds/tools/patch_game.py`, compiles and packs the `.nds`
- `ds/source/ds/`: the DS side: 3D and 2D drawing, sound, saving, and cartridge data loaded on demand
- `ds/tools/convert.py`: levels to DS display lists and textures
- `ds/tools/pictures.c`, `ds/tools/room.py`: share the texture memory among the pictures of a level, and check that every level fits together with its characters
- `ds/tools/light.py`, `ds/tools/light.c`: the light and shadows painted on the original levels, carried over to the DS ones
- `ds/tools/hires.py`, `ds/tools/objects.py`: the more detailed characters, objects and enemies, from your disc

- `ds/tools/galaxy.py`, `ds/tools/reduce.c`, `ds/tools/tables.py`: galaxies that the GBA version does not have, from your disc, with their polygons reduced automatically
- `ds/galaxies.json`: the list of those galaxies
- `ds/tools/entrances.py`: puts the original dome entrances into the Observatory, instead of the GBA version's hand-made ones
- `ds/tools/music.py`, `ds/tools/music_areas.py`: the music, and where in a level it changes
- `ds/tools/sounds.py`, `ds/sounds.json`: sound effects by the original's names
- `ds/tools/skies.py`, `ds/tools/fires.py`, `ds/tools/cards.py`: skies, fire and smoke, and flat pictures that always face the camera
- `ds/tools/menu.py`, `ds/tools/menu_sounds.py`, `ds/source/ds/menu.c`: title and choice of a file
- `ds/tools/films.py`, `ds/tools/film.c`, `ds/source/ds/film.c`: the films of the ending and the credits, made very small, and their player

### Adding a galaxy

1. See what the engine is missing for it. `DISC` is a folder with the unpacked files of your disc:

       cd ds
       python3 tools/galaxy.py .. --report IceVolcanoGalaxy $DISC

2. Add it under `levels` in `ds/galaxies.json`: `galaxy` (its name on the disc), `music`, `sky`, and the number of triangles
   `near` and `far` (up to about 12000 and 1500). New kinds of objects need code in `ds/source/game/actors/objects/`.
3. Build with `DISC=$DISC bash build.sh`. Each level's `.txt` in `ds/build/galaxies/` says how many triangles are left and how far they are off.
4. Add the lines of `python3 tools/galaxy.py .. --sources $DISC` to `asset_construction/ds/sources.txt`. From then on `make ds` does it without `DISC`.

## Credits

- [TobiasFriedly](https://github.com/TobiasFriedly/smg-gba): smg-gba, the game this port is built on
- [Joshua Barretto](https://github.com/zesterer): the engine smg-gba started from
- [Petari](https://github.com/SMGCommunity/Petari): the Super Mario Galaxy decompilation
- [devkitPro](https://devkitpro.org): compiler, libnds and calico

This is a fan project. It is not made, supported or approved by Nintendo.
