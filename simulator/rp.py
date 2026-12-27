import sys
from boot import *
import keys as K
p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); p.down.clear(); K.sdattach(p)
alt=[0]
def ready(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
p.hook(sy['screen_comes']&~1,lambda q:print('  screen',hex(q.r(0)),flush=True)); p.hook(sy['key_hook']&~1,lambda q:print('  key',hex(p.m32(q.r(0)+8)),'front',p.m32(sy['in_front']),flush=True)); p.hook(0x1039c88c,lambda q:q.ret(0))     # nobody waits for the sound part
p.mu.ctl_flush_tb()
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
ims=[]
for k in sys.argv[3:]:
    k,_,t=k.partition(','); h=.12
    if k[0]=='H': k=k[1:]; h=.8
    a=p.us; print(k,flush=True); p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(float(t or .4)); ims.append(K.img(p)); print('->',hex(p.m32(0xf010a5cc)),round((p.us-a)/1e6,2))
    if p.us-a<1e5: print('DEAD'); break
c=min(5,len(ims)); from PIL import Image; o=Image.new('RGB',(c*380,(len(ims)+c-1)//c*324))
for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
o.save(sys.argv[2]+'.png'); print('END',len(ims))
