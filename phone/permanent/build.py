#!/usr/bin/env python3
"""Makes KIRA for the card, the one storage block, and the programs for the test run and the
writing. Writes files only, never a phone.

    build.py FIRMWARE SYSTEM_SOURCES OUTDIR

FIRMWARE is a full backup of YOUR OWN phone (4 MB, read with a flash reader such as fernly or
mediatek_flash). It is not in this repository. With "-" in its place only KIRA is made."""
import os,struct,subprocess,sys
fw,src,out=sys.argv[1:4]; out=os.path.abspath(out); src=os.path.abspath(src); here=os.path.dirname(os.path.abspath(__file__)); os.makedirs(out,exist_ok=True)
P='arm-none-eabi-'; h=lambda n:os.path.join(here,n); o=lambda n:os.path.join(out,n)
R=lambda *a:subprocess.run(a,check=True)
def link(name,at,*objs,script=None):
    R(P+'ld',*(['-T',script] if script else ['-Ttext',at]),*objs,'-o',o(name+'.elf')); R(P+'objcopy','-O','binary',o(name+'.elf'),o(name+'.bin')); return open(o(name+'.bin'),'rb').read()
# the starter, for the storage and for the test run
R(P+'as','--defsym','RAM=0',h('starter.s'),'-o',o('sf.o')); S=link('starter','0x10005714',o('sf.o'))
R(P+'as','--defsym','RAM=1',h('starter.s'),'-o',o('sr.o')); T=link('starter-ram','0xF03EEA00',o('sr.o')); assert len(T)<=0x400
if fw!='-':
    F=open(fw,'rb').read(); a=bytearray(F[0x5000:0x6000])
    assert len(S)<=192 and a[0x704:0x714]==b'MTK_ROMINFO_v09\0' and a[0x714:0x719]==b'J072F' and struct.unpack_from('<I',a,0x700)[0]==0x1000617D
    a[0x714:0x7d4]=S.ljust(192,b'\0'); struct.pack_into('<I',a,0x700,0x10005715)
    open(o('block-5000.bin'),'wb').write(a); im=bytearray(F.ljust(0x400000,b'\xff')); im[0x5000:0x6000]=a; open(o('image.bin'),'wb').write(im)
# KIRA: our system with its beginning for the card
os.makedirs(o('sys'),exist_ok=True); env=dict(os.environ,O=o('sys')); subprocess.run(['sh',os.path.join(src,'build.sh')],check=True,env=env,stdout=subprocess.DEVNULL)
ld=open(os.path.join(src,'system.ld')).read(); assert ld.count('*(.text.install)')==1 and ld.count('.bss : {')==1
open(o('card.ld'),'w').write(ld.replace('*(.text.install)','KEEP(*(.text.card)) *(.text.install)').replace('.bss : {','__bss = .;\n\t.bss : {').replace('ENTRY(install)','ENTRY(card_start)'))
R(P+'as',h('card.s'),'-o',o('card.o'))
R(P+'gcc','-nostdlib','-nostartfiles','-Wl,--gc-sections,-T,'+o('card.ld'),o('card.o'),o('sys/system.o'),o('sys/low.o'),'-lgcc','-o',o('kira.elf')); R(P+'objcopy','-O','binary',o('kira.elf'),o('kira.bin'))
subprocess.run(P+'nm '+o('kira.elf')+' > '+o('sys/syms-card'),shell=True,check=True)
K=open(o('kira.bin'),'rb').read(); K+=b'\0'*(-len(K)%4); s=1; m=0xffffffff; ror=lambda x:(x>>27|x<<5)&m
for w in struct.unpack('<%dI'%(len(K)//4),K): s=(ror(s)+w)&m
K+=struct.pack('<I',-ror(s)&m); open(o('KIRA'),'wb').write(K); assert len(K)<0x16A00
# the programs for the PC
C='-Os -Wall -Wextra -mthumb -mthumb-interwork -march=armv5te -ffreestanding -fno-tree-loop-distribute-patterns'.split()
open(o('m400.bin'),'wb').write(T.ljust(0x400,b'\0')); open(o('m.s'),'w').write('.section .module,"a"\n.incbin "%s"\n'%o('m400.bin')); R(P+'as',o('m.s'),'-o',o('m.o'))
for c,n in(('rstart','r'),('wtool','w')): R(P+'gcc',*C,'-c',h(c+'.c'),'-o',o(n+'c.o')); R(P+'gcc','-march=armv5te','-c',h(c+'.s'),'-o',o(n+'s.o'))
for n,l,ob in(('rehearse',os.path.join(here,'../start/start.ld'),('rs.o','rc.o','m.o')),('write',h('wtool.ld'),('ws.o','wc.o'))):
    R(P+'gcc','-nostdlib','-nostartfiles','-Wl,-T,'+l,*[o(x) for x in ob],'-lgcc','-o',o(n+'.elf')); R(P+'objcopy','-O','binary',o(n+'.elf'),o(n+'.bin'))
print('starter',len(S),'KIRA',len(K),'rehearse',os.path.getsize(o('rehearse.bin')),'write',os.path.getsize(o('write.bin')))
if fw!='-': print('changed bytes in 0x5000:',sum(x!=y for x,y in zip(a,F[0x5000:0x6000])))
