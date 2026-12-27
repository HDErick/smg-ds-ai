#!/usr/bin/env bash
# Builds ds/smg-ds.nds from a finished GBA build (build/galaxy.gba). Use "make ds" in the project folder to do both.
# The game is ../src with the files in source/game laid over it.
# Options (environment): OUT=name of the .nds, DEFS="-DPROFILE -DFIRST_STAGE=2 ..."
set -e -o pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}; D=$DEVKITPRO; B=$D/devkitARM/bin/arm-none-eabi-
for f in $D/calico/share/ds9.specs $D/libnds/include/nds.h $D/tools/bin/ndstool; do
    [ -e $f ] || { echo "$f is missing: install devkitPro's nds-dev packages"; exit 1; }
done
[ -f ../build/galaxy.gba ] || { echo "build/galaxy.gba is missing: run \"make ds\" in the project folder"; exit 1; }
finish(){ for j in $(jobs -p); do wait $j; done; }     # stops the build if one of them failed
GBA=../build; OUT=${OUT:-smg-ds}; O=build/$OUT; mkdir -p build nitrofs/stages $O; rm -f $OUT.nds
[ build/light -nt tools/light.c ] || ${HOSTCC:-cc} -std=c11 -O2 -o build/light tools/light.c -lm
L=nitrofs/stages/goodegg.bin; [ -f build/symbols.txt ] || rm -f $L
if [ ! -f $L ] || [ $GBA/galaxy.gba -nt $L ] || [ tools/convert.py -nt $L ] || [ tools/light.py -nt $L ] || [ build/light -nt $L ]; then
    ${B}nm $GBA/game.elf > build/symbols.txt
    for s in observatory honeyhive goodegg honeyhive_tower beachbowl freezeflame buoybase deepdark gustygarden astrodome; do
        python3 -B tools/convert.py $GBA/galaxy.gba build/symbols.txt nitrofs/stages build/light $s & done; finish
fi
# the levels that only the DS version has (galaxies.json; to try others: GALAXIES=other list, G=other folder below build)
export G=${G:-build/galaxies}; LIST=${GALAXIES:-galaxies.json}; LEVELS=$(python3 -B tools/galaxy.py .. --names)
[ build/reduce -nt tools/reduce.c ] || ${HOSTCC:-cc} -std=c11 -O2 -o build/reduce tools/reduce.c -lm
newer(){ [ -f $1 ] || return 0; local t=$1; shift; for f; do [ $f -nt $t ] && return 0; done; return 1; }
JOBS=${JOBS:-$(( ($(nproc) + 1) / 2 ))}      # levels at once: the large ones take 2 GB each while they are read
for s in $LEVELS --figures; do
    while [ $(jobs -rp | wc -l) -ge $JOBS ]; do sleep 0.2; done
    if newer $G/$s.done $LIST tools/galaxy.py tools/light.py build/reduce $GBA/galaxy.gba; then
        rm -f $G/$s.done
        (python3 -B tools/galaxy.py .. $G $s $DISC > $G/$s.txt; [ $s = --figures ] || python3 -B tools/convert.py $GBA/galaxy.gba build/symbols.txt nitrofs/stages build/light $s; touch $G/$s.done) &
    fi; done; wait
