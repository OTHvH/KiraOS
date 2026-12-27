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
p.hook(sy['screen_comes']&~1,lambda q:log.append('['+hex(q.r(0))+']'))
p.hook(0x103847a0,lambda q:q.ret(0))     # no camera here
p.hook(0xf02a9f98,lambda q:q.w(15,0xf02a9f8d)); p.hook(0x1039c88c,lambda q:q.ret(0))     # nobody waits for the sound part
p.mu.ctl_flush_tb()
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
def press(k,h=.1,t=.3): log.append(k); p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(t)
names=[k for k in K.KN if k not in('end','call','menu')]; w=[3 if k in('ok','rs','ls','up','down','left','right','side','back') else 1 for k in names]
press('side',.1,4); rounds=0; bad=0
import signal
def stuck(*_):            # a round that never ends: where is it?
    print('STUCK',seed,'pc',hex(p.r(15)),'lr',hex(p.r(14)),'us',p.us,' '.join(log)[-300:],flush=True)
    try: p.save(f'mk{seed}stuck.snap')
    finally: os._exit(3)
signal.signal(signal.SIGALRM,stuck)
while time.time()-T0<lim:
    signal.alarm(50); del log[:]; press('end',.1,1.5)
    if log and p.us==0: pass
    if p.m32(sy['in_front']) or p.m32(0xf010a5cc)&0xffff not in(0x6cf0,):
        press('end',.1,5)
        if p.m32(0xf010a5cc)&0xffff!=0x6cf0: print('NOT HOME',hex(p.m32(0xf010a5cc)),log,flush=True); bad+=1; K.img(p).save(f'mk_{seed}.png'); p.save(f'mk{seed}.snap'); break
    press('ok',.1,1.5)
    for i in range(R.randrange(4)): press('down',.08,.25); 
    if R.random()<.4: press('side',.1,1)
    press(R.choice('123456789'),.1,1.5)
    pre=list(log); del log[:]
    for i in range(14): press(R.choices(names,w)[0],R.choice((.08,.08,.08,.7)),R.choice((.15,.3,.8)))
    rounds+=1; last=pre+log
    print(rounds,round(time.time()-T0),' '.join(last)[:400],flush=True)
signal.alarm(0)
print('DONE',seed,rounds,'bad',bad)
p.save(f'mk{seed}.snap')
