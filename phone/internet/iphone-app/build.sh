#!/bin/sh
# Builds IPHONE.APP. Needs arm-none-eabi-gcc and Python with Pillow.
set -e
cd "$(dirname "$0")/app"; O=${O:-$PWD/../../../../out/internet/iphone}; mkdir -p $O; P=arm-none-eabi
F="-Os -Wall -Wextra -Wno-parentheses -fPIE -ffreestanding -march=armv5te -mthumb -mthumb-interwork -ffunction-sections -fno-strict-aliasing -fno-jump-tables"
$P-gcc $F -c pipe.c -o $O/pipe.o; $P-gcc -nostdlib -nostartfiles -Wl,-T,pipe.ld -Wl,-z,notext $O/pipe.o -lgcc -o $O/pipe.elf
$P-objcopy -O binary $O/pipe.elf $O/pipe.bin
python3 - $O <<'P'
import sys,subprocess,struct
o=sys.argv[1]; b=bytearray(open(o+'/pipe.bin','rb').read()); s={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['arm-none-eabi-nm',o+'/pipe.elf'],text=True).splitlines()}
b+=b'\0'*(-len(b)%4); struct.pack_into('<HH',b,4,s['tick']|1,s['event']|1)
open(o+'/pipe_code.h','w').write('enum { PIPE_SIZE = %d };\nstatic const uint8_t pipe_code[] = { %s };\n'%(len(b),','.join(map(str,b))))
print('pipe',len(b))
P
$P-gcc $F -I$O -I../../.. -c iphone.c -o $O/iphone.o; $P-gcc $F -c net.c -o $O/net.o
$P-gcc -nostdlib -nostartfiles -Wl,-T,../../../app.ld -Wl,-z,notext $O/iphone.o $O/net.o -lgcc -o $O/iphone.elf
$P-objcopy -O binary $O/iphone.elf $O/iphone.bin; $P-readelf -r $O/pipe.elf $O/iphone.elf | grep -c R_ARM || true
M=0x$($P-nm $O/iphone.elf | awk '$3=="__memory"{print $1}'); echo memory $M; ls -l $O/iphone.bin
[ -f ../IPHONE.png ] && python3 ../../../make_app.py $O/iphone.bin $M ../IPHONE.png IPHONE 25 ${CARD:-$PWD/../../../../card/APPS}/IPHONE.APP || true
