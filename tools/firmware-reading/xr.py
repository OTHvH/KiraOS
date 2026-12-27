import sys,struct
from capstone import *
F=[('fw',open('/tmp/fw/fw.bin','rb').read()[:0x19f574],0x10000000),('al',open('/tmp/fw/alice_raw.bin','rb').read(),0x10251200),('z',open('/tmp/fw/zimage.bin','rb').read(),0xF02650CC),('d',open('/tmp/b/data0.bin','rb').read(),0xF025BCD4),('ir',open('/tmp/fw/iram.bin','rb').read(),0x70000000),('vec',open('/tmp/fw/vec.bin','rb').read(),0x200)]
def bl(d,b):
    # all thumb BL/BLX targets, quickly
    n=len(d)//2; h=struct.unpack('<%dH'%n,d[:2*n])
    for i in range(n-1):
        a=h[i]
        if a>>11==0x1e:
            c=h[i+1]
            if c>>14==3 and c&0x1000 or c>>14==3:
                off=((a&0x7ff)<<12|(c&0x7ff)<<1); 
                if off&0x400000: off-=0x800000
                p=b+2*i; t=(p+4+off)&0xffffffff
                if not c&0x1000: t&=~3
                yield p,t
def refs(t):
    for n,d,b in F:
        for p,x in bl(d,b):
            if x in t: print(n,'bl',hex(p),'->',hex(x))
        for v in t:
            for w in(v,v|1):
                i=d.find(struct.pack('<I',w))
                while i>=0:
                    print(n,'word',hex(b+i),hex(w)); i=d.find(struct.pack('<I',w),i+1)
if __name__=='__main__': refs({int(x,16) for x in sys.argv[1:]})
