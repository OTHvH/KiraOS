import sys
src=open('/tmp/us/idle.py').read().split("sec(.5)\ndef cl",1)[0]
name=sys.argv[2]; how=sys.argv[3]; keys=sys.argv[4:]
sys.argv=sys.argv[:2]; exec(src)
import struct
want=[None]
def oa(q):
    if want[0]:
        q.mu.mem_write(0x70006580,want[0].ljust(8).encode()+b'\0'); q.w(0,0x70006580); want[0]=None
p.hook(sy['open_app']&~1,oa)
hist=collections.Counter()
def lk(on):
    def f(q): hist[('+' if on else '-')+str(q.r(0))]+=1
    return f
p.hook(0x10015494,lk(1)); p.hook(0x100154c8,lk(0))
p.mu.ctl_flush_tb()
def st(t): print('%-9s %-12s'%(name,t),'us',round(p.us/1e6,1),'lock',hex(p.m32(0x7000a418)),hex(p.m32(0x7000a41c)),'lamp',p.regs.get(0xa0700c20,0),'cover',p.mu.mem_read(0xf0149fa8,1)[0],'front',p.m32(sy['in_front']),'scr',hex(p.m32(0xf010a5cc)&0xffff),'timers',dict(tm),'locks+-',dict(hist),flush=True); tm.clear(); hist.clear()
def cl(v,k):
    due[0]=v; press(k,.1,1.0); due[0]=0
sec(.5); press('side',.1,1) if p.mu.mem_read(0xf010ee48,1)[0] else None
for k in keys:
    if k[0]=='w' : sec(float(k[1:]))
    else: press(k,.1,1.5)
st('used'); K.img(p).save('/tmp/us/ap2-%s.png'%name)
if how=='red': press('end',.1,2)
cl(9,'9'); st('shut')
for i in range(3): sec(8); st('+%d'%(8*i+8))
