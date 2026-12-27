exec(open('/tmp/bt/win/s1.py').read().split("seen={}")[0])
from unicorn import *
R=0x10000; LEN=0x08000000
def wav(rate,bits=16): return b'RIFF'+struct.pack('<I',LEN-8)+b'WAVEfmt '+struct.pack('<IHHIIHH',16,1,1,rate,rate*bits//8,bits//8,bits)+b'data'+struct.pack('<I',LEN-44)
tot=[0,0]
def rdh(mu,acc,a,n,v,_): tot[0]=max(tot[0],a-D); tot[1]+=n
p.mu.hook_add(UC_HOOK_MEM_READ,rdh,begin=D,end=D+0x1EFFF)
def cb(q): print('CALLBACK',[hex(q.r(i)) for i in range(2)]); q.ret()
p.mu.mem_write(S+0x100,b'\x70\x47'*2); p.hook(S+0x100,cb)
def rh(q):
    h=q.r(0)
    if q.m32(h+8)==D and not tot[1]>2000: print('handle',hex(h),'len',hex(q.m32(h+12)),'pos',hex(q.m32(h+16)),'n',q.r(2))
p.hook(0x100303bc,rh)
opn=[]
p.mu.mem_write(D,wav(int(FM[0]))+bytes(R))
job.append((0x103cafac|1,[D,LEN,0x10,2,S+0x101,0x77,4,6]))
p.press('up',1.5); print('read',tot,'state',p.mu.mem_read(0xF015B5F0,12).hex())
m=p.mu.mem_read(0xF0080000,0x380000); w=struct.pack('<II',D,LEN); i=m.find(w); L=[]
while i>=0: L.append(hex(0xF0080000+i)); i=m.find(w,i+1)
print('data+len at',L)
h=[int(x,16)-8 for x in L]
for x in h: print(hex(x),[hex(p.m32(x+4*i)) for i in range(16)]); c=[hex(0xF0080000+k*4) for k,v in enumerate(struct.unpack('<%dI'%(len(m)//4),m)) if v==x]; print('  pointed from',c[:8])
