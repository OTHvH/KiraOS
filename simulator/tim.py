import sys; sys.path.insert(0,'/tmp/b')
from boot import *
import keys as K
p=Phone(); fatal_hooks(p); p.dsp(); p.load(__import__('os').environ.get('SNAP','/tmp/b/set.snap')); p.down.clear(); S=K.sdattach(p)
def stk(q):
    sp=q.r(13); return [hex(q.m32(sp+4*i)) for i in range(110) if q.m32(sp+4*i)&1 and (0x10005000<q.m32(sp+4*i)<0x10800000 or 0xf0260000<q.m32(sp+4*i)<0xf03d8000)][:16]
def h(q): print('  %.3f SET'%(q.us/1e6),bytes(q.mu.mem_read(q.r(0),7)).hex(' '),hex(q.r(14)),stk(q))
p.hook(0x10032d98,h)
def al(q): print('  %.3f ALARM'%(q.us/1e6),bytes(q.mu.mem_read(q.r(0),7)).hex(' '),stk(q)[:6])
p.hook(0x100176c8,al)
p.mu.ctl_flush_tb()
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(60,2.0,cb=cb)
    except StopIteration: pass
ims=[]
for k in sys.argv[1:]:
    k,_,t=k.partition(','); print('KEY',k); p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False); sec(float(t or 1)); ims.append(K.img(p))
from PIL import Image
o=Image.new('RGB',(380*5,324*((len(ims)+4)//5)))
for i,m in enumerate(ims): o.paste(m,(i%5*380,i//5*324))
o.save(__import__('os').environ.get('OUTP','/tmp/b/tim.png'))
