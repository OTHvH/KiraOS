import sys,os
from boot import *
import keys as K
from PIL import Image
p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); p.down.clear(); S=K.sdattach(p); ims=[]
def ws(a,n=120):
    o=''
    if not 0x10000000<=a<0xf0400000: return hex(a)
    while len(o)<n:
        c=p.m16(a) if hasattr(p,'m16') else int.from_bytes(p.mu.mem_read(a,2),'little')
        if not c: break
        o+=chr(c) if c<0xd800 else '?'; a+=2
    return o
cnt=[0]
def h(name,args):
    def f(q):
        cnt[0]+=1
        if cnt[0]<260: print(' ',round(q.us/1e6,2),name,*[ws(q.r(i)) if t=='s' else hex(q.r(i)) for i,t in enumerate(args)],'lr',hex(q.r(14)),flush=True)
    return f
for a,n,s in ((0xF0260070,'FINDFIRST','sxxx'),(0x10036034,'OPEN','sx'),(0x10034598,'WRITE','xxx')): p.hook(a,h(n,s))
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
def st(q): return 'state',p.m32(0xf00f1c58+0x18)&0xffff,repr(ws(0xf00f1c74)),'flag',q.mu.mem_read(0xf00f02a4,2).hex()
p.hook(sy['screen_comes']&~1,lambda q:print('  screen',hex(q.r(0)),*st(q),flush=True))
for a,n in ((0x103d1e7c,'SCANSTART'),(0x103b3338,'MUSIC'),(0x103b333e,'MUSIC returns'),(0x103cb880,'STEP'),(0x1038d5e0,'STOP?')):
    p.hook(a,(lambda n:lambda q:print('  ',round(q.us/1e6,3),n,*st(q),'lr',hex(q.r(14)),flush=True))(n))
if os.environ.get('POKE'): p.mu.mem_write(0xf00f02a4,b'\1')
p.mu.ctl_flush_tb()
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
for k in sys.argv[3:]:
    k,_,t=k.partition(','); print(k,flush=True); p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False); sec(float(t or 1)); print('->',hex(p.m32(0xf010a5cc))); ims.append(K.img(p))
p.save(sys.argv[2]); c=min(5,len(ims)); o=Image.new('RGB',(c*380,(len(ims)+c-1)//c*324))
for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
o.save(sys.argv[2][:-5]+'.png'); print('END',len(ims))
