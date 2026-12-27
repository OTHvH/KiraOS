# all addresses that the program itself loads from its constants (PC-relative loads), in a range
from T import *
import numpy as np,collections,sys
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
C=collections.defaultdict(list)
for b,B in((A,0x10251200),(F[:0x200000],0x10000000),(Z,0xf02650cc),(D,0xf025bcd4)):
    h=np.frombuffer(b[:len(b)&~1],'<u2')
    i=np.flatnonzero((h&0xf800)==0x4800); pc=B+i*2; t=((pc+4)&~3)+(h[i]&0xff).astype(np.int64)*4
    for p,q in zip(pc,t):
        v=u32(int(q)) if B<=q<B+len(b)-4 else 0
        if lo<=v<hi: C[v].append(int(p))
for v in sorted(C): print('%x n%d %s'%(v,len(C[v]),' '.join('%x'%x for x in C[v][:200])))
