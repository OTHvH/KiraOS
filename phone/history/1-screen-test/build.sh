#!/bin/sh
# Builds payload.bin (needs arm-none-eabi-gcc).
set -e
cd "$(dirname "$0")"
O=$(mktemp -d)
arm-none-eabi-gcc -c start.s -o "$O/start.o"
arm-none-eabi-gcc -Os -Wall -Wextra -fPIE -ffreestanding -march=armv5te -mthumb -fno-strict-aliasing -c payload.c -o "$O/payload.o"
arm-none-eabi-gcc -nostdlib -nostartfiles -Wl,-T,link.ld -Wl,-z,notext "$O/start.o" "$O/payload.o" -lgcc -o "$O/payload.elf"
arm-none-eabi-objcopy -O binary "$O/payload.elf" "${1:-../payload.bin}"
arm-none-eabi-size "$O/payload.elf"
rm -r "$O"
