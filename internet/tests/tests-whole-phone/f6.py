from full import *
src=open('/tmp/bt/pan/t_pan.py').read()
from iphone_sim import Phone as Ip
exec(src[src.index('def http('):src.index('def wait_page')])
class I(Ip):
    initiator=0
    def gone(s): s.open=0; s.q=[]
p=phone(); pc=I(bytes.fromhex('0a1b2c3d4e5f'),PAGES,v=1); s=Full(p,pc,[Win.MAC,I.MAC] if len(sys.argv)>1 else [I.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
for n,a in (('entry',sy['app_area']),('run_app',sy['run_app']&~1),('getmem',0x10034ede),('newmsg',0x10034f1e),('send',0x100352d4)):
    p.hook(a,lambda q,n=n:(n in('entry','run_app') or (q.r(14)>>20)==0xf03) and print(n,hex(q.r(0)),hex(q.r(14)),flush=True))
tr=[]; on=[0]
def arm(q): on[0]=1
p.hook(sy['app_area']+0x76,arm)
def blk(u,a,n,_):
    if on[0] and len(tr)<260 and a!=0xf03e9914 and (0xf03d8000<=a<0xf03ef000): tr.append(a)
p.mu.hook_add(UC_HOOK_BLOCK,blk)
p.mu.ctl_flush_tb()
try: p.press('4',.4); p.sec(1); p.ims.append(K.img(p)); p.sec(1.5); p.ims.append(K.img(p)); p.sec(8); p.ims.append(K.img(p)); 
finally: print(hex(sy['app_area']),' '.join(hex(x)[2:] for x in tr))
