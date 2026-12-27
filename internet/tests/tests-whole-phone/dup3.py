src=open('/tmp/bt/win/dup.py').read()
src=src.replace("order=os","""
def stk(q,n=14):
    sp=q.r(13); v=[q.m32(sp+4*i) for i in range(90)]; return [hex(x) for x in v if x&1 and (0x10000000<=x<0x10480000 or 0xf0260000<=x<0xf03f0000)][:n]
def snd(q):
    m=q.r(1); i=q.r(0)
    try: b=q.mu.mem_read(m,16)
    except: return
    t=struct.unpack_from('<HHHHI',b); 
    if any(x in(0x457a,0x4572,0x5054,0x504c,0x51bd) for x in (t[3],t[2],t[1])): print('SEND',[hex(x) for x in t],'lr',hex(q.r(14)),stk(q),flush=True)
for a in(0x10034ede,): pass
def cons(q):
    if q.r(0)==0x28 or q.r(0)<0x20: pass
p.hook(0x10037990,lambda q:0)
p.hook(0x1003477a,snd)
def rdh2(mu,acc,a,n,v,_):
    if first[0] is None: first[0]=1; print('FIRST READ pc',hex(p.r(15)),'lr',hex(p.r(14)),stk(p,24),flush=True)
p.mu.hook_add(UC_HOOK_MEM_READ,rdh2,begin=D,end=D+0x100)
order=os""")
exec(src)
