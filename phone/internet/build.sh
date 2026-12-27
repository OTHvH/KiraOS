#!/bin/sh
# Builds WEB.APP. Needs arm-none-eabi-gcc and Python with Pillow.
set -e
cd "$(dirname "$0")/app"; O=${O:-$PWD/../../../out/internet}; mkdir -p "$O"; CARD=${CARD:-$PWD/../../../card/APPS}; P=arm-none-eabi
F="-Os -Wall -Wextra -Wno-parentheses -fPIE -ffreestanding -march=armv5te -mthumb -ffunction-sections -fno-strict-aliasing -mthumb-interwork -fno-jump-tables"
$P-gcc $F -fno-inline-small-functions -c link.c -o $O/link.o; $P-gcc -nostdlib -nostartfiles -Wl,-T,link.ld -Wl,-z,notext $O/link.o -lgcc -o $O/link.elf
$P-objcopy -O binary $O/link.elf $O/link.bin
python3 - $O <<'P'
import sys,subprocess
o=sys.argv[1]; b=open(o+'/link.bin','rb').read(); s={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['arm-none-eabi-nm',o+'/link.elf'],text=True).splitlines()}
b+=b'\0'*(-len(b)%4)
open(o+'/link_code.h','w').write('enum { LINK_SIZE = %d, LINK_ENTRY = %d, LINK_TICK = %d, LINK_TAKEN = %d };\nstatic const uint8_t link_code[] = { %s };\n'%(len(b),s['event'],s['tick'],s['taken'],','.join(map(str,b))))
print('link',len(b),'entry',hex(s['event']))
P
one() { # NAME site title
$P-gcc $F -I$O -I../.. -DSITE=$2 "-DTITLE=\"$3\"" -c web.c -o $O/$1.o; $P-gcc -nostdlib -nostartfiles -Wl,-T,../../app.ld -Wl,-z,notext $O/$1.o -lgcc -o $O/$1.elf
$P-objcopy -O binary $O/$1.elf $O/$1.bin; $P-readelf -r $O/link.elf $O/$1.elf | grep -c R_ARM || true
M=0x$($P-nm $O/$1.elf | awk '$3=="__memory"{print $1}'); echo $1 memory $M $(stat -c%s $O/$1.bin)
[ -f ../$1.png ] && python3 ../../make_app.py $O/$1.bin $M ../$1.png $1 24 $CARD/$1.APP || true
}
one WEB 0 Browser; one GOOGLE 1 Google; one WHATSAPP 2 WhatsApp; one YOUTUBE 3 YouTube; one GMAIL 4 Gmail; one INSTAGRM 5 Instagram
