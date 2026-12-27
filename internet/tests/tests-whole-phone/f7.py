import sys; sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win']; import webdir
from full import *
src=open('/tmp/bt/pan/t_pan.py').read()
from iphone_sim import Phone as Ip
exec(src[src.index('def http('):src.index('def wait_page')])
class I(Ip):
    initiator=0
    def gone(s): s.open=0; s.q=[]
p=phone(); pc=I(bytes.fromhex('0a1b2c3d4e5f'),PAGES,v=1); p.CARD=1; s=Full(p,pc,[Win.MAC,I.MAC] if len(sys.argv)>1 else [I.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
p.hook(sy['app_area'],lambda q:(q.r(14)>>16==0xf03d) and print('entry',round(q.us/1e6,2),hex(q.r(14)),flush=True))
import boot
p.hook(0xf03d9d0c,lambda q:print('RETURN',round(q.us/1e6,2),flush=True))
p.hook(0xf03d8000+0,lambda q:None)
p.mu.ctl_flush_tb()
dv=[Win.MAC,I.MAC] if len(sys.argv)>1 else [I.MAC]; p.mu.mem_write(0xF0166438,struct.pack('<H',len(dv))+b''.join(d[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0' for d in dv))
def info():
    print('ops',[hex(x) for x in s.ops],'err',s.err,'calls',s.calls,'acl',s.acl,'soon',s.soon,'timers',hex(p.m32(0xf00db0d8)),hex(p.m32(0xf00db0dc)))
    for i in range(9):
        q=p.m32(0xF00DF07C+4*i)
        if q: print('svc',i,hex(q))
    m=bytes(p.mu.mem_read(0xF0000000,0x400000)); j=m.find(struct.pack('<I',0x5042494E))
    while j>=0:
        if j%4==0: print('pipe',hex(j),[hex(x) for x in struct.unpack_from('<9I',m,j)])
        j=m.find(struct.pack('<I',0x5042494E),j+1)
ram=bytes(p.mu.mem_read(0xF0000000,0x400000)); i=ram.find(b'IPHONE  APP'); 
while i>=0: print('cached entry',hex(i),struct.unpack_from('<I',ram,i+28)); p.mu.mem_write(0xF0000000+i+28,struct.pack('<I',13700)) if struct.unpack_from('<I',ram,i+28)[0]==12980 else None; i=ram.find(b'IPHONE  APP',i+1)
try:
    p.press('4',3); p.press('ok',2); p.press('back',14)

    p.press('ok',1); p.sec(6); info(); p.ims.append(K.img(p)); p.press('2',8); p.press('down',1); info(); p.press('end',4); info()
finally: p.out('/tmp/bt/f2b.png')
