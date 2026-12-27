# bt.py snap: registers and return addresses of what runs
import sys,struct
from boot import *
p=Phone(); p.load(sys.argv[1]); print(' '.join(hex(p.r(i)) for i in range(16)))
sp=p.r(13); o=[]
for i in range(0,700,4):
    w=p.m32(sp+i)
    if w&1 and (0x10000000<=w<0x10480000 or 0xf0260000<=w<0xf03f0000 or 0x70000000<=w<0x70010000):
        try: h=struct.unpack('<HH',bytes(p.mu.mem_read((w&~1)-4,4)))
        except Exception: continue
        if (h[0]&0xf800)==0xf000 and (h[1]&0xc000)==0xc000 or (h[1]&0xff80)==0x4780: o.append(hex(w))
print(' '.join(o[:40]))
