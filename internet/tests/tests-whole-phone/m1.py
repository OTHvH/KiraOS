exec(open('/tmp/bt/win/s1.py').read().split("seen={}")[0])
P=D+0x1E000; p.mu.mem_write(P,'E:\\APPS\\VOICE.WAV\0'.encode('utf-16le'))
def stk(q,n=12):
    sp=q.r(13); v=[q.m32(sp+4*i) for i in range(140)]; return [hex(x) for x in v if x&1 and (0x10000000<=x<0x10480000 or 0xf0260000<=x<0xf03f0000)][:n]
w=lambda q:print('FS_WRITE h',hex(q.r(0)),'buf',hex(q.r(1)),'n',q.r(2),bytes(q.mu.mem_read(q.r(1),64)).hex(),'lr',hex(q.r(14)),stk(q),round(q.us/1e6,3),flush=True)
p.hook(0x10034598,w); p.hook(0x10034588,lambda q:0)
o=lambda q:print('FS_OPEN',hex(q.r(1)),bytes(q.mu.mem_read(q.r(0),50)).decode('utf-16le','replace').split('\0')[0],'lr',hex(q.r(14)),stk(q,8),flush=True)
p.hook(0x10036034,o)
def cb(q): print('CALLBACK',[hex(q.r(i)) for i in range(2)]); q.ret()
p.mu.mem_write(S+0x100,b'\x70\x47'*2); p.hook(S+0x100,cb)
p.mu.mem_write(0xF015B5F3,b'\0')
job.append((0x10036035,[P,0x20000])); 
p.press('up',.5); hh=ret[0]; job.append((0x1003603F,[hh])); p.press('up',.5)
job.append((0x103EFA61,[P,0x1A,3,S+0x101,0,0,0]))
p.press('up',3); print('state',p.mu.mem_read(0xF015B5F0,12).hex())
job.append((0x10407BED,[])); p.press('up',2); print('state',p.mu.mem_read(0xF015B5F0,12).hex())

R=0xf00c7548; print([hex(p.m32(R+4*i)) for i in range(24)])
