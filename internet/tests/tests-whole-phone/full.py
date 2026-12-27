"""The phone's WHOLE software in the simulator + a pretend radio and a pretend PC (or iPhone). Radio events are given
to the phone inside its own Bluetooth task, whenever that task looks at its timers.   full.py APPKEY LISTEN keys..."""
import sys,os,struct,threading
sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win','/tmp/bt/pan','/tmp/bt/web']; os.chdir('/tmp/b'); os.environ.setdefault('SDC','/tmp/v6/card/APPS')
from boot import *
import keys as K, bench; from PIL import Image
from winpc import PC as Win
X=0xE8000000
class Full(bench.Bench):
    def __init__(s,p,pc,devices):
        s.p=p; s.u=p.mu; s.v=0; s.log=[]; s.pc=pc; s.acl=0; s.ops=[]; s.R=threading.Semaphore(0); s.G=threading.Semaphore(0); s.req=None; s.saved=None; s.calls=0
        s.devices=devices; s.queue=[]; s.err=None; p.mu.mem_map(X,0x10000)
        for a,f in {0x10393b78:0,0x102646c8:0,0x10263ce8:0,0x1037e954:0,0x102a7e34:0,0x10387990:None}.items():
            p.hook(a,(lambda q:q.ret()) if f is None else (lambda q:q.ret(0)))
        p.hook(0x102590d8,s.enter)
        threading.Thread(target=s.work,daemon=True).start()
    def w(s,a,v,n=4):
        if a in(0xF008B1FC,0xF008BB78): return
        s.u.mem_write(a,(v&(1<<8*n)-1).to_bytes(n,'little'))
    def call(s,a,*args,limit=0): s.req=(a,args); s.G.release(); s.R.acquire(); return s.res
    def idle(s): s.req=None; s.G.release(); s.R.acquire()
    def enter(s,q):
        if s.saved is None: s.saved=[q.r(i) for i in range(15)]; s.res=0
        else: s.res=q.r(0); assert q.r(13)==s.saved[13]
        s.R.release(); s.G.acquire()
        if s.err: raise s.err
        if s.req is None:
            for i,v in enumerate(s.saved): q.w(i,v)
            s.saved=None; return
        a,args=s.req; s.calls+=1
        for i,v in enumerate(args): q.w(i,v)
        q.w(14,0x102590d9); q.w(15,a)
    def radio(s,op,p):
        s.ops.append(op)
        if op==0x0405 and p[:6]!=s.pc.MAC[::-1]: s.hev(0x0f,b'\0\x01\x05\x04'); s.soon=(s.p.us+5e6,p[:6]); return
        if op==0x0409: s.hev(0x0f,b'\0\x01'+struct.pack('<H',op)); s.addr=p[:6]; s.call(0x102ccbbd,0x0b,1); s.hev(3,b'\0\x0b\0'+p[:6]+b'\1\0'); return
        super().radio(op,p)
    def hev(s,c,d):
        if c==3 and d[0]==0: s.acl=1
        if c==5: s.acl=0; s.pc.q.clear(); s.pc.gone(); s.pc.initiator=0
        super().hev(c,d)
    def work(s):
        try:
            s.R.acquire(); s.soon=None; B=int.from_bytes(s.u.mem_read(0xf008b1fc,4),'little')
            s.boot(); s.u.mem_write(B+0x18,b'\1'); s.EV=X+0x8000
            for i in range(8):
                if not s.r(0xF01663B8+4*i): s.w(0xF01663B8+4*i,X+0x100)
            s.u.mem_write(0xF00DAC74,bytes.fromhex('0a1b2c3d4e5f')[::-1]); s.u.mem_write(0xF0166438,struct.pack('<H',len(s.devices))+b''.join(d[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0' for d in s.devices))
            for a in(0xF0166A88,0xF00DB124):
                if not s.r(a): s.w(a,a); s.w(a+4,a)
            CHM=s.call(0x10034edf,256,0,0,0); s.u.mem_write(CHM,bytes(256)); s.call(0x1035561d,CHM); s.call(0x102d9fe1); print('Bluetooth on, waits at',hex(s.r(0xF0166A70)),flush=True); s.ready=1
            while 1:
                s.idle()
                if s.soon and s.p.us>s.soon[0]: a=s.soon[1]; s.soon=None; s.hev(3,b'\4\x0b\0'+a+b'\1\0')
                for _ in range(30):
                    n=s.pump(); k=0
                    while s.acl:
                        d=s.acl_out()
                        if not d: break
                        k+=1; s.pc.recv(d)
                    s.pc.now=s.p.us/1000; s.pc.tick(s.p.us/1000); q,s.pc.q=s.pc.q,[]
                    for c,d in q:
                        if s.acl: k+=1; s.acl_in(c,d)
                    if not n and not k: break
        except BaseException as e: import traceback; traceback.print_exc(); s.err=RuntimeError('radio: %r'%e); s.req=None; s.G.release()
    ready=0
def phone(snap='page3.snap'):
    p=Phone(); fatal_hooks(p); p.dsp(); p.load(snap); p.down.clear(); K.sdattach(p)
    def fat(n):
        def h(q):
            sp=q.r(13); st=[q.m32(sp+4*i) for i in range(120)]; p.bad.append(n)
            print('**',n,[hex(q.r(i)) for i in range(4)],'lr',hex(q.r(14)),'sp',hex(sp)); print('   ',[hex(x) for x in st if x&1 and (0x10000000<=x<0x10480000 or 0xf0000000<=x<0xf03f0000)][:30],flush=True); q.mu.emu_stop()
        return h
    for a in(0x10029a40,0x10029a48,0x10395324): p.hook(a,fat('STOPS THE PHONE %x'%a))
    p.ims=[]
    def sec(t):
        e=p.us+t*1e6
        def cb(p):
            if p.us>=e or p.bad: raise StopIteration
        try: p.run(75,2.0,cb=cb)
        except StopIteration: pass
        assert not p.bad,p.bad
    def press(k,t=1): p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False); sec(t); p.ims.append(K.img(p)); print('  pressed',k,round(p.us/1e6,1),flush=True)
    p.sec=sec; p.press=press
    def out(f): c=min(5,len(p.ims)); o=Image.new('RGB',(380*c,324*((len(p.ims)+c-1)//c))); [o.paste(m,(380*(i%c),324*(i//c))) for i,m in enumerate(p.ims)]; o.save(f)
    p.out=out; return p
