from full import *
src=open('/tmp/bt/pan/t_pan.py').read()
from iphone_sim import Phone as Ip
exec(src[src.index('def http('):src.index('def wait_page')])
class I(Ip):
    initiator=0
    def gone(s): s.open=0; s.q=[]
p=phone(); pc=I(bytes.fromhex('0a1b2c3d4e5f'),PAGES,v=1); s=Full(p,pc,[Win.MAC,I.MAC] if len(sys.argv)>1 else [I.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
p.mu.mem_write(0xF0166438,struct.pack('<H',len(s.devices))+b''.join(d[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0' for d in s.devices))
try: p.press('4',.4); p.sec(1); p.ims.append(K.img(p)); p.sec(1.5); p.ims.append(K.img(p)); p.sec(8); p.ims.append(K.img(p)); p.press('1',5); p.press('down',1); p.press('end',4); p.press('ok',2)
finally: p.out('/tmp/bt/f2b.png')
