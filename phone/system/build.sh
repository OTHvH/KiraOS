#!/bin/sh
# Builds SYSTEM.BIN: our menu system for the phone's free memory.
set -e
cd "$(dirname "$0")"
P=arm-none-eabi; O=${O:-$PWD/../../out/system}; mkdir -p "$O"
F="-fno-schedule-insns2 -fno-tree-loop-im -Os -Wall -Wextra -ffreestanding -fshort-wchar -march=armv5te -mthumb -mthumb-interwork -ffunction-sections -fno-strict-aliasing
-fno-tree-switch-conversion -fira-region=one -fno-move-loop-invariants -fno-split-wide-types -fno-tree-dominator-opts -fno-inline-small-functions -fno-ipa-sra -fno-jump-tables -fno-tree-vrp -fno-tree-sink"
$P-gcc -c low.s -o $O/low.o
$P-gcc $F -I.. -c system.c -o $O/system.o
$P-gcc -nostdlib -nostartfiles -Wl,--gc-sections,-T,system.ld $O/system.o $O/low.o -lgcc -o $O/system.elf
$P-objcopy -O binary $O/system.elf $O/SYSTEM.BIN
$P-size $O/system.elf; $P-nm $O/system.elf > $O/syms; grep "__size\|__end" $O/syms
