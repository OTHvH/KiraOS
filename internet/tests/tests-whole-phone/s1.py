# plays a wave from memory with the phone's own play-from-memory function, for several format numbers
from full import *
import re
import math
FM=[int(x,0) for x in sys.argv[1:]] or [0x10]
p=phone()
L=p.m32(0xF008E47C+106*12+4); fs=[p.m32(L+4*i) for i in range(4)]; print('key list',[hex(x) for x in fs])
def ima(n,rate=16000,blk=256):
    spb=(blk-4)*2+1; d=b''.join(b'\0\0\x20\0'+bytes([0x17,0x9f]*((blk-4)//2)) for _ in range(n))
    h=b'WAVEfmt '+struct.pack('<IHHIIHHHH',20,0x11,1,rate,rate*blk//spb,blk,4,2,spb)+b'fact'+struct.pack('<II',4,spb*n)+b'data'+struct.pack('<I',len(d))+d
    return b'RIFF'+struct.pack('<I',len(h))+h
W=ima(200); D=0xE9000000; p.mu.mem_map(D,0x20000); p.mu.mem_write(D,W); print('wave',len(W))
S=D+0x1F000; p.mu.mem_write(S,b'\0\xbf'*8)
st={}; job=[]; ret=[]
def enter(q):
    if not job or 'r' in st: return
    st['r']=[q.r(i) for i in range(16)]; a,args=job.pop(0); sp=(st['r'][13]-0x100)&~7
    for i,v in enumerate(args[4:]): q.mu.mem_write(sp+4*i,struct.pack('<I',v))
    for i,v in enumerate(args[:4]): q.w(i,v)
    q.w(13,sp); q.w(14,S|1); q.w(15,a)
def back(q):
    ret.insert(0,q.r(0)); print('returned',hex(q.r(0)),flush=True); r=st['r']; 
    for i in range(15): q.w(i,r[i])
    q.w(15,r[15]|1)
    del st['r']
F=[x for x in fs if x][0]&~1
p.hook(F,enter); p.hook(S,back)
seen={}; top=[0]; last=[-1]
def rdh(mu,acc,a,n,v,_):
    pc=p.r(15)
    k=(pc,(a-D)//64) ; seen[k]=seen.get(k,0)+1
    top[0]=max(top[0],a-D)
    if (a-D)//256!=last[0]:
        last[0]=(a-D)//256; sp=p.r(13); st=[p.m32(sp+4*i) for i in range(100)]; print('    ',[hex(x) for x in st if x&1 and (0x10000000<=x<0x10480000 or 0xf0260000<=x<0xf03f0000)][:14])
        print('  reads',hex(a-D),n,'at',hex(pc),'lr',hex(p.r(14)),round(p.us/1e6,3),flush=True)
from unicorn import *
p.mu.hook_add(UC_HOOK_MEM_READ,rdh,begin=D,end=D+len(W))
def cb(q): print('CALLBACK',[hex(q.r(i)) for i in range(2)]); q.ret()
p.mu.mem_write(S+0x100,b'\x70\x47'*2); p.hook(S+0x100,cb)
for f in FM:
    print('== format',hex(f)); seen.clear()
    job.append((0x103cafac|1,[D,len(W),f,2,S+0x101,0x77,4,6]))
    try: p.press('up',2)
    except AssertionError as e: print(e); break
    print('state',p.mu.mem_read(0xF015B5F0,12).hex(),flush=True)

print('read up to',top)
