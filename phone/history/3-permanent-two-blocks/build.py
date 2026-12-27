#!/usr/bin/env python3
"""Makes SYSTEM.BIN for the card and the two storage blocks. Writes files only, never a phone.
build.py FIRMWARE SYSTEM_IN OUTDIR"""
import struct,subprocess,sys,hashlib,os
fw,sysin,out=sys.argv[1:4]; here=os.path.dirname(os.path.abspath(__file__)); os.makedirs(out,exist_ok=True)
P='arm-none-eabi-'; R=lambda *a:subprocess.run(a,check=True)
o=lambda n:os.path.join(out,n); h=lambda n:os.path.join(here,n)
R(P+'gcc','-c',h('loader.s'),'-o',o('ls.o'))
R(P+'gcc','-Os','-Wall','-Wextra','-mthumb','-mthumb-interwork','-march=armv5te','-ffreestanding','-fshort-wchar','-fno-tree-loop-distribute-patterns','-c',h('loader.c'),'-o',o('lc.o'))
R(P+'gcc','-nostdlib','-nostartfiles','-Wl,-T,'+h('loader.ld'),o('ls.o'),o('lc.o'),'-lgcc','-o',o('loader.elf')); R(P+'objcopy','-O','binary',o('loader.elf'),o('loader.bin'))
R(P+'gcc','-c',h('hook.s'),'-o',o('hook.o'))
R(P+'objcopy','-O','binary','-j','.one',o('hook.o'),o('hook.bin')); H=open(o('hook.bin'),'rb').read()
assert not any(H[0x24:0x44]); part={'one':H[:0x24],'two':H[0x44:]}
F=open(fw,'rb').read(); a=bytearray(F[0x5000:0x6000])
def put(at,room,b):
    k=at-0x5000; assert len(b)<=room and not any(a[k:k+room]),(hex(at),len(b)); a[k:k+len(b)]=b
put(0x5770,0x24,part['one']); put(0x57b4,0x20,part['two'])
assert struct.unpack_from('<I',a,0x700)[0]==0x1000617d; struct.pack_into('<I',a,0x700,0x10005770)
L=open(o('loader.bin'),'rb').read(); b=L.ljust(0x1000,b'\xff')
open(o('block-5000.bin'),'wb').write(a); open(o('block-368000.bin'),'wb').write(b)
im=bytearray(F.ljust(0x400000,b'\xff')); im[0x5000:0x6000]=a; im[0x368000:0x369000]=b; open(o('image.bin'),'wb').write(im)
S=open(sysin,'rb').read(); S+=b'\0'*(-len(S)%4)+struct.pack('<I',0x31534b4e); s=0
for w in struct.unpack('<%dI'%(len(S)//4),S): s=((s<<5|s>>27)+w)&0xffffffff
S+=struct.pack('<I',-(s<<5|s>>27)&0xffffffff); open(o('SYSTEM.BIN'),'wb').write(S)
print('starter',len(L),'bytes, hook',len(part['one']),'+',len(part['two']),', changed bytes in 0x5000:',sum(x!=y for x,y in zip(a,F[0x5000:0x6000])),', SYSTEM.BIN',len(S))
