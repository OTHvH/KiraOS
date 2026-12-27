# user.py SNAP OUT.png [-s SAVE.snap] keys...: one pretend user. Key[,hold], wN = wait, close, open; every step gives a picture with
# the time until the first and the last change of the screen
import sys,time,os
from boot import *
import keys as K
A=sys.argv[1:]; snap,out=A[:2]; A=A[2:]; keep=None
if A and A[0]=='-s': keep=A[1]; A=A[2:]
p=Phone(); fatal_hooks(p); p.dsp(); p.load(snap); p.down.clear(); CARD=K.sdattach(p); T0=time.time(); lim=float(os.environ.get('LIM','500'))
sy={l.split()[2]:int(l.split()[0],16) for l in open(os.environ.get('SY','/tmp/v92/out')+'/syms') if len(l.split())==3}
log=[]
alt=[0]
def ready(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready      # the sound part: ready at once
p.hook(sy['screen_comes']&~1,lambda q:log.append('['+hex(q.r(0))+']'))
def ws(q,a):
    s=b''
    while len(s)<160:
        c=bytes(q.mu.mem_read(a,2)); a+=2
        if c==b'\0\0': break
        s+=c
    return s.decode('utf-16le','replace')
def plays(q): print('    PLAYS',ws(q,q.r(0)),flush=True); q.ret(0)
p.hook(0x1038934c,plays)
p.hook(0x10405750,lambda q:print('    start(',hex(q.r(14)),flush=True))
p.hook(0x104057fa,lambda q:print('    )',hex(q.r(0)),flush=True))
p.hook(0x103847a0,lambda q:q.ret(0))     # no camera here
p.hook(0xf02a9f98,lambda q:q.w(15,0xf02a9f8d)); p.hook(0x1039c88c,lambda q:q.ret(0))     # nobody waits for the sound part
due=[0]
def inj(u,ad,z,_):
    r=u.reg_read(UC_ARM_REG_R0)
    if due[0] and u.mem_read(r,1)==b'\x24' and u.mem_read(r+9,1)[0]==1:
        v=due[0]; due[0]=0; log.append('<%d>'%v); u.mem_write(0x700065f0,bytes([1,0,8,0,v,0,0,0])); u.reg_write(UC_ARM_REG_R0,0x700065f0); u.reg_write(UC_ARM_REG_PC,0x103056dd)
p.mu.hook_add(UC_HOOK_CODE,inj,begin=0x1031d0dc,end=0x1031d0dc)
def nohw(u,ad,z,_):
    if u.reg_read(UC_ARM_REG_R0)!=0x700065f0: u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
p.mu.hook_add(UC_HOOK_CODE,nohw,begin=0x103056dc,end=0x103056dc)
def noas(u,ad,z,_): u.reg_write(UC_ARM_REG_PC,0x1001548f)
p.mu.hook_add(UC_HOOK_CODE,noas,begin=0x1001548a,end=0x1001548a)
p.mu.ctl_flush_tb()
def sec(t):
    global first,lastc
    e=p.us+t*1e6
    def cb(p):
        look(p)
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
def press(k,h=.1,t=.3): log.append(k); p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(t)

from PIL import Image,ImageDraw
prev=[None]; ch=[]
def look(p):
    b=bytes(p.scr[0])
    if b!=prev[0]: prev[0]=b; ch.append(p.us)
shots=[]
def step(name,f):
    look(p); ch.clear(); del log[:]; t=p.us; before=bytes(p.scr[0]); f()
    m=K.img(p); a=(ch[0]-t)/1e3 if ch else -1; b=(ch[-1]-t)/1e3 if ch else -1
    sc=p.m32(0xf010a5cc)&0xffff; fr=p.m32(sy['in_front'])
    info='%s %s %d-%dms %s%x%s'%(len(shots),name,a,b,'our ' if fr else '',sc,'' if bytes(p.scr[0])!=before else ' SAME'); shots.append((m,info)); print(info,' '.join(log[1:])[:120],flush=True)
def closed(): return not p.mu.mem_read(0xf0149fa8,1)[0]
import traceback
for nm,a in (('OPEN',0x10036034),('DEL',0xf025ff54),('REN',0xf025e632)):
    def hk(q,nm=nm):
        s=b''; a=q.r(0)
        while 1:
            c=bytes(q.mu.mem_read(a,2)); a+=2
            if c==b'\0\0' or len(s)>80: break
            s+=c
        lr=q.r(14)
        if 0xf03e0000<=lr<0xf0400000 or nm!='OPEN' or 0xf0000000<=lr<0xf00d0000: print('   ',nm,s.decode('utf-16le'),hex(q.r(1)),hex(lr),flush=True); q.hook(lr&~1,lambda p,nm=nm:print('     ->',nm,hex(p.r(0)),flush=True))
    p.hook(a,hk)
p.mu.ctl_flush_tb()
sec(.2)
err=None
try:
    for a in A:
        if a.startswith("dump"): open("/tmp/mus/"+a,"wb").write(bytes(p.mu.mem_read(0xf0000000,0x400000))+bytes(p.mu.mem_read(0x70000000,0x10000))); continue
        if time.time()-T0>lim: print('OUT OF TIME at',a); break
        if a[0]=='w' : step(a,lambda:sec(float(a[1:]))); continue
        if a=='close': due[0]=9; step(a,lambda:press('9',.1,1.5)); due[0]=0; continue
        if a=='open': due[0]=8; step(a,lambda:press('side',.1,1.5)); due[0]=0; continue
        k,_,h=a.partition(','); step(a,lambda:press(k,float(h or .1),1.2))
except UcError as e: err=e; print('CRASH',e,p.state())
if keep and not err: p.save(keep)
if os.environ.get('SAVES'):
    f='/tmp/us/APPS/SAVES.SAV'; d=bytearray(open(f,'rb').read())
    for k,v in CARD.c.sec.items():
        if bytes(v[:4])==b'NKSV':
            i=int.from_bytes(v[4:8],'little')
            None
            if (i+1)*512<=len(d): d[i*512:i*512+512]=v
    open(os.environ['SAVES'],'wb').write(d)
n=len(shots); c=min(8,n) or 1; o=Image.new('RGB',(c*236,(n+c-1)//c*236),'white'); d=ImageDraw.Draw(o)
for i,(m,t) in enumerate(shots): o.paste(m.crop((0,0,240,320)).resize((165,220)),(i%c*236,i//c*236+14)); o.paste(m.crop((244,0,372,160)).resize((64,80)),(i%c*236+168,i//c*236+14)); d.text((i%c*236+2,i//c*236+1),t[:38],fill='black')
o.save(out)
