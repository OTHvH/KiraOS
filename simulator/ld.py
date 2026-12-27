import sys; from boot import *
import keys as K,collections
for t in range(int(sys.argv[1])):
    p=Phone(); fatal_hooks(p); p.dsp(); p.load('h7.snap'); p.down.clear(); S=K.sdattach(p); st=[]
    for k in ('side','end','ok'):
        p.key(K.KN[k],True)
        for j in range(2):
            e=p.us+.6e6
            def cb(p):
                if p.us>=e: raise StopIteration
            try: p.run(20,2.0,cb=cb)
            except StopIteration: pass
            p.key(K.KN[k],False)
    bad=p.m32(0xf010a5cc)==0x6cf0; print(t,'STUCK' if bad else 'ok',hex(p.m32(0xf010a5cc)),p.gsta,sorted(p.pend),flush=True)
    if bad: p.save('st%s.snap'%sys.argv[2]); break
