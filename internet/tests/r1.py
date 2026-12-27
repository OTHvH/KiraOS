import sys; sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win']; import webdir
from full import *
sys.path.insert(0,'/tmp/ipt')
import importlib.util
sp=importlib.util.spec_from_file_location('ips','/tmp/ipt/iphone_sim.py'); m=importlib.util.module_from_spec(sp); sp.loader.exec_module(m); Ip=m.Phone
src=open('/tmp/bt/web/road/sim.py').read(); exec(src[src.index('class Program:'):])
src=open('/tmp/bt/web/road/t_road.py').read(); exec(src[src.index('def R('):src.index('def go(')].replace('rnd=','import random;rnd='))
class I(Ip):
    initiator=0
    def gone(s): s.open=0; s.q=[]; s.tcp.clear()
    def tick(s,now):
        feed()
        if g.conn and s.tcp and now-getattr(s,'asked',0)>1000: s.asked=now; g.ask()
        super().tick(now)
def feed():
    if g.conn and getattr(g,'todo',b''):
        while g.todo and g.sent-g.taken<6000: g.say(g.todo[:1000]); g.todo=g.todo[1000:]
p=phone(); pc=I(bytes.fromhex('0a1b2c3d4e5f'),{},v=int(os.environ.get('V','0'))); g=Program(); g.phone=pc; pc.program=g; g.taken=0
dv=[Win.MAC,I.MAC] if len(sys.argv)>1 else [I.MAC]; s=Full(p,pc,dv); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
p.mu.mem_write(0xF0166438,struct.pack('<H',len(dv))+b''.join(d[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0' for d in dv))
ram=bytes(p.mu.mem_read(0xF0000000,0x400000)); i=ram.find(b'WEB     APP'); N=os.path.getsize('/tmp/v6/card/APPS/WEB.APP')
while i>=0: print('cached entry',hex(i),struct.unpack_from('<I',ram,i+28)); p.mu.mem_write(0xF0000000+i+28,struct.pack('<I',N)); i=ram.find(b'WEB     APP',i+1)
def lent():
    b=p.m32(0xF00D8F6C)
    for i in range(60):
        if not b: return 0
        if p.m32(b+32)==0x42574B4E: return b+32
        b=p.m32(b+4)
    return 0
def shot(): p.ims.append(K.img(p))
def wait(f,t):
    e=p.us+t*1e6
    while p.us<e and not f(): p.sec(.1)
    print('  ',round(p.us/1e6,1),'ok' if f() else 'TOO LONG'); assert f()
def picture():
    b,w=noise(); g.want=w; g.todo=b+b'E'; t=p.us; wait(lambda:not g.todo and g.taken==g.sent,30); print('   %d bytes in %.2f s'%(len(b),(p.us-t)/1e6)); p.sec(.3)
    L=lent(); f=struct.unpack('<65280H',p.mu.mem_read(L+8+2*240*320,130560)); print('   picture right',list(f)==w); assert list(f)==w
try:
    p.press('3',1); print('lent',hex(lent())); wait(lambda:g.conn and g.answers,30); p.sec(1); shot(); picture(); shot()
    n=g.answers[-1][5]; p.press('ok',.5); print('   key',g.answers[-1][5]-n,g.answers[-1][6+n%8])
    p.sec(20); picture()
    p.press('end',3); print('closed, lost',getattr(g,'lost',0),'lent',hex(lent()),'channel open',pc.open); g.conn=None; g.answers=[]
    p.press('ok',2); p.press('9',.5) if 0 else None; p.press('up',1); p.press('up',1); p.press('up',1); shot(); p.press('3',1); wait(lambda:g.conn and g.answers,30); picture(); p.press('end',3); print('closed again; lent',hex(lent()),'list',hex(p.m32(0xF00D8F6C)))
    p.press('ok',2); p.press('back',2); p.sec(30); shot(); print('alive after 30 s; radio',[hex(x) for x in s.ops][-4:])
finally: p.out('/tmp/bt/r1.png')
