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


press('side',.1,.6)
bad=n=0
def st(): return dict(holds=p.mu.mem_read(sy['holds'],1)[0],front=p.m32(sy['in_front']),shown=hex(p.m32(sy['home_shown'])),scr=hex(p.m32(0xf010a5cc)),now=hex(p.m32(sy['screen_now'])),cover=p.mu.mem_read(0xf0149fa8,1)[0],dark=p.mu.mem_read(0xf010ee48,1)[0],nc=p.mu.mem_read(sy['not_closed'],1)[0] if 'not_closed' in sy else None,in_app=p.m32(sy['in_app']))
while time.time()-T0<lim:
    app=R.random()<.5
    if app: press('ok',.1,1.5); press('9',.1,2)
    due[0]=9; press('9',.1,R.choice((.3,1,3))); d1=due[0]; due[0]=8; press('side',.1,R.choice((.3,1,2))); d2=due[0]; a=st()
    press('ok',.1,1.2); b=st(); n+=1
    if d1 or d2: print('not carried',d1,d2); due[0]=0
    if b['holds']: 
        press('ok',.1,1.2); c=st(); print('STAYS',app,a,b,c,flush=True); bad+=1
    press('end',.1,1.5)
print('DONE',seed,n,'bad',bad)
