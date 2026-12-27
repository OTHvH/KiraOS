# monkey.py seed secs snap: random keys; every round starts with the red key and must reach the first screen
import sys,random,time,shutil,os
from boot import *
import keys as K
seed=int(sys.argv[1]); R=random.Random(seed); T0=time.time(); lim=float(sys.argv[2])
p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[3]); p.down.clear(); K.sdattach(p)
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
log=[]
alt=[0]
def ready(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready      # the sound part: ready at once
def bt():
    sp=p.r(13); o=[hex(p.r(14))]
    for i in range(0,600,4):
        w_=p.m32(sp+i)
        if w_&1 and (0x10000000<=w_<0x10480000 or 0xf0260000<=w_<0xf03f0000): o.append(hex(w_))
    return ' '.join(o[:24])
def sc_(q):
    log.append('['+hex(q.r(0))+']')
    if q.r(0)&0xffff==0xbb53: print('WHEEL',bt(),' '.join(log)[-200:],flush=True)
p.hook(sy['screen_comes']&~1,sc_)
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
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
def press(k,h=.1,t=.3): log.append(k); p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(t)
names=[k for k in K.KN if k not in('end','call','menu')]; w=[3 if k in('ok','rs','ls','up','down','left','right','side','back') else 1 for k in names]

FL=float(sys.argv[4]) if len(sys.argv)>4 else .05
# sets the PIN 1234, locks; then every key but 4: the lock must hold and nothing else may stay on the screen
press('end',.1,1.5); press('ok',.1,2)
for i in range(9): press('down',.08,.35)
press('ok',.1,1.6); press('ok',.1,1)
for k in '1234': press(k,.1,.25)
sec(.5)
for k in '1234': press(k,.1,.25)
sec(1); press('end',.1,1.5)
hs=lambda i:struct.unpack('<H',p.mu.mem_read(sy['home_state']+2*i,2))[0]
print('pin',[hs(58+i) for i in range(3)])
press('end',1.5,2); press('ok',.1,1.5)
holds=lambda:p.mu.mem_read(sy['holds'],1)[0]
print('locked',holds()); K.img(p).save(f'ml{seed}.png')
names=[k for k in K.KN if k not in('4','menu')]; w=[4 if k in('ok','rs','ls','end','side','back','call','down') else 1 for k in names]
n=bad=0; seen={}; away=0
import collections; seen=collections.Counter()
while time.time()-T0<lim:
    k=R.choices(names,w)[0]
    if R.random()<FL: due[0]=9; press('9',.1,1); due[0]=8; press('side',.1,1); log.append('flip')
    if n%40==0: print(n,round(time.time()-T0),k,flush=True)
    open('/tmp/b/last9','a').write(k+' ')
    press(k,R.choice((.08,.08,.08,.7,1.6)),R.choice((.15,.3,.8,2))); n+=1
    sc=p.m32(0xf010a5cc)&0xffff or p.m32(sy['screen_now'])&0xffff; f=p.m32(sy['in_front']); seen[(hex(sc),f)]+=1
    away=away+1 if not f and sc not in(0x6cf0,0xbb4b,0xbb55) else 0
    if sc in(0x825a,0x825b): print('switched off'); break
    if holds()!=2 or away>3:
        print('WAY ROUND',holds(),hex(sc),f,away,' '.join(log)[-300:],flush=True); K.img(p).save(f'mlbad{seed}.png'); bad+=1; break
K.img(p).save(f'mle{seed}.png')
print('DONE',seed,'keys',n,'bad',bad,dict(seen))
