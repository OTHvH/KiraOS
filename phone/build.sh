#!/bin/sh
# Builds the apps for the card into $CARD (the folder APPS). Needs
# arm-none-eabi-gcc and Python with Pillow. The system itself: system/build.sh
set -e
cd "$(dirname "$0")"
O=$(mktemp -d)
CARD=$(realpath -m "${CARD:-../card/APPS}")
mkdir -p "$CARD"
P=arm-none-eabi
FLAGS="-Os -Wall -Wextra -fPIE -ffreestanding -march=armv5te -mthumb -ffunction-sections -fno-strict-aliasing"
# what stays in memory to help the music player: a part of HOME.APP
sed 's/__memory <= 0x5000/__memory <= 2048/; s/ENTRY(app)/ENTRY(comes)/; s/{ \*(.text.app)/{ LONG(0x4D4F4F52) *(.text.app)/' app.ld > "$O/music.ld"
$P-gcc $FLAGS -c apps/music.c -o "$O/music.o"
$P-gcc -nostdlib -nostartfiles -Wl,-T,"$O/music.ld" -Wl,-z,notext "$O/music.o" -lgcc -o "$O/music.elf"
$P-objcopy -O binary "$O/music.elf" "$O/music.bin"
[ -z "$SYMS" ] || $P-nm "$O/music.elf" > "$SYMS.music"
python3 -c "
import struct, sys
d = open(sys.argv[1], 'rb').read()
print('static const uint32_t music_part[] = {', ', '.join('0x%X' % n for n in struct.unpack('<%dI' % (len(d) // 4), d)), '};')" "$O/music.bin" > "$O/music_part.h"
# file, name on the card, name in the file, slot
while read -r src file name slot more; do
	[ $src = notes ] && F="$FLAGS -fno-tree-loop-optimize -fno-move-loop-invariants" || F=$FLAGS  # only so does it fit
	$P-gcc $F -I"$O" -I. -c "apps/$src.c" -o "$O/$src.o"
	$P-gcc -nostdlib -nostartfiles $more -Wl,-T,app.ld -Wl,-z,notext "$O/$src.o" -lgcc -o "$O/$src.elf"
	$P-objcopy -O binary "$O/$src.elf" "$O/$src.bin"
	memory=0x$($P-nm "$O/$src.elf" | awk '$3 == "__memory" { print $1 }')
	[ -z "$SYMS" ] || $P-nm "$O/$src.elf" > "$SYMS.$src"
	python3 make_app.py "$O/$src.bin" "$memory" "icons/$file.png" "$name" "$slot" "$CARD/$file.APP"
done <<LIST
home HOME HOME 15
snake SNAKE SNAKE 0
bricks BRICKS BRICKS 1
g2048 2048 2048 2
calc CALC CALC 3
photos PHOTOS PHOTOS 4
mines MINES MINES 6
timer TIMER TIMER 9
calendar CALENDAR CALENDAR 10
convert CONVERT CONVERT 11
paint PAINT PAINT 12
settings SETTINGS SETTINGS 14
folders FOLDERS FOLDERS 13
pin PIN PIN 5
battery BATTERY BATTERY 8
notes NOTES NOTES 7 -Wl,--gc-sections
books BOOKS BOOKS 0 -Wl,--gc-sections
manga MANGA MANGA 0 -Wl,--gc-sections
manhwa MANHWA MANHWA 0 -Wl,--gc-sections
pip_app PIP PIP 5 -Wl,--gc-sections
LIST
# the Enhance key of Photos: code that photos.c loads into the phone's own memory
sed 's/__memory <= 0x5000/__memory <= 0x8000/' app.ld > "$O/enhance.ld"
$P-gcc $FLAGS -c apps/enhance.c -o "$O/enhance.o"
$P-gcc -nostdlib -nostartfiles -Wl,-T,"$O/enhance.ld" -Wl,-z,notext "$O/enhance.o" -lgcc -o "$O/enhance.elf"
$P-objcopy -O binary "$O/enhance.elf" "$O/enhance.bin"
[ -z "$SYMS" ] || $P-nm "$O/enhance.elf" > "$SYMS.enhance"
mkdir -p "$CARD/PHOTOS"
python3 make_part.py "$O/enhance.bin" 0x$($P-nm "$O/enhance.elf" | awk '$3 == "__memory" { print $1 }') "$CARD/PHOTOS/ENHANCE.BIN"

# the Game Boy player: a small app, and the engine that it loads into borrowed memory
G="-Wall -Wextra -fPIE -ffreestanding -march=armv5te -mthumb-interwork -ffunction-sections -fno-strict-aliasing -I. -Igameboy -Igameboy/shim"
$P-gcc $G -Os -mthumb -c gameboy/gameboy.c -o "$O/gb.o"
$P-gcc -nostdlib -nostartfiles -Wl,--gc-sections,-T,app.ld -Wl,-z,notext "$O/gb.o" -lgcc -o "$O/gb.elf"
$P-objcopy -O binary "$O/gb.elf" "$O/gb.bin"
python3 make_app.py "$O/gb.bin" 0x$($P-nm "$O/gb.elf" | awk '$3 == "__memory" { print $1 }') icons/GAMEBOY.png GAMEBOY 8 "$CARD/GAMEBOY.APP"
$P-gcc $G -O2 -marm -c gameboy/engine.c -o "$O/engine.o"
$P-gcc $G -O2 -marm -fno-tree-loop-distribute-patterns -c gameboy/small.c -o "$O/small.o"
$P-gcc -marm -nostdlib -nostartfiles -Wl,--gc-sections,-T,gameboy/engine.ld -Wl,-z,notext "$O/engine.o" "$O/small.o" -lgcc -o "$O/engine.elf"
$P-objcopy -O binary "$O/engine.elf" "$O/engine.bin"
mkdir -p "$CARD/GAMEBOY"
python3 gameboy/make_engine.py "$O/engine.bin" 0x$($P-nm "$O/engine.elf" | awk '$3 == "__memory" { print $1 }') "$CARD/GAMEBOY/ENGINE.BIN"
rm -r "$O"
ls -l "$CARD"/*.APP
