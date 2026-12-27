import sys,struct
from winpc import PC; from bench import Bench
class App:
    got=b''
    def opened(s,p): pass
    def data(s,p,b): s.got+=b; print('   PC got',b.hex())
    def closed(s,p): print('   PC: closed')
b=Bench(int(sys.argv[1]) if len(sys.argv)>1 else 0); b.stub(0xf025dd62,lambda r:0); b.stub(0x102eb3c8,lambda r:0); b.boot()
b.stub(0xf025dd62,lambda r:0)
for i in range(8): b.w(0xF01663B8+4*i,0xF0007400)
b.w(0xF0007018,1,1); b.u.mem_write(0xF0166438,struct.pack('<H',1)+PC.MAC[::-1]+b'\1'+b'\7'*16+b'\x10\1\0\0')
print('rf init',b.call(0x102cf521)); CH=0xF0021000
for a in(0xF0166A88,0xF00DB124):
    if not b.r(a): b.w(a,a); b.w(a+4,a)
b.call(0x1035561d,CH); b.call(0x102d9fe1); ch=b.r(0xF0166A70); num=b.r(0xF0166A66,1); print('listening',hex(ch),num)
own=[]; b.stub(0x102d30dc,lambda r:own.append(r) or print('ask user',[hex(x) for x in r]) or 0)
pc=PC(App())
def run(n=20):
    for _ in range(n):
        b.ticks+=3277; b.timers(); k=b.pump()
        while 1:
            d=b.acl_out()
            if not d: break
            k+=1; pc.recv(d)
        q,pc.q=pc.q,[]
        for c,d in q: k+=1; b.acl_in(c,d)
        if b.log: print('     ',b.log[-6:]); b.log.clear()
import subprocess
lb=open('/tmp/bt/web/out/link.bin','rb').read(); lb+=b'\0'*(-len(lb)%4); L=0xF0030000; AREA=0xF0040000; ent=int([l.split()[0] for l in subprocess.check_output(['arm-none-eabi-nm','/tmp/bt/web/out/link.elf'],text=True).splitlines() if l.endswith(' event')][0],16)
u=b.u; u.mem_write(L,lb); u.mem_write(AREA,b'0123456789abcdef'); u.mem_write(L+44,b'0123456789abcdef')
b.w(L+4,ent); b.w(L+36,0xF0041000); b.w(L+40,AREA); b.w(L+8,1); b.w(ch+8,L+ent|1)
_o=run
def run(n=20):
    for _ in range(n): b.w(L+12,b.ticks); _o(1)
# Windows calls
b.addr=PC.MAC[::-1]; b.hev(4,b.addr+b'\x0c\1\x2a'+b'\1'); b.pump(); b.call(0x102ccbbd,0x0b,1); b.hev(3,b'\0\x0b\0'+b.addr+b'\1\0'); run(3)
pc.call(num); run(20)
print('---'); [b.r(0xF00E1528)]; run(int(sys.argv[2]) if len(sys.argv)>2 else 100)
