#!/bin/sh
# Makes ROAD.BIN: 'ROAD', bytes of code, bytes of memory with its variables, then the code (Thumb, starts at its first byte)
set -e
cd "$(dirname "$0")"; O=${O:-$PWD/../../../out/internet}/road; mkdir -p $O; P=arm-none-eabi
F="-Os -Wall -Wextra -Wno-parentheses -fPIE -ffreestanding -march=armv5te -mthumb -mthumb-interwork -ffunction-sections -fno-strict-aliasing -fno-jump-tables"
$P-gcc $F -c pipe.c -o $O/pipe.o; $P-gcc -nostdlib -nostartfiles -Wl,-T,pipe.ld -Wl,-z,notext $O/pipe.o -lgcc -o $O/pipe.elf
$P-objcopy -O binary $O/pipe.elf $O/pipe.bin
python3 - $O <<'Q'
import sys,subprocess,struct
o=sys.argv[1]; b=bytearray(open(o+'/pipe.bin','rb').read()); s={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['arm-none-eabi-nm',o+'/pipe.elf'],text=True).splitlines()}
b+=b'\0'*(-len(b)%4); struct.pack_into('<HH',b,4,s['tick']|1,s['event']|1)
open(o+'/pipe_code.h','w').write('enum { PIPE_SIZE = %d };\nstatic const uint8_t pipe_code[] = { %s };\n'%(len(b),','.join(map(str,b))))
print('pipe',len(b))
Q
$P-gcc $F -I$O -I../.. -c road.c -o $O/road.o; $P-gcc $F -c net.c -o $O/net.o
$P-gcc -nostdlib -nostartfiles -Wl,-T,road.ld -Wl,-z,notext $O/road.o $O/net.o -lgcc -o $O/road.elf
$P-readelf -r $O/pipe.elf $O/road.elf | grep R_ARM && exit 1
$P-objcopy -O binary -j .text $O/road.elf $O/road.raw
python3 - $O 0x$($P-nm $O/road.elf | awk '$3=="__memory"{print $1}') <<'Q'
import sys,struct
o=sys.argv[1]; b=open(o+'/road.raw','rb').read(); b+=b'\0'*(-len(b)%4); m=int(sys.argv[2],16)
open(o+'/../ROAD.BIN','wb').write(b'ROAD'+struct.pack('<II',len(b),m)+b); print('ROAD.BIN',len(b)+12,'memory',m)
Q
