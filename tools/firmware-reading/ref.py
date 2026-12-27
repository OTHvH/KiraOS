import sys
from T import *
def fs(s):
    n=s.encode('utf-16le'); out=[]
    for b,B in((A,0x10251200),(F[:0x200000],0x10000000),(Z,0xf02650cc),(D,0xf025bcd4)):
        i=b.find(n)
        while i>=0: out.append(B+i); i=b.find(n,i+1)
    return out
def lit(v):
    n=struct.pack('<I',v); out=[]
    for b,B in((A,0x10251200),(F[:0x200000],0x10000000),(Z,0xf02650cc),(D,0xf025bcd4)):
        i=b.find(n)
        while i>=0:
            if (B+i)%4==0: out.append(B+i)
            i=b.find(n,i+1)
    return out
if __name__=='__main__':
    for s in sys.argv[1:]:
        for a in fs(s): print(repr(s),hex(a),[hex(x) for x in lit(a)][:8])
