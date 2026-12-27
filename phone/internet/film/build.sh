#!/bin/sh
# Makes FILM.BIN: 'FILM', bytes of code, bytes of work, then the code (starts at its first byte, ARM code)
set -e
cd "$(dirname "$0")"; O=${O:-$PWD/../../../out/internet}; mkdir -p "$O"; P=arm-none-eabi
$P-gcc -O2 -marm -march=armv5te -fPIC -fvisibility=hidden -mno-single-pic-base -ffreestanding -fwrapv -fno-jump-tables -fno-tree-loop-distribute-patterns -Wall -Wextra -Wno-parentheses -c film.c -o $O/film.o
$P-gcc -nostdlib -nostartfiles -Wl,-T,film.ld $O/film.o -lgcc -o $O/film.elf
$P-objcopy -O binary -j .text $O/film.elf $O/film.raw; $P-nm $O/film.elf; $P-size $O/film.elf; $P-readelf -r $O/film.elf | grep R_ARM && exit 1
python3 -c "
import struct,sys
b=open('$O/film.raw','rb').read(); b+=b'\0'*(-len(b)%4); open('$O/FILM.BIN','wb').write(b'FILM'+struct.pack('<II',len(b),256+256+384+768)+b); print('FILM.BIN',len(b)+12)"
