# ram.py SECS [out.snap]: START.BIN as sent over the cable, in a phone that is off
import faulthandler,sys,os; faulthandler.dump_traceback_later(int(os.environ.get("MAXT","118")),exit=True)
from boot import *
import sd,keys as K
p=Phone(); fatal_hooks(p); p.dsp(); S=sd.SD(p,os.environ.get('SDC','/tmp/v6/card/APPS'),total=2200000,frag=False)
b=open('/tmp/perm/o2/rehearse.bin','rb').read(); p.iram[:]=os.urandom(0x4000)+b'\0'*0xc000; p.iram[0x8000:0x8000+len(b)]=b
p.regs[0xa0510000]=2; p.set_swap(0); p.w(15,0x70008000)
# on the phone the big memory is at 0xF0000000 only after the main software asks for it
# (before that, reads there give nonsense and writes are lost, as the first real test showed)
p.mu.mem_unmap(0xF0000000,0x400000); early=collections.Counter()
def er(u,o,sz,b): early['read',hex(0xF0000000+o),hex(p.r(15))]+=1; return p.rng.getrandbits(8*sz)
def ew(u,o,sz,v,b): early['write',hex(0xF0000000+o),hex(p.r(15))]+=1
p.mu.mmio_map(0xF0000000,0x400000,er,0,ew,0)
def alias(a,v):
    if v&1: p.mapf0=True; print('-- memory now also at F0000000',hex(v),'used before:',early.most_common(6),flush=True); p.mu.emu_stop()
    return True
p.wh[0xa0531000]=alias
psr=lambda u,o,sz,b:(print('  chip read',hex(0x10800000+o),hex(p.r(15))),0x0d)[1]
p.mu.mmio_map(0x10800000,0x20000000-0x10800000,psr,0,lambda u,o,sz,v,b:print('  chip write',hex(0x10800000+o),hex(v)),0)
if os.environ.get('NOKEY'): p.down.clear()
p.rh[0xa01800a8]=0; p.rh[0xa01800ac]=60; p.rh[0xa01800a0]=0
# the boot ROM's USB routines, and a computer that says H and G
p.mu.mem_map(0xfff00000,0x10000); T=0xfff00100
p.mu.mem_write(T,struct.pack('<12I',*[0xfff00800]*12)+struct.pack('<12I',*([0]*4+[0xfff00900,0xfff00904]+[0]*6))+struct.pack('<2I',T,T+48))
p.mu.mem_write(0xfff00900,struct.pack('<2I',0xe12fff1e,0xe12fff1e)); pc=list(b'HIG')
p.hook(0xfff00900,lambda q:(q.w(0,pc.pop(0)),print('computer sends',flush=True)))
p.hook(0xfff00904,lambda q:print('phone sends',chr(q.r(0)&255),flush=True))
def lights(p,a,v): print('   light',hex(a),hex(v),flush=True)
for a in (0xa0700c20,0xa0020314): p.wh[a]=lambda a,v:lights(p,a,v)
marks={0x700056c8:'jump',0x700067bc:'BL1',0x7000689e:'hw',0x7000690c:'690c',0x70006a68:'find BL2',0x10003fb4:'BL2',0x100030bc:'BL2 main',0x70005020:'BL2 last',0x10006050:'unpack',0xf03d8000:'install',0x1000617c:'tasks',0x700079c8:'BL1 ERROR',0x700079f8:'BL1 ERROR2',0x10003b38:'BL2 ERROR'}
for a,n in marks.items(): p.hook(a,lambda q,n=n:print('--',n,round(q.us/1e6,3),hex(q.r(0)),hex(q.r(14)),flush=True))
p.hook(0x102d7b30,lambda q:print('-- rtc set',round(q.us/1e6,3),bytes(q.mu.mem_read(q.r(0),7)).hex(' '),flush=True)); p.hook(0x1030efc4,lambda q:print('-- alarms',flush=True)); p.mu.ctl_flush_tb()
if os.environ.get('LOST'): p.regs[0xa0710050]=0; p.regs[0xa0710054]=0
if os.environ.get('FILM'):
    sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
    film=[]; seen=[None]; busy=[0]
    def snap(p):
        if not getattr(p,'us0',0) and p.m32(0xf010a5cc)==0 and not p.scr[0]: return
        b=bytes(p.scr[0])+bytes(p.scr[1])
        if p.ticks%25==0 and b!=seen[0] and len(film)<150:
            seen[0]=b; film.append(K.img(p)); print('  film',len(film)-1,round(p.us/1e6,2),'screen',hex(p.m32(0xf0000000+(sy['screen_now']&0xfffffff))) if getattr(p,'rp',0) else '',flush=True)
    FR=snap
try: p.run(float(sys.argv[1]),cb=(FR if os.environ.get('FILM') else None))
except UcError as e: print(e)
print(p.state()); print(p.bad,p.ticks,S.log); print([(hex(a),n) for a,n in p.rlog.most_common(8)])
if len(sys.argv)>2: p.save(sys.argv[2])
K.img(p).save(os.environ.get('PNG','ram.png'))

if os.environ.get('FILM'):
    from PIL import Image
    n=len(film); c=12; o=Image.new('RGB',(c*190,(n+c-1)//c*162))
    for i,m in enumerate(film): o.paste(m.resize((188,160)),(i%c*190,i//c*162))
    o.save(os.environ['FILM'])
