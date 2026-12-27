from full import *
import re
src=open('/tmp/bt/win/t_web.py').read(); exec(src[src.index('class Prog'):src.index('class W(')])
IPH=bytes.fromhex('112233445566')
p=phone(); g=Prog(); pc=Win(g,listen=(23,),v=1); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
# wake the Bluetooth task once so that the radio part can start: as a message from the phone itself
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); 
for a in(0xf00db0d8,): p.mu.mem_write(a,struct.pack('<II',a,a))
tt=lambda q:round(q.us/1e6,2)
def lst(q):
    o=[];a=q.m32(0xf00db0d8)
    while a!=0xf00db0d8 and len(o)<9 and a>>24==0xf0: o.append((hex(a),q.m32(a+12)&0xffffffff,q.m32(a+16),q.m32(a+20))); a=q.m32(a)
    return [(x[0],hex(x[1]),x[2],x[3]) for x in o]
def st(q):
    if s.saved is None or 1: print(tt(q),'start_timer',hex(q.r(0)),q.r(1),'lr',hex(q.r(14)),flush=True)
p.hook(0x10394c1c,st)
p.hook(0x102cf1f2,lambda q:print(tt(q),'  os part',[hex(q.r(i)) for i in range(4)],flush=True))
p.hook(0x100352d4,lambda q:q.r(14)>>24==0xf0 and print(tt(q),'WAKE',lst(q),flush=True))
p.hook(0x102590d8,lambda q:print(tt(q),'timers',s.saved is not None,lst(q),flush=True))
p.mu.ctl_flush_tb()
try:
    for t in(2.5,.2,1.2,3): h=g.hellos; p.press('3',t); p.press('back',1.2); print('open',t,'s: new hellos',g.hellos-h,flush=True)
    print('hellos',g.hellos,'closed',g.downs)
finally: p.out('/tmp/bt/f9.png')
