# perm.py SECS IMAGE [out.snap]: the phone starts by itself from the storage in IMAGE (no computer), as after pressing its key
# KEY=0: not started with the red key; CHG=1: a charger is in; NOCARD=1; FILM=file: pictures of the start
import faulthandler,sys,os; faulthandler.dump_traceback_later(int(os.environ.get("MAXT","118")),exit=True)
os.environ['FWBIN']=sys.argv[2]
from boot import *
import sd,keys as K
p=Phone(); fatal_hooks(p); p.dsp()
if not os.environ.get('NOCARD'): S=sd.SD(p,os.environ.get('SDC','/tmp/v6/card/APPS'),total=2200000,frag=False)
im=open(sys.argv[2],'rb').read().ljust(0x400000,b'\xff'); p.iram[:]=os.urandom(0x10000); p.ram[:]=os.urandom(0x400000)
# what the boot ROM does: BL1 to 70006600, a block of numbers with the first sectors, a jump
b=bytearray(im[0x800:0x800+0x1c9c])
for a,v in((0x70006d34,b'\x01\x20\x70\x47'),(0x70006f00,b'\x00\x20\xc0\x46'),(0x70006d22,b'\xc0\x46\xc0\x46')): b[a-0x70006600:a-0x70006600+len(v)]=v   # the checks by the boot ROM's own code are left out
p.iram[0x6600:0x6600+len(b)]=b; g=bytearray(0x900); g[8:0x808]=im[:0x800]; g[0x8a8:0x8ac]=b'\2\0\0\0'; p.iram[0xc000:0xc900]=g
p.regs[0xa0510000]=2; p.set_swap(0); p.w(4,0x7000c000); p.w(13,0x7000bff0); p.w(15,0x700067bc)
p.mu.mem_unmap(0xF0000000,0x400000); early=collections.Counter()
def er(u,o,sz,b): early['read',hex(0xF0000000+o),hex(p.r(15))]+=1; return p.rng.getrandbits(8*sz)
def ew(u,o,sz,v,b): early['write',hex(0xF0000000+o),hex(p.r(15))]+=1
p.mu.mmio_map(0xF0000000,0x400000,er,0,ew,0)
def alias(a,v):
    if v&1: p.mapf0=True; p.mu.emu_stop()
    return True
p.wh[0xa0531000]=alias
p.mu.mmio_map(0x10800000,0x20000000-0x10800000,lambda u,o,sz,b:0x0d,0,lambda u,o,sz,v,b:None,0)
if os.environ.get('LOST'): p.regs[0xa0710050]=0; p.regs[0xa0710054]=0
if os.environ.get('KEY')=='0': p.down.clear()
p.rh[0xa01800a8]=0; p.rh[0xa01800ac]=60; p.rh[0xa01800a0]=0
marks={0x10003fb4:'BL2',0x700056c8:'jump',0x100054bc:'main',0x1000617c:'tasks',0x700079c8:'BL1 ERROR',0x700079f8:'BL1 ERROR2',0x10003b38:'BL2 ERROR',0xf03d8000:'install'}
for a,n in marks.items(): p.hook(a,lambda q,n=n:print('--',n,round(q.us/1e6,2),hex(q.r(0)),hex(q.r(14)),flush=True))
s5=collections.Counter()
if os.environ.get('WATCH5'): p.mu.hook_add(UC_HOOK_MEM_READ,lambda u,t,a,sz,v,_:s5.update([(hex(a),hex(p.r(15)))]),begin=0x10005760,end=0x100058bb); p.mu.hook_add(UC_HOOK_MEM_READ,lambda u,t,a,sz,v,_:s5.update([(hex(a),hex(p.r(15)))]),begin=0x90005000,end=0x9039ffff)
if os.environ.get('SHOWS'):
    n=[0]
    def show(q):
        n[0]+=1
        if n[0]<30: print('  show',round(q.us/1e6,2),hex(q.r(0)),hex(q.m32(q.r(0)+8)),'drawn',hex(q.m32(0xf010a5cc)),flush=True)
    p.hook(0xf0261bbc,show); p.hook(0x1001c690,lambda q:print('  looks at the red key',flush=True))
p.mu.ctl_flush_tb()
FT=float(os.environ.get('FAILT','0')); FN=[0]
def fo(q):
    b=bytes(q.mu.mem_read(q.r(0),40)).decode('utf-16le','ignore')
    if 'KIRA' in b:
        FN[0]+=1; no=q.us<FT*1e6; print('  KIRA asked',round(q.us/1e6,1),'refused' if no else 'given','screen',hex(q.m32(0xf010a5cc)),flush=True)
        if no: q.ret(-1&0xffffffff)
p.hook(0x10036034,fo); p.mu.ctl_flush_tb()
plan=[(float(x.split(':')[0]),x.split(':')[1]) for x in os.environ.get('KEYS','').split()]; up=[]
def keysat(p):
    while plan and p.us>=plan[0][0]*1e6: t,k=plan.pop(0); p.key(K.KN[k],True); up.append((p.us+1e5,k)); print('  key',k,round(p.us/1e6,1),flush=True)
    while up and p.us>=up[0][0]: p.key(K.KN[up.pop(0)[1]],False)
film=[]; seen=[None]
def snap(p):
    keysat(p)
    b=bytes(p.scr[0])+bytes(p.scr[1])
    if p.ticks%25==0 and b!=seen[0] and len(film)<150:
        seen[0]=b; film.append(K.img(p)); print('  film',len(film)-1,round(p.us/1e6,2),flush=True)
try: p.run(float(sys.argv[1]),cb=snap if os.environ.get('FILM') else None)
except UcError as e: print(e)
print(p.state()); print(p.bad,p.ticks,round(p.us/1e6,1)); print('S5',s5.most_common(20))
if len(sys.argv)>3: p.save(sys.argv[3])
K.img(p).save(os.environ.get('PNG','/tmp/perm/perm.png'))
if film:
    from PIL import Image
    n=len(film); c=12; o=Image.new('RGB',(c*190,(n+c-1)//c*162))
    for i,m in enumerate(film): o.paste(m.resize((188,160)),(i%c*190,i//c*162))
    o.save(os.environ['FILM'])
