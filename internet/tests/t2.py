import sys
from t_pan import *
World.limit=400000
M=Phone.MAC; code=lambda s:any('code' in t or 'off' in t or 'No paired' in t for t in s.log)
def hang(s): s.phone.hang(); return True
def drop(s):
    s.phone.open=0; s.b.hev(5,b'\0\x0b\0\x13'); s.b.ops.clear(); return True
def fix(**k):
    def f(s):
        s.phone.__dict__.update(k); return True
    return f
def noshare(p): p.share=0; return p
def wait_through(s): return any('4 = test' in x for x in s.log[-60:])
CUT=dict(cut=1)
def t(n):
    P=lambda **k:Phone(NOKIA,PAGES,v=1 if len(sys.argv)>2 else 0,**k)
    S='snap:'+n
    if n=='proxy': w=run(n,P(),[M],[wait_page,new,'4',wait_through,S,new,'2',wait_page,'BACK'])
    if n=='noshare': w=run(n,P(share=0) if 0 else noshare(P()),[M],[wait_page,new,'4',wait_through,S,new,'2',wait_page,'BACK'])
    if n=='away': w=run(n,P(),[PC,M],[code,S,'BACK'],near=False)
    if n=='nohot': p=P(psm_ok=0); w=run(n,p,[M],[code,S,new,fix(psm_ok=1),'OK',wait_page,new,'BACK'])
    if n=='setup': w=run(n,P(setup=1),[M],[code,S,'BACK'])
    if n=='lossy': w=run(n,P(lose=.2),[M],[wait_page,S,new,'2',wait_page,'BACK'])
    if n=='hang': w=run(n,P(),[M],[wait_page,new,hang,code,S,new,'OK',wait_page,'BACK'])
    if n=='drop': w=run(n,P(),[M],[wait_page,new,drop,code,S,new,'OK',wait_page,'BACK'])
    if n=='dropearly': w=run(n,P(**CUT),[M],[6000,drop,code,S,new,fix(cut=0),'OK',wait_page,'BACK'])
    if n=='off': w=run(n,P(),[M],[code,S,'BACK'],bt=0)
    if n=='none': w=run(n,P(),[],[code,S,'BACK'])
    if n=='dns': w=run(n,P(dns_ok=0),[M],[wait_page,S,'BACK'])
    if n=='dead': w=run(n,P(**CUT),[M],[wait_page,S,'BACK'])
    if n=='endlink': w=run(n,P(),[PC,M],[1000,'END'])
    if n=='endpage': w=run(n,P(**CUT),[M],[3000,'END'])
    if n=='smallpieces': w=run(n,P(mss=100,compress=0),[M],[wait_page,new,'2',wait_page,S,'BACK'])
    if n=='twice':
        w=run(n,P(),[M],[wait_page,new,'END']); a=w.block
        w.block=(a[0],a[1]); w.script=[wait_page,S,'BACK']; w.log.clear(); w.u.mem_write(AREA,b'\0'*0x5000); w.u.mem_write(AREA,open(APP,'rb').read()[2048:]); hp=w.b.heap
        w.run([]); print('  second time: closed',w.left,'new memory asked:',w.b.heap-hp)
    # afterwards: the Bluetooth side must be quiet
    b=w.b; q=w.block and b.r(w.block[0]+16+0,4); 
    if w.block:
        o=w.block[0]; print('  after closing: alive',b.r(o+8),'state',b.r(o+20),'ticking',b.r(o+28),'lost',b.r(o+32))
        for i in range(400): w.now+=100; w.step()
        print('  40 s later ok, radio',[hex(x) for x in b.ops][-3:])
t(sys.argv[1])
