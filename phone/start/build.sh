#!/bin/sh
# start.bin: the phone's own software with our system (SYSTEM.BIN), started from the computer
set -e
cd "$(dirname "$0")"
OUT=${OUT:-$PWD/../../out/system}
P=arm-none-eabi
python3 pack.py "$OUT/SYSTEM.BIN" "$OUT/SYSTEM.LZ"
echo ".section .module,\"a\"
.incbin \"$OUT/SYSTEM.LZ\"" | $P-as -o "$OUT/module.o" -
$P-gcc -Os -Wall -Wextra -mthumb -mthumb-interwork -march=armv5te -ffreestanding -fno-tree-loop-distribute-patterns -c start.c -o "$OUT/start_c.o"
$P-gcc -march=armv5te -c start.s -o "$OUT/start_s.o"
$P-gcc -nostdlib -nostartfiles -Wl,-T,start.ld "$OUT/start_s.o" "$OUT/start_c.o" "$OUT/module.o" -lgcc -o "$OUT/start.elf"
$P-objcopy -O binary "$OUT/start.elf" "$OUT/START.BIN"
ls -l "$OUT/START.BIN"
$P-nm "$OUT/start.elf" | grep -i " end\| _start\|module_end"
