"""A pretend phone for the PC program: WEB.APP and its Bluetooth part run in an ARM emulator, the link is TCP."""
import sys,struct,socket,time,ctypes,collections,subprocess,select
sys.path[:0]=['/tmp/pylib']
import appsim; from appsim import *
CHAN=0xF0021000; LINKMEM=0xF0030000; EV=0xF0022000; DATA=0xF0023000
class Phone(Sim):
    nofat=0
    def __init__(s,app,look,port,script,rate=0):
        import tempfile; super().__init__(app,s.card(tempfile.mkdtemp()),look)
        s.t0=time.time(); s.script=script; s.queue=[]; s.down=0; s.rate=rate; s.got=0; s.own=[]; s.events=0
        # the same memory for the app and for the Bluetooth task
        u=s.u; keep=bytes(u.mem_read(0x7000A000,0x6000)); u.mem_unmap(0x7000A000,0x6000)
        s.m1=ctypes.create_string_buffer(0x6000+4096); s.m2=ctypes.create_string_buffer(0x400000+4096)
        al=lambda b:(ctypes.addressof(b)+4095)&~4095
        b=s.b=Uc(UC_ARCH_ARM,UC_MODE_ARM); b.ctl_set_cpu_model(UC_CPU_ARM_926); b.mem_map(0x10000000,0x800000); b.mem_map(0xE0000000,0x11000)
        for q in(u,b):
            q.mem_map_ptr(0x7000A000,0x6000,UC_PROT_ALL,al(s.m1)); q.mem_map_ptr(0xF0000000,0x400000,UC_PROT_ALL,al(s.m2)); q.mem_map(0xA0180000,0x1000); q.mem_map(0xA0530000,0x1000)
            q.hook_add(UC_HOOK_MEM_READ,s.clock,begin=0xA0180104,end=0xA0180107)
        u.mem_write(0x7000A000,keep); s.w(0xF0166A70,CHAN); s.w(CHAN+8,0x102CCDDD)
        s.w(0xF008B1FC,0xF0007000); s.w(0xF0007018,1); s.w(0xF00DB0D8,0xF00DB0D8); s.w(0xF00DB0DC,0xF00DB0D8); s.w(0xF0166438,1,2); s.lm=LINKMEM; u.mem_map(0x10394000,0x1000); u.mem_write(0x10394C1C,b'\x70\x47')
        u.mem_map(0x10034000,0x1000); [u.mem_write(a,b'\x70\x47') for a in(0x10034EDE,0x10034F1E)]; u.mem_map(0x10035000,0x1000); u.mem_write(0x100352D4,b'\x70\x47'); u.hook_add(UC_HOOK_CODE,lambda u,*_:u.reg_write(UC_ARM_REG_R0,0xF0024000),begin=0x10034F1E,end=0x10034F1E); u.hook_add(UC_HOOK_CODE,s.getmem,begin=0x10034EDE,end=0x10034EDE)
        for a,f in {0x10375B50:s.f_accept,0x10386D4C:s.f_credit,0x10383778:s.f_send,0x1038E654:s.f_close,0x102CCDDC:s.f_own}.items(): b.hook_add(UC_HOOK_CODE,s.stub(f),begin=a,end=a)
        LENT=0xF0190000; s.lent=(LENT,4*240*320+8+512+0x18000+0x2000+0x2000+0x4C00); s.taken=0
        def ph(f):
            def h(u,a,n,_): u.reg_write(UC_ARM_REG_R0,f(u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R2)))
            return h
        def alloc(n,t): assert n==s.lent[1] and not s.taken; s.taken=t; return LENT
        def free(p,_): assert p==LENT and s.taken; s.taken=0; return 0
        s.w(0xF00D8F6C,0)
        for a,f in {0xF02C62D8:alloc,0xF02C6630:free,0xF02BB640:lambda *a:795000 if s.enough else 100000}.items(): u.mem_write(a,b'\x70\x47'); u.hook_add(UC_HOOK_CODE,ph(f),begin=a,end=a)
        s.enough=True
        s.fast=0
        F=(LENT+4*240*320+8+512+0x18000+0x2000+0x800+31&~31)+32      # the code of FILM.BIN: run it without the slow watching
        def quick(u,a,n,_):
            R=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]; sp=u.reg_read(UC_ARM_REG_SP); q=s.b; lr=u.reg_read(UC_ARM_REG_LR)
            for r in R: q.reg_write(r,u.reg_read(r))
            q.mem_write(0xE0010000,bytes(u.mem_read(sp,8))); q.reg_write(UC_ARM_REG_SP,0xE0010000); q.reg_write(UC_ARM_REG_LR,0xE0000100); q.reg_write(UC_ARM_REG_CPSR,0xD3)
            t=time.time(); q.emu_start(F,0xE0000100); s.fast+=1; s.fasttime=getattr(s,'fasttime',0)+time.time()-t
            u.reg_write(UC_ARM_REG_R0,q.reg_read(UC_ARM_REG_R0)); u.reg_write(UC_ARM_REG_PC,lr)
        u.hook_add(UC_HOOK_CODE,quick,begin=F,end=F)
        low=al(s.m2); u.mem_map_ptr(0x10000,0x3F0000,UC_PROT_ALL,low+0x10000); s.H=0x33CCC; s.heard=bytearray(); s.play=None; s.plays=[]; s.lit=[]; s.chunks=[]; s.rec=None
        def play(u,a,n,_):
            d,l,k,o=[u.reg_read(UC_ARM_REG_R0+i) for i in range(4)]; assert (l,k,o)==(0x08000000,0x10,2),(l,k,o); s.b.mem_write(0xF0000000+s.H+8,struct.pack('<III',d,l,0)); s.w(0xF015B5F3,1,1); s.fat=s.rd(d+28)//32000; s.fat*=not(s.nofat and s.fat>1); s.play=time.time(); s.plays.append(('play%d'%s.fat,round(time.time()-s.t0,1))); s.fat and s.eat(); u.reg_write(UC_ARM_REG_R0,0)
        def stop(u,a,n,_): s.w(0xF015B5F3,0,1); s.play=None; s.b.mem_write(0xF0000000+s.H+8,bytes(12)); s.plays.append(('stop',round(time.time()-s.t0,1)))
        for a,f in {0x103CAFAC:play,0x1038A45C:stop,0x1039E584:lambda u,*_:u.reg_write(UC_ARM_REG_R0,0),0x103A5C10:lambda u,*_:s.lit.append(time.time()-s.t0),0x103A5A30:lambda u,*_:u.reg_write(UC_ARM_REG_R0,0)}.items():
            try: u.mem_map(a&~0xFFF,0x1000)
            except UcError: pass
            u.mem_write(a,b'\x70\x47'); u.hook_add(UC_HOOK_CODE,f,begin=a,end=a)
        s.w(0xF0157E20,7,1); s.w(0xF0157E08,1,1)
        s.port=port; s.c=None; s.credits=0; s.open=False; s.buf=b''; s.pend=[]; s.shutdown=False
    films=1; noops=1
    def card(s,d):
        import os,shutil
        if s.films: os.mkdir(d+'/WEB'); shutil.copy('/tmp/bt/web/out/FILM.BIN',d+'/WEB/FILM.BIN'); shutil.copy('/tmp/bt/web/out/ROAD.BIN',d+'/WEB/ROAD.BIN')
        return d
    def wr(s,u,t,a,n,v,_):
        if s.H+8<=a<s.H+20: return
        if a>=0xF0000000 and (LINKMEM<=a<LINKMEM+0x1000 or a==CHAN+8 or 0xF0024000<=a<0xF0024010 or a in(0xF00DB0D8,0xF00DB0DC)) or a==0xA0530004 or s.lent[0]<=a and a+n<=s.lent[0]+s.lent[1]: return
        super().wr(u,t,a,n,v,_)
    def clock(s,u,t,a,n,v,_): u.mem_write(0xA0180104,struct.pack('<I',int((time.time()-s.t0)*32768)+5&0xffffffff))
    def w(s,a,v,n=4): s.b.mem_write(a,int(v).to_bytes(n,'little'))
    def rd(s,a,n=4): return int.from_bytes(s.b.mem_read(a,n),'little')
    def getmem(s,u,*_): assert u.reg_read(UC_ARM_REG_R0)<0x1000; u.reg_write(UC_ARM_REG_R0,s.lm); s.lm+=0x800
    def stub(s,f):
        def h(u,a,n,_): 
            v=f(u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)); u.reg_write(UC_ARM_REG_R0,v or 0); u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
        return h
    def f_accept(s,c,y): s.open=bool(y); 
    def f_credit(s,c,n): s.credits+=n; assert s.credits<200
    def f_send(s,c,p): s.pend.append(bytes(s.b.mem_read(s.rd(p+8),s.rd(p+12,2)))); return 2
    def f_close(s,c,_): s.shutdown=True
    def f_own(s,c,e): s.own.append(s.rd(e,1)); s.shutdown=True
    def event(s,t,data=b''):
        b=s.b; s.events+=1; b.mem_write(DATA,data or b'\0'); b.mem_write(EV,struct.pack('<BBHHHI',t,0,0,len(data),0,DATA))
        f=s.rd(CHAN+8); b.reg_write(UC_ARM_REG_SP,0xE0010000); b.reg_write(UC_ARM_REG_R0,CHAN); b.reg_write(UC_ARM_REG_R1,EV); b.reg_write(UC_ARM_REG_LR,0xE0000100); b.reg_write(UC_ARM_REG_CPSR,0xD3|0x20*(f&1))
        b.emu_start(f,0xE0000100)
        if s.pend and s.c:
            p=s.pend; s.pend=[]
            for x in p: s.c.setblocking(True); s.c.sendall(x); s.c.setblocking(False)
            s.event(6)
    def net(s):
        if not s.c:
            if s.rd(CHAN+8)==0x102CCDDD or not s.rd(LINKMEM+8) or time.time()<getattr(s,'again',0): return
            s.again=time.time()+1
            try: s.c=socket.create_connection(('127.0.0.1',s.port),1)
            except OSError: return
            s.c.setblocking(False); s.buf=b''; s.credits=0; s.shutdown=False; s.open=False; s.begin=time.time(); s.got=0; s.event(1)
            if s.open: s.event(2)
        gone=False
        while s.c and not s.shutdown:
            room=1e9 if not s.rate else s.rate*(time.time()-s.begin)-s.got+1500
            if room<600: break
            if s.credits<=0: break
            try: d=s.c.recv(600)
            except BlockingIOError: break
            except OSError: d=b''
            if not d: gone=True; break
            s.credits-=1; s.got+=len(d); s.event(5,d)
            if s.rate and s.got>s.rate*(time.time()-s.begin): s.begin+=0
        if s.c and (gone or s.shutdown): s.c.close(); s.c=None; s.event(4)
    def h_ms(s,r,t): return int((time.time()-s.t0)*1000)
    def h_wait(s,r,t): s.net(); s.tick(); time.sleep(.003)
    def eat(s):
        h=0xF0000000+s.H
        if s.play is None: return
        want=int((time.time()-s.play)*32000*s.fat)//2048*2048+32768+44; at=s.rd(h+16)
        while at<want:
            n=min(2048,want-at); s.track=[]; s.chunks=getattr(s,'chunks',[]); s.chunks.append((time.time()-s.t0+32768/32000/max(1,s.fat),bytes(s.b.mem_read(s.rd(h+8)+at,n&~1))))
            if at+n>s.rd(h+12): s.plays.append(('END OF FILE',round(time.time()-s.t0,1))); s.play=None; break
            s.heard+=s.b.mem_read(s.rd(h+8)+at,n); at+=n
        s.w(h+16,at)
    def tick(s):
        s.eat(); s.record()
        s.now=time.time()-s.t0
        try:
            while True:
                if s.script is None: return
                if not hasattr(s,'due') or s.due is None: s.due=next(s.script)
                x=s.due
                if callable(x):
                    if not x(s): return
                elif isinstance(x,(int,float)):
                    if not hasattr(s,'until') or s.until is None: s.until=s.now+x
                    if s.now<s.until: return
                    s.until=None
                elif x[0]=='down': s.queue.append(KEY[x[1]]); s.down|=1<<KEY[x[1]]
                elif x[0]=='up': s.down&=~(1<<KEY[x[1]])
                elif x[0]=='snap': assert True; s.snap(x[1]); Sim.shots[x[1]].save(globals().get('shotdir','/tmp/bt/web/shots/')+'%s.png'%x[1])
                s.due=None
        except StopIteration: s.script=None; s.queue.append(KEY['END'])
    def h_mic(s,r,t):
        w=r[0]
        if w==2: return 1 if s.rec else 0
        if w==1:
            import sys; sys.path.insert(0,'/tmp/bt/win'); from ima import blocks
            assert not s.rd(0xF015B5F3,1); s.w(0xF015B5F3,3,1)
            s.rec=time.time(); s.recd=b'\0'*60+blocks(700,40); s.w(0xF00C7574,0xF0180000); s.w(0xF00C7578,0x1d80); s.w(0xF00C757C,30); s.recn=60; s.plays.append(('rec',round(time.time()-s.t0,1))); return 1
        s.plays.append(('rec off',round(time.time()-s.t0,1))); r=1 if s.rec else 0; s.rec=None; s.w(0xF015B5F3,0,1); return r
    def record(s):
        if not s.rec: return
        n=min(len(s.recd),60+int((time.time()-s.rec)*16000*256/505)//2*2)
        while s.recn<n:
            o=s.recn%(2*0x1d80); k=min(n-s.recn,2*0x1d80-o); s.b.mem_write(0xF0180000+o,s.recd[s.recn:s.recn+k]); s.recn+=k
        s.w(0xF00C757C,(s.recn//2)%0x1d80)
    def h_key(s,r,t): return s.queue.pop(0) if s.queue else -1
    def h_held(s,r,t): return s.down
def tap(k,gap=.25): return [('down',k),.09,('up',k),gap]
def until(f,sec=25):
    st={}
    def g(s):
        st.setdefault('t',s.now)
        if f(s): return True
        if s.now-st['t']>sec: s.snap('stuck'); Sim.shots['stuck'].save('/tmp/bt/web/shots/stuck.png'); raise Exception('waited too long, last texts %s'%s.log[-6:])
        return False
    return g
def play(port,steps,rate=0,app='/tmp/bt/web/out/WEB.APP',look=None):
    p=Phone(app,look or LOOKFILE,port,iter(steps),rate); p.run(''); return p
import glob
LOOKFILE='/tmp/KiraOS/card/APPS/LOOKS/SAKURA.LKS'
