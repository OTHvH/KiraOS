# mk.py in.snap out.snap keys...: goes on from a snapshot and saves; pictures in out.png
import sys
from boot import *
import keys as K
from PIL import Image
if __name__=='__main__':
    p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); p.mu.mem_write(0xf0149fa8,b'\1'); p.mu.mem_write(0xf008b798,b'\0'); p.down.clear(); S=K.sdattach(p); ims=[]
    def sec(t):
        e=p.us+t*1e6
        def cb(p):
            if p.us>=e: raise StopIteration
        try: p.run(75,2.0,cb=cb)
        except StopIteration: pass
    inj=[0]; run=[0]
    def ij(q):
        if inj[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=inj[0]; inj[0]=0; q.w(0,0); q.w(15,a)
    p.hook(0x103083ac,ij); sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
    if 'screen_comes' in sy: p.hook(sy['screen_comes']&~1,lambda q:print('  screen',hex(q.r(0)),flush=True))
    p.mu.ctl_flush_tb()
    for k in sys.argv[3:]:
        if k[0]=='w': sec(float(k[1:]))
        elif k[0]=='H':        # held for some seconds: Hend,3
            k,_,t=k[1:].partition(','); p.key(K.KN[k],True); sec(float(t)); ims.append(K.img(p)); p.key(K.KN[k],False); sec(1)
        elif k[0]=='x':        # the phone runs this function of its own
            k,_,t=k.partition(','); inj[0]=int(k[1:],16); p.key(K.KN['side'],True); sec(.12); p.key(K.KN['side'],False); sec(float(t or 3))
        else:
            k,_,t=k.partition(','); p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False); sec(float(t or 1))
        print(k,hex(p.m32(0xf010a5cc)),flush=True); ims.append(K.img(p))
        a=np.asarray(ims[-1])[:,:240].astype(int); v=int(((a[...,2]>150)&(a[...,2]>a[...,1]+90)&(a[...,0]>a[...,1]+40)).sum()); w=int(((a[...,0]>240)&(abs(a[...,1]-72)<12)&(a[...,2]<16)).sum())
        if v>40 or w>40: print('   VIOLET',v,'ORANGE',w,'frame',len(ims)-1,flush=True)
    p.save(sys.argv[2]); c=min(5,len(ims)); o=Image.new('RGB',(c*380,(len(ims)+c-1)//c*324))
    for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
    o.save(sys.argv[2][:-5]+'.png')
    print('END',len(ims))
