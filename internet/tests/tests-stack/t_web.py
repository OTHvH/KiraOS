"""WEB.APP + the phone's own Bluetooth code + a pretend Windows PC with our program."""
import sys,struct
sys.path[:0]=['/tmp/bt/web','/tmp/bt/pan','/tmp/bt/win']
import t_pan; from t_pan import *; from winpc import PC as Win
APP='/tmp/bt/web/out/WEB.APP'; IPH=bytes.fromhex('112233445566')
class Prog:                              # our program on the PC
    def __init__(s): s.buf=b''; s.hellos=0; s.keys=[]; s.kc=None; s.ups=0; s.downs=0; s.w=None
    def opened(s,p): s.ups+=1; s.buf=b''; s.kc=None; s.first=1; s.t=0
    def closed(s,p): s.downs+=1; p.p('program: gone')
    def data(s,p,b):
        s.buf+=b
        while len(s.buf)>=32:
            a,s.buf=s.buf[:32],s.buf[32:]; assert a[0]==0xa5 and a[31]==0x5a,a.hex(); 
            if s.first: s.first=0; s.hellos+=1; p.p('HELLO'); T=b'Hello from the PC'; d=b'L\0'+bytes([len(T)])+T+b'E'; p.send(b'\1'+struct.pack('<H',len(d))+d)
            c=a[5]
            if s.kc is not None:
                for i in range((c-s.kc)&255): s.keys.append(a[6+((s.kc+i)&7)])
            s.kc=c
    def quit(s,p): p.send(b'\1\1\0X')
class W(World):
    def __init__(s,script,pc,devices=None,near=True,own=True,bt=1,pre=None,**k):
        s.blocks=[]; super().__init__(APP,LOOK,pc,[Win.MAC] if devices is None else devices,script,near=near,**k); b=s.b
        b.stub(0xf025dd62,lambda r:0); b.stub(0x102eb3c8,lambda r:0); b.w(0xF0007018,bt,1)
        for a in(0xF0166A88,0xF00DB124):
            if not b.r(a): b.w(a,a); b.w(a+4,a)
        b.call(0x1035561d,0xF000A000)
        if own: b.call(0x102d9fe1)
        s.asked=0; b.stub(0x102d30dc,lambda r:setattr(s,'asked',s.asked+1)); pc.prog=Prog(); pc.app=pc.prog; pc.w=s; s.polled=0
        ro=b.radio
        def radio(op,p):
            if op==0x0409: b.ops.append(op); b.hev(0x0f,b'\0\x01'+struct.pack('<H',op)); b.addr=p[:6]; b.call(0x102ccbbd,0x0b,1); b.hev(3,b'\0\x0b\0'+p[:6]+b'\1\0'); return
            ro(op,p)
        b.radio=radio
        s.acl=0; h0=b.hev
        u=s.u; L=0xF0300000; s.lent=0          # the phone's memory for apps
        for a,f in {0xF02C62D8:lambda r:(setattr(s,'lent',1),L)[1],0xF02C6630:lambda r:setattr(s,'lent',0) or 0,0xF02BB640:lambda r:795000}.items():
            u.mem_write(a,b'\x70\x47'); u.hook_add(UC_HOOK_CODE,(lambda f:lambda u,*_:u.reg_write(UC_ARM_REG_R0,f(u.reg_read(UC_ARM_REG_R0))))(f),begin=a,end=a)
        s.L=(L,4*240*272+8); b.w(0xF00D8F6C,L); b.w(L,0)
        def hev(code,d):
            if code==3 and d[0]==0: s.acl=1
            if code==5:
                s.acl=0; pc.q.clear(); pc.gone(); pc.initiator=0
            h0(code,d)
        b.hev=hev
        s.nearnow=near
        if pre: pre(s); [s.step() for _ in range(5)]; assert s.acl
    radio_off=0
    def step(s):
        if s.radio_off: return
        b=s.b; b.ticks=100000+int(s.now*32.768); b.timers(); p=s.phone
        if b.soon and s.now>b.soon[0]: x=b.soon; b.soon=None; b.hev(x[1],x[2])
        for _ in range(30):
            n=b.pump(); k=0
            while s.acl:
                d=b.acl_out()
                if not d: break
                k+=1; p.recv(d)
            p.tick(s.now); q,p.q=p.q,[]
            for c,d in q:
                if s.acl: k+=1; b.acl_in(c,d)
            if not n and not k: break
    def getmem(s,u,*_):
        n=u.reg_read(UC_ARM_REG_R0); assert n<=2048; a=s.b.alloc([n]); s.blocks.append((a,n)); u.reg_write(UC_ARM_REG_R0,a)
    def wr(s,u,t,a,n,v,_):
        if any(x<=a<x+m for x,m in s.blocks+[s.L]) or a in(0xA0530004,0xF000A008) or 0xF000A800<=a<0xF000A810 or s.timerwrite(a): return
        Sim.wr(s,u,t,a,n,v,_)
    def act(s):
        p=s.phone
        if p.opened and s.now-s.polled>90: s.polled=s.now; p.send(b'\2\0\0')
        super().act()
def acl_down(s):
    s.b.hev(5,b'\0\x0b\0\x13'); return True
U=lambda n:(lambda s:s.phone.prog.hellos>=n)
def do(name,script,pc=None,**k):
    pc=pc or Win(None,listen=(23,),v=0); print('==',name); w=W(script,pc,**k); w.limit=getattr(W,'most',120000)
    try: w.run([])
    except BaseException as e: print('  FAILED',type(e).__name__,e,'time',w.now); print(w.log[-12:]); print('\n'.join(pc.log[-30:])); print([hex(x) for x in w.b.ops],w.b.log[-10:]); raise
    n=w.now; 
    for _ in range(80): w.now+=100; w.step()          # the Bluetooth task goes on without the app
    g=pc.prog; l=w.blocks[0][0] if w.blocks else 0
    print('  fine: time %.1f s, hellos %d, closed %d, keys %s, stack %x, after: state %d ticked %d'%(n/1000,g.hellos,g.downs,g.keys,w.stack,w.b.r(l+0x46,1) if l else -1,w.b.r(l+0x5c) if l else -1)); 
    assert not g.keys or all(k<0x80 or k-0x80<28 for k in g.keys); return w
