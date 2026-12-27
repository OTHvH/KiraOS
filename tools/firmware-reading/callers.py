import struct,sys
from T import *
import numpy as np
def scan(tg):
    out=[]
    for b,B in((A,0x10251200),(F[:0x200000],0x10000000),(Z,0xf02650cc),(D,0xf025bcd4)):
        h=np.frombuffer(b[:len(b)&~1],'<u2').astype(np.int64)
        i=np.flatnonzero(((h[:-1]&0xf800)==0xf000)&(((h[1:]&0xd000)==0xd000)|((h[1:]&0xd001)==0xc000)))
        x=h[i];y=h[i+1]; S=x>>10&1; I1=1-((y>>13&1)^S); I2=1-((y>>11&1)^S)
        off=(S<<24)|(I1<<23)|(I2<<22)|((x&0x3ff)<<12)|((y&0x7ff)<<1); off=np.where(S==1,off-(1<<25),off)
        pc=B+i*2+4; blx=(y&0x1000)==0; t=np.where(blx,(pc&~3)+off,pc+off)&0xffffffff
        for v in tg: out+= [(int(B+i[k]*2),v,'x' if blx[k] else '') for k in np.flatnonzero(t==v)]
        w=np.frombuffer(b[:len(b)&~3],'<u4')
        for v in tg:
            for k in np.flatnonzero((w|1)==(v|1)): out.append((B+int(k)*4,v,'word'))
    return out
if __name__=='__main__':
    for a,t,k in scan([int(x,16) for x in sys.argv[1:]])[:60]: print('%x -> %x %s'%(a,t,k))
