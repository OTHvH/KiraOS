"""Runs an .APP with stand-in phone functions. Checks every write, window and dot."""
import os,struct,sys
from unicorn import *; from unicorn.arm_const import *
from PIL import Image
KEY={n:i for i,n in enumerate('UP RIGHT DOWN LEFT OK LSOFT RSOFT MENU BACK CALL END VOLUP VOLDOWN SIDE'.split())}
KEY.update({str(i):16+i for i in range(10)}); KEY.update({'STAR':26,'HASH':27})
AREA=0x7000AE00; MAX=0x5000; STACK=0x20010000; NK=0x20020000; HOST=0x30000000; LOOK=0x20021000
NAMES='screen box text centred number window pixel mix cover wait key wait_key held forget_keys random find read load save row ms minutes'.split()
class Done(Exception): pass
class Sim:
    version=5
    def __init__(s,app,card,look,save=None,fail=lambda path,sector:False):
        s.card=card; s.saved=save; s.fail=fail; s.fb=[0x1234]*76800; s.win=None; s.reads=s.fat=s.dots=s.saves=0; s.ops=0; s.log=[]
        l=open(look,'rb').read(); s.look=l; s.colours=l[20:36]
        d=open(app,'rb').read(); size,mem,sm=struct.unpack_from('<III',d,8); assert mem<=MAX; s.mem=mem
        assert sum(struct.unpack('<%dI'%(size//4),d[2048:2048+size]))&0xffffffff==sm
        u=s.u=Uc(UC_ARCH_ARM,UC_MODE_THUMB); u.mem_map(0x7000A000,0x6000); u.mem_map(0x20000000,0x30000); u.mem_map(HOST,0x1000)
        u.mem_write(AREA,b'\0'*MAX); u.mem_write(AREA,d[2048:2048+size]); u.mem_write(HOST,b'\x70\x47'*0x800)
        nkh=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../phone/nk.h')).read()
        # order of the struct from nk.h itself
        import re
        body=nkh[nkh.index('struct nk {'):]; body=re.sub(r'/\*.*?\*/','',body[:body.index('\n};')],flags=re.S)
        s.f=[]
        for m in re.finditer(r'\(\*(\w+)\)\s*\(|\*?\s*(\w+);',body): 
            if m.group(1) or m.group(2): s.f.append(m.group(1) or m.group(2))
        for i,n in enumerate(s.f):
            v=HOST+4*i+1
            if n=='look': v=LOOK
            if n in('version',): v=s.version
            if n in('best','date','clip'): v=LOOK+0x100
            u.mem_write(NK+4*i,struct.pack('<I',v))
        u.mem_write(LOOK,s.colours)
        u.hook_add(UC_HOOK_CODE,s.host,begin=HOST,end=HOST+0xfff)
        u.hook_add(UC_HOOK_MEM_WRITE,s.wr)
        u.hook_add(UC_HOOK_BLOCK,s.blk)
        s.err=None; s.minsp=STACK
        ents=[]                       # folder tree -> clusters
        s.dirs={}; s.files={}; s.nc=100
        s.root=s.tree(card)
    def tree(s,p):
        c=s.nc; s.nc+=1; l=[('.'.ljust(8),'   ',1,1,0,None),('..'.ljust(8),'   ',1,1,0,None)]
        for n in sorted(os.listdir(p)):
            q=p+'/'+n
            b,_,x=n.upper().partition('.')
            if os.path.isdir(q): l.append((b.ljust(8),'   ',1,s.tree(q),0,q))
            else:
                k=s.nc=s.nc+1; s.nc+=1; s.files[k]=(q,open(q,'rb')); l.append((b.ljust(8),x.ljust(3),0,k,os.path.getsize(q),q))
        s.dirs[c]=l; return c
    def wr(s,u,t,a,n,v,_):
        if not(AREA<=a and a+n<=AREA+s.mem or STACK-0x700<=a<STACK): s.err='bad write %x pc %x'%(a,u.reg_read(UC_ARM_REG_PC)); u.emu_stop()
        if a>=0x20000000 and a<STACK: s.minsp=min(s.minsp,a)
    def blk(s,u,a,n,_): s.ops+=n//2
    def dot(s,c):
        x,y,w,h,i=s.win; assert i<w*h,'too many dots'
        s.fb[(y+i//w)*240+x+i%w]=c; s.win[4]=i+1; s.dots+=1
    def setwin(s,x,y,w,h):
        assert not s.win or s.win[4] in(0,s.win[2]*s.win[3]),'window not filled %s'%s.win
        assert w and h and x+w<=240 and y+h<=320,'window %s'%((x,y,w,h),); s.win=[x,y,w,h,0]
    def cs(s,a):
        r=b''
        while 1:
            c=bytes(s.u.mem_read(a,1))
            if c==b'\0': return r.decode('ascii')
            r+=c; a+=1; assert len(r)<100
    def ff(s,a): return list(struct.unpack('<4I',s.u.mem_read(a,16)))
    def wf(s,a,e): s.u.mem_write(a,struct.pack('<4I',e[3],0,e[4],e[4])+e[0].encode()+b'\0')
    def font(s,n): b=512*struct.unpack_from('<2I',s.look,36)[n]; return s.look[b:b+96*512]
    def host(s,u,a,n,_):
        i=(a-HOST)//4
        if s.err: return
        name=s.f[i]; r=[u.reg_read(x) for x in(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
        sp=u.reg_read(UC_ARM_REG_SP); st=struct.unpack('<4I',u.mem_read(sp,16)); 
        try: v=getattr(s,'h_'+name)(r,st)
        except Done: u.emu_stop(); s.out=True; return
        except Exception as e: s.err='%s in %s %s'%(repr(e),name,r); u.emu_stop(); return
        # registers a real call may destroy
        for q in(UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R12): u.reg_write(q,0xdeadbeef)
        u.reg_write(UC_ARM_REG_R0,(v or 0)&0xffffffff)
    def h_box(s,r,t):
        x,y,w,h=r
        if not(w and h and x+w<=240 and y+h<=320): raise AssertionError('box outside')
        s.setwin(x,y,w,h); s.u  # corners are not drawn round here
        rad,c,b=t[0],t[1],t[2]
        for j in range(h):
            for i in range(w):
                ex=min(i,w-1-i);ey=min(j,h-1-j)
                s.dot(b&0xffff if ex<rad and ey<rad and (rad-ex-.5)**2+(rad-ey-.5)**2>rad*rad else c&0xffff)
    def h_window(s,r,t): s.setwin(*r)
    def h_pixel(s,r,t): s.dot(r[0]&0xffff)
    def h_row(s,r,t):
        assert r[0]%2==0
        for c in struct.unpack('<%dH'%r[1],s.u.mem_read(r[0],2*r[1])): s.dot(c)
    def h_mix(s,r,t): return mix(*r[:3])
    def h_wait(s,r,t): s.frames=getattr(s,'frames',0)+1
    hold=(0,0)
    def h_held(s,r,t):
        k,n=s.hold; s.hold=(k,max(0,n-1)); return 1<<k if n else 0
    def h_forget_keys(s,r,t): pass
    def h_key(s,r,t): return -1
    def h_scroll(s,r,t):
        y,h,n=r[0],r[1],r[2]-(1<<32 if r[2]>>31 else 0); assert y+h<=320 and abs(n)<h
        o=s.fb[:]
        for j in range(h):
            q=j+n
            if 0<=q<h: s.fb[(y+j)*240:(y+j+1)*240]=o[(y+q)*240:(y+q+1)*240]
    def h_load(s,r,t):
        if s.saved is None or len(s.saved)!=r[1]: return 0
        s.u.mem_write(r[0],s.saved); return 1
    def h_save(s,r,t): assert r[1]<=484; s.saved=bytes(s.u.mem_read(r[0],r[1])); s.saves+=1; return 1
    def h_width(s,r,t): f=s.font(r[0]); return sum(f[4+ord(c)-32]+f[2]*0 for c in s.cs(r[1]))
    def h_put(s,r,t):
        f=s.font(r[0]); x,y=r[1],r[2]; T=s.cs(r[3]); c,b=t[0]&0xffff,t[1]&0xffff; h=f[0]
        s.log.append(T)
        for ch in T:
            k=ord(ch)-32; w=f[4+k]
            if x+w>240: raise AssertionError('text outside: '+T)
            g=f[512*(1+k):]; bw=(w+1)//2; s.setwin(x,y,w,h); s.reads+=1
            for j in range(h):
                for i in range(w):
                    a=g[j*bw+i//2]>>(0 if i&1 else 4)&15; s.dot(mix(b,c,a*32//15))
            x+=w
        return x
    def pick(s,f,c,ext,i):
        for e in s.dirs[c]:
            if (e[2] if ext is None else (not e[2] and e[1]==ext)):
                if i==0: s.wf(f,e); return 1
                i-=1
        return 0
    def h_find(s,r,t):
        c=s.root; s.reads+=1
        if r[1]:
            n=s.cs(r[1]); c=[e[3] for e in s.dirs[c] if e[2] and e[0].strip()==n]
            if not c: return 0
            c=c[0]
        return s.pick(r[0],c,s.cs(r[2]),r[3])
    def h_list(s,r,t): s.reads+=1; return s.pick(r[0],r[1] or s.root,s.cs(r[2]) if r[2] else None,r[3])
    def h_skip(s,r,t):
        c,sec,left,size=s.ff(r[0]); s.fat+=(sec+r[1])//32//128
        s.u.mem_write(r[0],struct.pack('<3I',c,sec+r[1],max(0,left-r[1]*512)))
    def h_read(s,r,t):
        c,sec,left,size=s.ff(r[0]); s.reads+=1
        if not left: return 0
        p,f=s.files[c]
        if s.fail(p,sec): return 0
        f.seek(sec*512); d=f.read(512).ljust(512,b'\xee'); s.u.mem_write(r[1],d)
        s.u.mem_write(r[0],struct.pack('<3I',c,sec+1,left-min(512,left))); return min(left,512)
    def h_wait_key(s,r,t):
        assert s.win[4] in(0,s.win[2]*s.win[3]),'window not filled'
        while s.keys:
            k=s.keys.pop(0)
            if k.startswith('snap:'): s.snap(k[5:]); continue
            if k=='cost': s.costs.append((s.ops,s.reads,s.fat,s.dots)); s.ops=s.reads=s.fat=s.dots=0; continue
            if k.startswith('HOLD'): _,q,n=k.split(':'); s.hold=(KEY[q],int(n)); return KEY[q]
            return KEY[k]
        raise Done
    shots={}
    def img(s): return Image.frombytes('RGB',(240,320),bytes(v for c in s.fb for v in((c>>11)*255//31,(c>>5&63)*255//63,(c&31)*255//31)))
    def snap(s,n): s.shots[n]=s.img()
    def run(s,keys):
        s.keys=keys.split() if isinstance(keys,str) else list(keys); s.costs=[]; s.out=False
        u=s.u; u.reg_write(UC_ARM_REG_SP,STACK); u.reg_write(UC_ARM_REG_R0,NK); u.reg_write(UC_ARM_REG_LR,HOST+0xffd|1)
        for q in(UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6,UC_ARM_REG_R7): u.reg_write(q,0x5a5a5a5a)
        try: u.emu_start(AREA|1,HOST+0xffc)
        except UcError as e: s.err=s.err or '%s pc=%x'%(e,u.reg_read(UC_ARM_REG_PC)-AREA)
        if s.err: raise SystemExit('FAILED: %s (pc-area %x) keys left %s'%(s.err,u.reg_read(UC_ARM_REG_PC)-AREA,s.keys[:5]))
        s.left=not s.out; s.stack=STACK-s.minsp; return s
def mix(p,q,a):
    p&=0xffff;q&=0xffff; assert a<=32
    p=(p|p<<16)&0x07E0F81F;q=(q|q<<16)&0x07E0F81F;p=((p*(32-a)+q*a)>>5)&0x07E0F81F;return (p|p>>16)&0xffff
def sheet(names,out,cols=6):
    n=len(names);im=Image.new('RGB',(cols*250,(n+cols-1)//cols*330),(90,90,200))
    for i,k in enumerate(names): im.paste(Sim.shots[k],(i%cols*250+5,i//cols*330+5))
    im.save(out)
