#!/bin/sh
# Builds payload.bin and the apps for the card. Needs arm-none-eabi-gcc and
# Python with Pillow.
set -e
cd "$(dirname "$0")"
O=$(mktemp -d)
P=arm-none-eabi
FLAGS="-Os -Wall -Wextra -fPIE -ffreestanding -march=armv5te -mthumb -ffunction-sections -fno-strict-aliasing"
$P-gcc -c start.s -o "$O/start.o"
$P-gcc $FLAGS -c payload.c -o "$O/payload.o"
$P-gcc -nostdlib -nostartfiles -Wl,--gc-sections -Wl,-T,link.ld -Wl,-z,notext "$O/start.o" "$O/payload.o" -lgcc -o "$O/payload.elf"
$P-objcopy -O binary "$O/payload.elf" ../payload.bin
$P-size "$O/payload.elf"
[ -z "$SYMS" ] || $P-nm "$O/payload.elf" > "$SYMS"
mkdir -p ../card/APPS/PHOTOS
python3 make_icons.py "$O"
cp "$O"/*.BMP ../card/APPS/PHOTOS/

# file, name on the card, name in the menu, slot
while read -r src file name slot; do
	$P-gcc $FLAGS -c "apps/$src.c" -o "$O/$src.o"
	$P-gcc -nostdlib -nostartfiles -Wl,-T,app.ld -Wl,-z,notext "$O/$src.o" -lgcc -o "$O/$src.elf"
	$P-objcopy -O binary "$O/$src.elf" "$O/$src.bin"
	memory=0x$($P-nm "$O/$src.elf" | awk '$3 == "__memory" { print $1 }')
	[ -z "$SYMS" ] || $P-nm "$O/$src.elf" > "$SYMS.$src"
	python3 make_app.py "$O/$src.bin" "$memory" "$O/$src.png" "$name" "$slot" "../card/APPS/$file.APP"
done <<LIST
snake SNAKE SNAKE 0
bricks BRICKS BRICKS 1
g2048 2048 2048 2
calc CALC CALC 3
photos PHOTOS PHOTOS 4
LIST
rm -r "$O"
