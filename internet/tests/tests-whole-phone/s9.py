import sys; sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win']; import webdir
"""The microphone through the whole phone: its own recorder, our app, its own Bluetooth."""
src=open('/tmp/bt/win/g1.py').read(); exec(src.split("p=phone();")[0])
from ima import blocks
class P4(P2):
    ask=2
    def data(s,p,b):
        s.raw=getattr(s,'raw',b'')+b
        while len(s.raw)>=32:
            a=s.raw; assert a[0] in(0xA5,0xA6),a[:40].hex()
            if a[0]==0xA5: s.raw=a[32:]; super().data(p,a[:32]); s.ver=a[30]&7; continue
            if len(a)<35: return
            n=struct.unpack_from('<H',a,33)[0]
            if len(a)<35+n: return
            s.raw=a[35+n:]; s.state.append(a[32]); s.voice+=a[35:35+n]; s.big=max(s.big,n); s.took=struct.unpack('<I',a[1:5])[0]
    voice=b''; state=[]; big=0
def cmd(g,pc,x): g.sent+=len(x); pc.send(b'\1'+struct.pack('<H',len(x))+x)
p=phone(); g=P4(); g.state=[]; pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
calls=[]
import collections
T=collections.deque(maxlen=60)
import unicorn as UU; from unicorn.arm_const import *
def died(q):
    sp=q.r(13); print('DIED regs',[hex(x) for x in struct.unpack('<40I',q.mu.mem_read(0x7000ae60,160))]); print('cur',q.cur,'T',[hex(x) for x in T],flush=True)
    import pickle; pickle.dump({a:bytes(q.mu.mem_read(a,n)) for a,n in((0xF0000000,0x400000),(0x70000000,0x10000))},open('/tmp/died%d.pkl'%__import__('os').getpid(),'wb'))
def rst(q):
    regs=[q.r(i) for i in range(15)]; print('RESET',[hex(x) for x in regs],hex(q.mu.reg_read(UC_ARM_REG_CPSR)))
    sp=regs[13]; print('stack',[hex(x) for x in struct.unpack('<120I',q.mu.mem_read(sp-160,480))],flush=True); died(q); q.bad.append('RESET')
p.hook(0x100054bc,rst)
p.hook(0x103EFA60,lambda q:calls.append(('record',round(q.us/1e6,2),hex(q.r(1))))); p.hook(0x10407BEC,lambda q:calls.append(('stop',round(q.us/1e6,2))))
R=0xF00C7548; data=blocks(600,30); 
def rec(end):
    global sent
    p.mu.mem_write(0xF015B5F3,b'\0'); cmd(g,pc,b'M\1'); n0=len(g.voice); g.state=[]; pos=0; t=None
    for i in range(400):
        p.sec(.05); buf=p.m32(R+0x2C); size=p.mu.mem_read(R+0x30,4); size=struct.unpack('<I',size)[0]
        if p.mu.mem_read(0xF015B5F3,1)[0] in(3,4) and buf:
            if t is None: t=p.us; print('recorder: buffer',hex(buf),'size',hex(size),'at',hex(p.m32(R+0x34)))
            want=min(len(data),int((p.us-t)*0.008111))&~1
            while pos<want: w=(30+pos//2)%size; p.mu.mem_write(buf+2*w,data[pos:pos+2]); pos+=2
            p.mu.mem_write(R+0x34,struct.pack('<I',(30+pos//2)%size))
        pc.send(b'\3\0\0')
        if t and p.us-t>end*1e6: break
    v=g.voice[n0:]; print('states',sorted(set(g.state)),'made',pos,'got',len(v),'the same:',v==data[:len(v)],'biggest answer',g.big,calls)

exec(re.search(r"STEP=.*?E=Enc\(\)\n",open('/tmp/bt/win/s3.py').read(),re.S).group(0)) if 0 else None
src3=open('/tmp/bt/win/s3.py').read(); import math; exec(src3[src3.index("STEP=["):src3.index("class P3")])
hs={}
def rh(q):
    h=q.r(0)
    if q.m32(h+12)==0x08000000: hs['h']=h
p.hook(0x100303bc,rh); p.hook(0x103cafac,lambda q:calls.append(('play',round(q.us/1e6,2)))); p.hook(0x1038a45c,lambda q:calls.append(('playstop',round(q.us/1e6,2)))); p.hook(0x103A5C10,lambda q:calls.append(('light',round(q.us/1e6,2))))
import re
def listen(sec):
    hs.clear(); cmd(g,pc,b'M\2'); t0=p.us; sent=0; prev=None; g.state=[]
    while p.us-t0<sec*1e6:
        due=int((p.us-t0)*.008)+1500
        while sent<due: d=E.piece(512); g.sent+=len(d); pc.send(b'\1'+struct.pack('<H',len(d))+d); sent+=512; p.sec(.02)
        p.sec(.05); pc.send(b'\3\0\0'); h=hs.get('h')
        if h and p.m32(h+16)<p.m32(h+12):
            pos=p.m32(h+16); prev=prev or p.us; n=int((p.us-prev)*.064)&~3; prev+=n/.064; p.mu.mem_write(h+16,struct.pack('<I',pos+n))
    print('listening: state',p.mu.mem_read(0xF015B5F0,8).hex(),'answers',sorted(set(g.state)),'handle',hs.get('h') and hex(hs['h']),'at',hs.get('h') and hex(p.m32(hs['h']+16)),calls[-6:],flush=True)
    x=0
    if hs.get('h'):
        b=p.m32(hs['h']+8); v=p.mu.mem_read(b+p.m32(hs['h']+16)//65536*65536%65536+44,64); print('head',p.mu.mem_read(b,44).hex() if p.m32(hs['h']+16)<65536 else '-','ring',p.mu.mem_read(b+p.m32(hs['h']+16)+400,24).hex())
try:
    p.press('3',7); print('hellos',g.hellos,'version',getattr(g,'ver',0),flush=True)
    p.mu.mem_write(0xF0157E20,b'\7'); p.mu.mem_write(0xF0157E08,b'\1')
    for i in range(30):
        g.more(pc); p.sec(.1)
        if not g.todo: break
    for k in range(14): rec(.6); cmd(g,pc,b'M\0'); p.sec(.6); calls.clear()
finally: p.out('/tmp/bt/s9.png')
