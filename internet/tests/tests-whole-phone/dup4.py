"""record and play from memory at once: what does the phone's own software do?"""
exec(open('/tmp/bt/win/s1.py').read().split("seen={}")[0])
from unicorn import *
R=0x10000; LEN=0x08000000
def wav(rate,bits=16,ch=int(os.environ.get("CH","1"))): rate=int(os.environ.get("RATE","16000")); return b"RIFF"+struct.pack("<I",LEN-8)+b"WAVEfmt "+struct.pack("<IHHIIHH",16,1,ch,rate,rate*ch*2,2*ch,16)+b"data"+struct.pack("<I",LEN-44)
tot=[0,0]; first=[None]
def rdh(mu,acc,a,n,v,_):
    if a<D+R: tot[0]=max(tot[0],a-D); tot[1]+=n
p.mu.hook_add(UC_HOOK_MEM_READ,rdh,begin=D,end=D+0x1DFFF)
P=D+0x1E000; p.mu.mem_write(P,'E:\\APPS\\VOICE.WAV\0'.encode('utf-16le'))
def cb(q): print('CALLBACK',[hex(q.r(i)) for i in range(2)],hex(q.r(14)),round(q.us/1e6,2),flush=True); q.ret()
p.mu.mem_write(S+0x100,b'\x70\x47'*2); p.hook(S+0x100,cb)
def msg(q):
    if q.r(0) in(0xc0,0xc1): print('MSG',hex(q.r(1)),'lr',hex(q.r(14)),round(q.us/1e6,2),flush=True)
p.hook(0x103a5bb8,msg)
p.hook(0x10034598,lambda q:print('WRITE',q.r(2),round(q.us/1e6,2),flush=True))
st8=lambda:p.mu.mem_read(0xF015B5F0,12).hex()
p.mu.mem_write(D,wav(16000)+bytes(R))
order=os.environ.get('ORDER','rp')
p.mu.mem_write(0xF015B5F3,b'\0'); job.append((0x10036035,[P,0x20000])); p.press('up',.5); hh=ret[0]; job.append((0x1003603F,[hh])); p.press('up',.5)
def rec(): job.append((0x103EFA61,[P,0x1A,3,S+0x101,0,0,0]))
def play(): job.append((0x103cafac|1,[D,LEN,0x10,2,S+0x101,0x77,4,6]))
for i,c in enumerate(order):
    if i: p.mu.mem_write(0xF015B5F3,b'\0')
    print('==',c); (rec if c=='r' else play)(); p.press('up',2)
    A=0xF00C7548; print('state',st8(),'read',tot,'ring',[hex(p.m32(A+4*i)) for i in range(16)],flush=True)
for i in range(4): p.sec(.5); print('read',tot,'ring at',hex(p.m32(0xF00C757C)),st8(),flush=True)