for s in $LEVELS --figures; do [ -f $G/$s.done ] || { echo "$s could not be converted:"; tail -3 $G/$s.txt; exit 1; }; done
newer $G/gen/galaxies.s $LIST tools/tables.py tools/shapes.py tools/bosses.py $G/*.done && python3 -B tools/tables.py .. $G build/symbols.txt $DISC && touch $G/gen/galaxies.s
newer $G/gen/comets_gen.h tools/comets.py $GBA/galaxy.gba && python3 -B tools/comets.py .. $G $DISC
mkdir -p nitrofs/models; POSES=$GBA/constructed/.done     # the figures and their animations
for g in "mario mariobee ghostmario pipe core" "rosetta dinopackun otaking otakinglv2" "stinkbugparent bossstinkbug icemerameraking" "dodoryu bosskameck" "bowser" "bowserjr"; do
    for m in $g; do [ nitrofs/models/$m.bin -nt tools/hires.py ] && [ nitrofs/models/$m.bin -nt $POSES ] || python3 -B tools/hires.py .. nitrofs/models $m & done; finish
done
[ nitrofs/title.s -nt tools/title.py ] && [ nitrofs/title.s -nt $POSES ] || python3 -B tools/title.py .. nitrofs
[ nitrofs/objects.s -nt tools/objects.py ] && [ nitrofs/objects.s -nt $POSES ] || python3 -B tools/objects.py .. nitrofs $GBA/galaxy.gba build/symbols.txt
ARCH="-march=armv5te -mtune=arm946e-s -mthumb"; FLAGS="$ARCH -O2 -std=gnu11 -ffunction-sections -fdata-sections -fno-common $DEFS"
if [ ! -f build/assets.o ] || [ tools/split_assets.py -nt build/assets.o ] || [ $GBA/assets/assets.s -nt build/assets.o ]; then
    python3 -B tools/split_assets.py $GBA/assets/assets.s build/assets_ds.s
    ${B}gcc $ARCH -c build/assets_ds.s -o build/assets.o -Wa,-I$GBA/assets
fi
rm -rf $O/src; cp -r ../src $O/src; cp -r source/game/. $O/src/
sed '/^int main(void){/,$d' $O/src/game/game.c > $O/game.c; mv $O/game.c $O/src/game/game.c     # the GBA main loop: ds_loop.c replaces it
python3 -B tools/patch_game.py $O/src
echo '#include "ds_loop.c"' >> $O/src/main.c
INC="-I$G/gen -I$G/gen/ui -I$O/src -Isource -I$GBA/assets -I$GBA/constructed/src"
for d in actors game graphics player ui world; do INC="$INC -I$GBA/constructed/src/$d -I$O/src/$d"; done
# ARM code: as small as Thumb at -Os, faster on 64-bit products, and what tools/keep_base.py expects
(${B}gcc $FLAGS -marm -Os -ffixed-r9 -fno-jump-tables -fwrapv -ffp-contract=off -fno-strict-aliasing -w $INC -S $O/src/main.c -o $O/game.s
 python3 -B tools/keep_base.py $O/game.s $O/game_kept.s $O/game.o ${B}gcc $ARCH -marm) &
for f in rom render screen sound save system; do ${B}gcc $FLAGS -Wall -I../src -I$G/gen -D__NDS__ -DARM9 -I$D/libnds/include -I$D/calico/include -c source/ds/$f.c -o $O/$f.o & done
finish
for f in objects title; do ${B}gcc $ARCH -c nitrofs/$f.s -o $O/$f.o -Wa,-Initrofs; done
${B}gcc $ARCH -c $G/gen/galaxies.s -o $O/galaxies.o -Wa,-Ibuild
for f in abort fifo; do ${B}gcc $ARCH -c source/ds/$f.s -o $O/$f.o; done; ${B}gcc $ARCH -c ../src/math/fastmath.s -o $O/fastmath.o
# tables of 4 KB and more go to the cartridge window, except those read for every object every frame
${B}objdump -h $O/game.o | awk '$2 ~ /^\.rodata\./ && $2 !~ /\.(actor_kinds|str1.*)$/ && length($3) == 8 && $3 >= "00001000" {print "*(" $2 ")"}' > $O/window_tables.ld
${B}gcc $ARCH -specs=$D/calico/share/ds9.specs -T source/ds/smg.ld -L$O -L$D/calico/lib -L$D/libnds/lib -Wl,--gc-sections -Wl,--wrap=memcpy,--wrap=blkDevReadSectors,--wrap=blkDevWriteSectors -Wl,-Map,$O/map.txt \
    $O/{game,rom,render,screen,sound,save,system,abort,fifo,fastmath,objects,title}.o build/assets.o $O/galaxies.o -lfilesystem -lfat -lnds9 -lcalico_ds9 -lm -o $O/game.elf
[ $(${B}size -A $O/game.elf | awk '$1==".main"{print $2}') -lt 1300000 ] || { echo "tables ended up in RAM"; exit 1; }
mkdir -p $O/fs/stages $O/fs/models; ${B}objcopy -O binary -j .window $O/game.elf $O/fs/rom.bin; cp nitrofs/stages/*.bin $O/fs/stages/; cp nitrofs/models/*.bin $O/fs/models/
$D/tools/bin/ndstool -c $OUT.nds -9 $O/game.elf -7 $D/calico/bin/ds7_maine.elf -b icon.bmp "SMG DS;work in progress;" -d $O/fs | tail -1
${B}size -A $O/game.elf | awk '$2>999{print $1,$2}' | grep -v debug | tr '\n' ' '; ls -la $OUT.nds
