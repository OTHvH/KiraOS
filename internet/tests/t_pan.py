"""IPHONE.APP in an ARM emulator + the phone's own Bluetooth code in a second one + a pretend iPhone."""
import sys,struct,ctypes,tempfile
sys.path[:0]=['/tmp/pylib','/tmp/bt/web','/tmp/ipt']
import appsim; from appsim import *; from bench import Bench; from iphone_sim import Phone
NOKIA=bytes.fromhex('0a1b2c3d4e5f'); PC=bytes.fromhex('998877665544')
class World(Sim):
    def __init__(s,app,look,phone,devices,script,near=True,refuse=0,bt=1):
        super().__init__(app,tempfile.mkdtemp(),look); s.phone=phone; s.script=script; s.due=s.until=None; s.queue=[]; s.now=0; s.near=near
        class B(Bench):
            tps=32.768
            def radio(b,op,p):
                if phone.v>1: print('  %6d radio %04x %s'%(s.now,op,p.hex()))
                if op==0x0405 and (not s.near or p[:6]!=phone.MAC[::-1]):
                    b.hev(0x0f,b'\0\x01'+struct.pack('<H',op)); b.soon=(s.now+5000,3,b'\4'+b'\x0b\0'+p[:6]+b'\1\0'); return
                if op==0x0406: s.log.append('phone drops the link'); s.dropped=1
                if op==0x0405: s.dropped=0
                b.ops.append(op); super().radio(op,p)
        b=s.b=B(0); b.soon=None; b.ops=[]; b.boot(); u=s.u
        for i in range(8): b.w(0xF01663B8+4*i,0xF0007400)
        keepa=bytes(u.mem_read(0x7000A000,0x6000)); k7=bytes(b.u.mem_read(0x70000000,0x10000)); kf=bytes(b.u.mem_read(0xF0000000,0x400000)); u.mem_unmap(0x7000A000,0x6000); b.u.mem_unmap(0x70000000,0x10000); b.u.mem_unmap(0xF0000000,0x400000)
        s.m1=ctypes.create_string_buffer(0x11000); s.m2=ctypes.create_string_buffer(0x401000); al=lambda m:(ctypes.addressof(m)+4095)&~4095
        for q in(u,b.u): q.mem_map_ptr(0x70000000,0x10000,UC_PROT_ALL,al(s.m1)); q.mem_map_ptr(0xF0000000,0x400000,UC_PROT_ALL,al(s.m2))
        b.u.mem_write(0x70000000,k7); b.u.mem_write(0x7000A000,keepa); b.u.mem_write(0xF0000000,kf)
        u.mmio_map(0xA0180000,0x1000,lambda u,o,n,_:int(b.ticks)&0xffffffff if o==0x104 else 0,None,lambda *a:None,None); u.mem_map(0xA0530000,0x1000)
        u.mem_map(0x10000000,0x800000); u.mem_write(0x10034EDE,b'\x70\x47'); [u.mem_write(a,b'\x70\x47') for a in(0x10394C1C,0x10034F1E,0x100352D4,0x103A5C10)]; u.hook_add(UC_HOOK_CODE,s.newmsg,begin=0x10034F1E,end=0x10034F1E); u.hook_add(UC_HOOK_CODE,s.sendmsg,begin=0x100352D4,end=0x100352D4)
        u.hook_add(UC_HOOK_CODE,s.getmem,begin=0x10034EDE,end=0x10034EDE); u.hook_add(UC_HOOK_CODE,s.timer,begin=0x10394C1C,end=0x10394C1C)
        u.reg_write(UC_ARM_REG_CPSR,0x1F); s.block=None; b.u.mem_write(0xF00DAC74,NOKIA[::-1]); b.u.mem_write(0xF0166438,struct.pack('<H',len(devices))+b''.join(d[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0' for d in devices))
        b.u.mem_write(0xF00D0000,b'')
        b.w(0xF0007018,int(bool(bt)),1)
        s.quietcalls=0; s.off=False; s.told=set()
    def wr(s,u,t,a,n,v,_):
        if s.block and s.block[0]<=a<s.block[0]+s.block[1] or a==0xA0530004 or 0xF000A800<=a<0xF000A810 or s.timerwrite(a): return
        super().wr(u,t,a,n,v,_)
    def timerwrite(s,a): return a in(0xF00DB0D8,0xF00DB0DC) or a==s.b.r(0xF00DB0DC)      # the list's ends, or the last timer in it
    def getmem(s,u,*_): n=u.reg_read(UC_ARM_REG_R0); assert n<=2048; s.block=(s.b.alloc([n]),n); u.reg_write(UC_ARM_REG_R0,s.block[0])
    def timer(s,u,*_): raise RuntimeError('start_timer called by the app: this restarts the phone')
    def newmsg(s,u,*_):
        assert not u.reg_read(UC_ARM_REG_CPSR)&0xC0,'interrupts off'; assert u.reg_read(UC_ARM_REG_R0)==0x91; u.reg_write(UC_ARM_REG_R0,0xF000A800); s.own_block=1
    def sendmsg(s,u,*_):
        assert not u.reg_read(UC_ARM_REG_CPSR)&0xC0,'interrupts off'; a=u.reg_read(UC_ARM_REG_R0); assert struct.unpack('<8H',bytes(u.mem_read(a,16)))==(0x91,0xCA,0x9F,0x3EDF,0,0,0,0)
    def h_ms(s,r,t): return int(s.now)
    def h_random(s,r,t): return 0x12345678
    def h_key(s,r,t): return s.queue.pop(0) if s.queue else -1
    def h_wait(s,r,t):
        s.now+=max(r[0],1); s.n=getattr(s,"n",0)+1; (s.n%50==0) and s.now>s.limit and s.over(); s.step(); s.act()
    limit=150000
    def over(s): raise RuntimeError('too long')
    def step(s):
        b=s.b; b.ticks=100000+int(s.now*32.768); b.timers(); p=s.phone
        if b.soon and s.now>b.soon[0]: x=b.soon; b.soon=None; b.hev(x[1],x[2])
        for _ in range(30):
            n=b.pump(); k=0
            if 3 in b.told if hasattr(b,'told') else 0x0405 in b.ops and not getattr(s,'dropped',0):
                while 1:
                    d=b.acl_out()
                    if not d: break
                    k+=1; p.recv(d)
                p.tick(s.now); q,p.q=p.q,[]
                for c,d in q: k+=1; b.acl_in(c,d)
            if not n and not k: break
    def act(s):
        while s.script:
            x=s.script[0]
            if callable(x):
                if not x(s): return
            elif isinstance(x,(int,float)):
                if s.until is None: s.until=s.now+x
                if s.now<s.until: return
                s.until=None
            elif x.startswith('snap:'): s.snap(x[5:]); Sim.shots[x[5:]].save('/tmp/bt/pan/shots/%s.png'%x[5:])
            else: s.queue.append(KEY[x])
            s.script.pop(0)
def http(body,ct='text/html'): return b'HTTP/1.1 200 OK\r\nContent-Type: '+ct.encode()+b'\r\nServer: x\r\n\r\n'+body
ex=http(b'<!doctype html><html><head><title>Example Domain</title><meta charset="utf-8"><style type="text/css">body {background:#eee}</style></head><body><div><h1>Example Domain</h1><p>This domain is for use in documentation examples without needing permission. Avoid use in operations.</p><p><a href="https://iana.org/domains/example">Learn more</a></p></div></body></html>')
news=http(b'<html><head><title>68k.news</title></head><body><center><h1>68k.news: Headlines</h1></center>'+b''.join(b'<h3><font size="5"><a href="article.php?loc=%d">Headline number %d &amp; what it\xe2\x80\x99s about</a></font></h3><small>A paper, %d hours ago</small><p>'%(i,i,i) for i in range(60))+b'</body></html>')
PAGES={'example.com':ex,'68k.news':news,'frogfind.com':http(b'<h1>FrogFind!</h1><p>Leap to: search')}
def wait_page(s): return any('Pages:' in t for t in s.log[-60:])
def new(s): s.log.clear(); return True
import glob,os; os.makedirs('/tmp/bt/pan/shots',exist_ok=True)
APP='/tmp/IPHONE.APP'
def run(name,phone,devices,script,**k):
    print('==',name); w=World(APP,LOOK,phone,devices,script,**k)
    try: w.run([])
    except BaseException as e: print('  FAILED',type(e).__name__,e,'time',w.now); print(w.log[-12:]); raise
    b=w.b; print('  app closed itself:',w.left,' stack',w.stack,' time %.0f s'%(w.now/1000),' radio commands',[hex(x) for x in b.ops],' biggest message sent',phone.maxdata); return w
LOOK='/tmp/KiraOS/card/APPS/LOOKS/SAKURA.LKS'
