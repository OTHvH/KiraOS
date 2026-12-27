# tasks.py snap NAME...: where the phone's tasks wait
import struct,sys
from boot import *
p=Phone(); p.load(sys.argv[1])
def back(lo,hi):
    o=[]
    for a in range(lo,hi,4):
        w=p.m32(a)
        if w&1 and (0x10000000<=w<0x10480000 or 0xf0260000<=w<0xf03f0000):
            h=struct.unpack('<HH',bytes(p.mu.mem_read((w&~1)-4,4)))
            if (h[0]&0xf800)==0xf000 and (h[1]&0xc000)==0xc000 or (h[1]&0xff80)==0x4780: o.append(hex(w))
    return ' '.join(o[:60])
base=p.m32(0xf00903cc)
for t in range(1,110):
    h=p.m32(base+t*0x34+16)
    if not 0xf0000000<h<0xf0200000: continue
    n=bytes(p.mu.mem_read(h+16,8)).split(b'\0')[0].decode('latin')
    if n.strip() in sys.argv[2:]: print(n,hex(p.m32(h+0x2c)),back(p.m32(h+0x2c),p.m32(h+0x28)))
