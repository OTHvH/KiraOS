import sys
from boot import *
import keys as K
p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); p.down.clear(); K.sdattach(p)
alt=[0]
def ready(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
p.hook(sy['screen_comes']&~1,lambda q:print('  screen',hex(q.r(0)),flush=True)); p.hook(sy['key_hook']&~1,lambda q:print('  key',hex(p.m32(q.r(0)+8)),'front',p.m32(sy['in_front']),flush=True)); p.hook(0xf02a9f98,lambda q:q.w(15,0xf02a9f8d)); p.hook(0x1039c88c,lambda q:q.ret(0))     # nobody waits for the sound part
p.mu.ctl_flush_tb()
p.hook(0x103a5c10,lambda q:0)
p.hook(0x1039905c,lambda q:print('  SIDE_OFF'))
for a,n in ((0x103d1840,'RESUME'),(0x103cb438,'PAUSE'),(0x103e9048,'NEXT'),(0x1036f634,'START'),(0x103ed670,'VOLSCREEN'),(0x103a3898,'a3898'),(0x1039d1b0,'MUTE'),(0x103c3c18,'FMVOL')): p.hook(a,lambda q,n=n:print('  ',n,hex(q.r(0)),hex(q.r(1)),'from',bt()[:60]))
p.hook(0xf0261bbc,lambda q:q.r(0)==0xf00caab8 and print('  BACK',[hex(q.r(i)) for i in range(4)],[hex(p.m32(q.r(13)+4*i)) for i in range(6)],bt()))
def fmp(q):
    n=q.r(0)&255; p.mu.mem_write(0xf00f31e8+0xe,bytes([n])); p.mu.mem_write(0xf00f31e8+0x11,b'\1'); print('  RADIO',n); q.ret()
if os.environ.get('PHONES'): p.hook(0x103cc700,fmp); p.hook(0x103a3898,lambda q:(print('   vol',q.r(0),hex(q.r(1))),q.ret()) if q.r(0)==3 else 0)
if os.environ.get('PHONES'): p.hook(0x1039797c,lambda q:q.ret(1))
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
ims=[]
ck=[0,None,0]
def clamq(q):
    lr=q.r(14)
    if ck[1] and task(q)==ck[2]:
        for i,v in zip((0,1,2,3,12,14),ck[1]): q.w(i,v)
        ck[1]=None; print('  clam done',hex(p.m32(0xf008b798)&255)); return
    if ck[0] and not ck[1]:
        ck[0]-=1; ck[2]=task(q); ck[1]=[q.r(i) for i in (0,1,2,3,12,14)]; q.w(14,0x10035187); q.w(15,0x102557d1)
p.hook(0x10035186,clamq)
import unicorn
def bt():
    sp=p.r(13); o=[hex(p.r(14))]
    for i in range(0,400,4):
        w=p.m32(sp+i)
        if w&1 and (0x10000000<=w<0x10480000 or 0xf0260000<=w<0xf03d8000):
            h=struct.unpack('<HH',bytes(p.mu.mem_read((w&~1)-4,4)))
            if (h[0]&0xf800)==0xf000 and (h[1]&0xc000)==0xc000 or (h[1]&0xff80)==0x4780: o.append(hex(w))
    return ' '.join(o[:16])
def wr_(u,acc,a,sz,v,_): print('   W',hex(a),v,hex(u.reg_read(UC_ARM_REG_PC)),bt(),flush=True)
for lo,hi in ((0xf0149fa8,0xf0149fa8),): p.mu.hook_add(unicorn.UC_HOOK_MEM_WRITE,wr_,begin=lo,end=hi)
import os
if os.environ.get('RAW'): p.hook(sy['side_hook']&~1,lambda q:q.w(15,0x1031d0dd))
def st():
    L=p.m32(0xf008d50c); return 'L '+bytes(p.mu.mem_read(L,0x16)).hex()+' ee48 '+bytes(p.mu.mem_read(0xf010ee48,4)).hex()+' fa8 '+bytes(p.mu.mem_read(0xf0149fa8,4)).hex()+' 907c '+bytes(p.mu.mem_read(0xf014907c,4)).hex()+' player '+bytes(p.mu.mem_read(0xf00f272c,0x24)).hex()+' vol %d'%p.mu.mem_read(0xf0157e20,1)[0]
for k in sys.argv[3:]:
    k,_,t=k.partition(','); h=.12
    if k[0]=='H': k=k[1:]; h=.8
    a=p.us; print(k,flush=True)
    if k=='clam': ck[0]=1; sec(float(t or 1)); ims.append(K.img(p)); print(st()); continue
    if k in('open','shut'): p.mu.mem_write(0xf0149fa8,b'\1' if k=='open' else b'\0'); print(st()); continue
    if k=='w': sec(float(t)); ims.append(K.img(p)); print(st()); continue
    p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(float(t or .4)); ims.append(K.img(p)); print(st()); print('->',hex(p.m32(0xf010a5cc)),round((p.us-a)/1e6,2))
    if p.us-a<1e5: print('DEAD'); break
c=min(5,len(ims)); from PIL import Image; o=Image.new('RGB',(c*380,(len(ims)+c-1)//c*324))
for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
o.save(sys.argv[2]+'.png'); print('END',len(ims))
if os.environ.get('SAVE'): p.save(os.environ['SAVE'])
