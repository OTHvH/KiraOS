"""Whole-phone simulator: runs the phone's own firmware from its real entry."""
import sys,struct,time,ctypes,collections,os
from unicorn import *
from unicorn.arm_const import *
import mmap
import numpy as np
FW=open(os.environ.get('FWBIN','/tmp/fw/fw.bin'),'rb').read()
AL=open('/tmp/fw/alice_raw.bin','rb').read()
class Phone:
    def __init__(s,trace=False):
        s.mu=mu=Uc(UC_ARCH_ARM,UC_MODE_ARM); mu.ctl_set_cpu_model(UC_CPU_ARM_926)
        s.ram=mmap.mmap(-1,0x400000); s.rp=ctypes.addressof(ctypes.c_char.from_buffer(s.ram))
        mu.mem_map_ptr(0,0x400000,UC_PROT_ALL,s.rp); mu.mem_map_ptr(0xF0000000,0x400000,UC_PROT_ALL,s.rp)
        s.iram=mmap.mmap(-1,0x10000); s.ip=ctypes.addressof(ctypes.c_char.from_buffer(s.iram))
        mu.mem_map_ptr(0x70000000,0x10000,UC_PROT_ALL,s.ip)
        s.flash=mmap.mmap(-1,0x800000); s.flash[:0x400000]=(FW+b'\xff'*0x400000)[:0x400000]
        s.flash[0x251200:0x251200+len(AL)]=AL
        s.fp=ctypes.addressof(ctypes.c_char.from_buffer(s.flash))
        mu.mem_map_ptr(0x10000000,0x800000,UC_PROT_ALL,s.fp)
        s.nor=mmap.mmap(-1,0x400000); s.nor[:]=(FW+b'\xff'*0x400000)[:0x400000]; s.np=ctypes.addressof(ctypes.c_char.from_buffer(s.nor)); mu.mem_map_ptr(0x90000000,0x400000,UC_PROT_ALL,s.np)
        s.raw=bytearray((FW+b'\xff'*0x400000)[:0x400000])
        s.regs={}; s.rlog=collections.Counter(); s.wlog=collections.Counter(); s.rh={}; s.wh={}
        for b,n in((0xA0000000,0x10000000),(0x80000000,0x1000000),(0x82000000,0x1000000),(0x83000000,0x1000000),(0x84000000,0x1000000),(0x20000000,0x10000000)):
            mu.mmio_map(b,n,lambda u,o,sz,b:s.late() or s.rd1(b+o,sz),b,lambda u,o,sz,v,b:s.wr1(b+o,sz,v),b)
        mu.mem_map(0xE0000000,0x1000); s.bad=[]; s.last=0; s.rep=0; s.poll={}; import random; s.rng=random.Random(1)
        s.rh.update({0xa0000000:0xcb00,0xa0000004:0,0xa0000008:0x6260,0xa000000c:0x8000})
        mu.hook_add(UC_HOOK_MEM_UNMAPPED,s.unm)
        mu.hook_add(UC_HOOK_INTR,s.intr)
        s.hooks={}
        s.irq_init()
        import sfi; sfi.attach(s,bytes.fromhex('ef4016'))
        s.hook(0x1001c6e4,lambda p:p.w(0,0x15026b0)); s.hook(0x700083e8,lambda p:p.mu.emu_stop())
        # new code in memory is only seen after the cache is cleaned (register 0xA0530004), as on the phone
        def cache(a,v):
            if s.r(15)>>16 in(0xf03d,0xf03e): s.newcode=True; s.mu.emu_stop()
            return True
        s.newcode=False; s.wh[0xa0530004]=cache
        # which memory is at 0 and at 0x10000000: 3 = big memory and storage (as set here), 2 = the other way round
        def turn(a,v):
            s.regs[a]=v
            if (v&1)!=s.swap: s.swapto=v&1; mu.emu_stop()
            return True
        s.swap=1; s.swapto=None; s.wh[0xa0510000]=turn; s.rh[0xa0510000]=lambda a:s.regs.get(a,3)
        # the clock: 25 December 2025 21:34, and running
        def rtc(i):
            def f(a):
                t=(21*60+34)*60+int(s.us/1e6)
                return (t%60,t//60%60,t//3600%24,25,4,12,25)[i]
            return f
        def rtw(a,v): s.rh[a]=v; s.regs[a]=v; return True     # set by the phone: stays
        for i in range(7): s.rh[0xa0710014+4*i]=rtc(i); s.wh[0xa0710014+4*i]=rtw
        s.regs[0xa0710050]=0xa357; s.regs[0xa0710054]=0x67d2; s.regs[0xa071004c]=0x40f
        s.lcd_init(); s.keys_init(); s.g2d_init()
        s.w(15,0x100054bc); mu.reg_write(UC_ARM_REG_CPSR,0xd3)
    def unm(s,u,acc,a,sz,v,_):
        s.bad.append((acc,hex(a),sz,hex(v&0xffffffff),hex(u.reg_read(UC_ARM_REG_PC)),hex(u.reg_read(UC_ARM_REG_LR)))); return False
    def intr(s,u,no,_):
        s.bad.append(('intr',no,hex(u.reg_read(UC_ARM_REG_PC)),hex(u.reg_read(UC_ARM_REG_LR)))); u.emu_stop()
    # A time slice can end inside an instruction that reads or writes a register; the simulator then
    # does that instruction again in the next slice. The second time must have no effect on the hardware.
    lastio=again=None
    def rd1(s,a,sz):
        pc=s.r(15)&~1
        if s.again and s.again[:3]==('r',a,pc): v=s.again[3]; s.again=None; return v
        s.again=None; v=s.rd(a,sz); s.lastio=('r',a,pc,v); return v
    def wr1(s,a,sz,v):
        pc=s.r(15)&~1
        if s.again and s.again==('w',a,pc,v): s.again=None; return
        s.again=None; s.lastio=('w',a,pc,v); s.wr(a,sz,v)
    def rd(s,a,sz):
        s.rlog[a]+=1
        if 0xa0140800<=a<0xa0140a00: o=a-0xa0140800; return int.from_bytes(s.sfibuf[o:o+sz],'little')
        f=s.rh.get(a)
        if f is not None: return f(a) if callable(f) else f
        if a==s.last:
            s.rep+=1
            if s.rep>60:
                if a not in s.poll: s.poll[a]=hex(s.r(14)); print('   poll',hex(a),'lr',hex(s.r(14)),'was',hex(s.regs.get(a,0)),flush=True)
                k=s.rep//20%6
                return (0xffffffff,0,0x55555555,0xaaaaaaaa,s.rep,s.rng.getrandbits(32))[k]&((1<<8*sz)-1)
        else: s.last=a; s.rep=0
        return s.regs.get(a,0)
    def wr(s,a,sz,v):
        if 0xa0140800<=a<0xa0140a00: o=a-0xa0140800; s.sfibuf[o:o+sz]=(v&((1<<8*sz)-1)).to_bytes(sz,'little'); return
        s.wlog[a]+=1; f=s.wh.get(a)
        if f and f(a,v): return
        s.regs[a]=v
    def hook(s,a,f):
        """f(phone) runs when the code at a is reached"""
        s.mu.hook_add(UC_HOOK_CODE,lambda u,ad,sz,_:f(s),begin=a,end=a)
    def r(s,n): return s.mu.reg_read(UC_ARM_REG_R0+n) if n<13 else s.mu.reg_read({13:UC_ARM_REG_SP,14:UC_ARM_REG_LR,15:UC_ARM_REG_PC}[n])
    def w(s,n,v): s.mu.reg_write(UC_ARM_REG_R0+n if n<13 else {13:UC_ARM_REG_SP,14:UC_ARM_REG_LR,15:UC_ARM_REG_PC}[n],v&0xffffffff)
    def ret(s,v=None):
        if v is not None: s.w(0,v)
        s.w(15,s.r(14))
    def m32(s,a): return struct.unpack('<I',s.mu.mem_read(a,4))[0]
    def state(s): return 'pc %08x lr %08x sp %08x cpsr %08x '%(s.r(15),s.r(14),s.r(13),s.mu.reg_read(UC_ARM_REG_CPSR))+' '.join('%x'%s.r(i) for i in range(13))
    def lcd_init(s):
        s.lay={}
        # both screens: commands and data written straight to the ports, and pictures sent by the screen part
        s.scr={0:bytearray(240*320*2),1:bytearray(128*160*2)}; s.lc={0:[0,0,239,319,0,0,0,[]],1:[0,0,127,159,0,0,0,[]]}; s.nl=collections.Counter()
        def cmd(k):
            def f(a,v):
                c=s.lc[k]; c[6]=v&255; c[7]=[]; s.nl[(k,v&255)]+=1
                if v&255==0x2c: c[4],c[5]=c[0],c[1]
                return True
            return f
        def data(k):
            def f(a,v):
                c=s.lc[k]
                if c[6]==0x2c or c[6]==0x3c:
                    if k==0: px=v&0xffff; s.px(k,px)
                    else:
                        c[7].append(v&255)
                        if len(c[7])==2: s.px(k,c[7][0]<<8|c[7][1]); c[7]=[]
                else:
                    c[7].append(v&255)
                    if len(c[7])==4:
                        x,y=c[7][0]<<8|c[7][1],c[7][2]<<8|c[7][3]
                        if c[6]==0x2a: c[0],c[2]=x,y
                        if c[6]==0x2b: c[1],c[3]=x,y
                return True
            return f
        s.nd=collections.Counter(); s.frames=[]
        def start(a,v):
            if v&0x8000: s.lcdgo=1
            return False
        s.lcdgo=0; s.wh[0xa045000c]=start; s.rh[0xa0450008]=1; s.rh[0xa0450000]=lambda a:1 if s.lcdgo else 0
        s.wh[0xa0450f80]=cmd(0); s.wh[0xa0450f90]=data(0); s.wh[0xa0450fa0]=cmd(1); s.wh[0xa0450fb0]=data(1)
    def px(s,k,v):
        c=s.lc[k]; W=(240,128)[k]; x,y=c[4],c[5]
        if x<W and y*W+x<len(s.scr[k])//2: struct.pack_into('<H',s.scr[k],2*(y*W+x),v)
        c[4]+=1
        if c[4]>c[2]:
            c[4]=c[0]; c[5]+=1
            if c[5]>c[3]: c[5]=c[1]
    def draw(s):
        g=lambda a:s.regs.get(0xa0450000+a,0)
        k=0 if g(0x8c)&0xfff==0xf90 else 1; con=g(0x80); W,H=g(0x90)&0x7ff,g(0x90)>>16&0x7ff; s.nd[k]+=1
        ox,oy=g(0x84)&0x7ff,g(0x84)>>16&0x7ff
        out=np.full((H,W),0,np.uint16)
        for L in range(4):
            if not con>>(31-L)&1: continue
            b=0xb0+0x30*L; c=g(b); ad=g(b+0xc); w,h=g(b+0x10)&0x7ff,g(b+0x10)>>16&0x7ff; pit=g(b+0x1c); x0,y0=(g(b+8)&0x7ff)-ox,(g(b+8)>>16&0x7ff)-oy
            fmt=c>>20&15; key=g(b+4)&0xffff if c>>14&1 else None
            s.lay=getattr(s,'lay',{}); s.lay[(k,L)]=(hex(c),hex(ad),w,h,pit,x0,y0,fmt)
            bpp={0:1,1:2,2:4,3:3,4:4}.get(fmt,2); pit=pit or w*bpp
            if not w or not h: continue
            try: m=np.frombuffer(bytes(s.mu.mem_read(ad,pit*h)),np.uint8).reshape(h,pit)[:,:w*bpp].reshape(h,w,bpp)
            except (UcError,ValueError): continue
            if bpp==2: v=m[...,0].astype(np.uint16)|m[...,1].astype(np.uint16)<<8; mask=np.ones((h,w),bool)
            elif bpp>=3: v=(m[...,2].astype(np.uint16)>>3)<<11|(m[...,1].astype(np.uint16)>>2)<<5|m[...,0]>>3; mask=np.ones((h,w),bool) if bpp==3 or fmt==2 else m[...,3]>127
            else: v=m[...,0].astype(np.uint16); mask=np.ones((h,w),bool)
            if key is not None and L: mask&=v!=key
            X0,Y0,X1,Y1=max(0,x0),max(0,y0),min(W,x0+w),min(H,y0+h)
            if X1<=X0 or Y1<=Y0: continue
            v=v[Y0-y0:Y1-y0,X0-x0:X1-x0]; mk=mask[Y0-y0:Y1-y0,X0-x0:X1-x0]; o=out[Y0:Y1,X0:X1]; o[mk]=v[mk]
        c=s.lc[k]; SW,SH=((240,320),(128,160))[k]; scr=np.frombuffer(s.scr[k],np.uint16).reshape(SH,SW)
        hh,ww=min(H,SH-c[1]),min(W,SW-c[0])
        if hh>0 and ww>0: scr[c[1]:c[1]+hh,c[0]:c[0]+ww]=out[:hh,:ww]
        s.lastdraw=time.time()
    def shot(s,f,k=0):
        from PIL import Image
        W,H=((240,320),(128,160))[k]; im=Image.new('RGB',(W,H)); b=s.scr[k]
        im.putdata([((v>>11)*255//31,(v>>5&63)*255//63,(v&31)*255//31) for v in struct.unpack('<%dH'%(W*H),b)]); im.save(f)
    def irq_init(s):
        s.pend=set(); s.mask=0xffffffffffffffff; s.ticks=0; s.cur=None; s.nirq=collections.Counter()
        def mset(k,on):
            def f(a,v):
                if on: s.mask|=v<<(32*k)
                else: s.mask&=~(v<<(32*k))
                return True
            return f
        B=0xa0060000
        for k in(0,1):
            s.rh[B+4*k]=lambda a,k=k:s.mask>>(32*k)&0xffffffff
            s.wh[B+0x20+4*k]=mset(k,1); s.wh[B+0x40+4*k]=mset(k,0)
        s.rh[B+0x1a4]=s.rh[B+0x1a0]=lambda a:0x100 if s.cur is None else s.cur
        def eoi(a,v): s.cur=None; return True
        s.wh[B+0x1a8]=eoi
        s.t32=0; s.us=0
        def t32(a):
            s.tn=getattr(s,'tn',0)+1
            if s.tn%15==0: s.t32+=1     # read twice until equal: must not change at every read
            return s.t32&0xffffffff
        def tus(a): s.us+=1; return s.us&0xffffffff
        s.rh[0xa0180104]=t32; s.rh[0xa0180088]=tus
        s.rh[0xa01f0008]=0x3; s.rh[0xa0180040]=1
        s.ost=0; s.gc=[0,0]; s.gsta=0; s.gslast=s.gsagain=None; s.ngs=0
        def gs(a):
            # a time slice can end inside this read, which clears the state; the phone then reads again
            if s.gsagain and s.gsagain[0]==s.r(15)&~1: v=s.gsagain[1]; s.gsagain=s.gslast=None; s.ngs+=1; return v
            v=s.gsta; s.gsta=0; s.gslast=(s.r(15)&~1,v) if v else None
            if not v:
                s.gn=getattr(s,'gn',0)+1
                if s.gn>100:
                    s.gn=0
                    for j in(0,1):
                        if s.regs.get(0xa00c0000+8*j,0)&0x8000:
                            v|=1<<j
                            if not s.regs[0xa00c0000+8*j]&0x4000: s.regs[0xa00c0000+8*j]&=~0x8000
            return v
        s.rh[0xa00c0010]=gs
        def osta(a,v): s.ost&=~v; return True
        s.rh[0xa01f0040]=lambda a:s.ost; s.wh[0xa01f0040]=osta
    def try_irq(s):
        c=s.mu.reg_read(UC_ARM_REG_CPSR)
        if c&0x80 or s.cur is not None: return False
        for n in sorted(s.pend):
            if s.mask>>n&1: continue
            s.pend.discard(n); s.cur=n; s.nirq[n]+=1
            if n==0xb:
                s.t32+=151; s.us+=4615
                for j in(0,1):
                    gc=s.regs.get(0xa00c0000+8*j,0)
                    if gc&0x8000:
                        s.gc[j]+=76
                        if s.gc[j]>=max(1,s.regs.get(0xa00c0004+8*j,1)):
                            s.gc[j]=0; s.gsta|=1<<j; s.pend.add(0x17)
                            if not gc&0x4000: s.regs[0xa00c0000+8*j]=gc&~0x8000
            pc=s.r(15); mu=s.mu
            mu.reg_write(UC_ARM_REG_CPSR,(c&~0x3f)|0x92)
            
            # the library ignores writes to the saved status, so a few instructions do it
            mu.mem_write(0xE0000000,struct.pack('<7I',0xe59fe00c,0xe16ff00e,0xe59fe008,0xe59ff008,0,c,pc+4)+struct.pack('<I',0x18)); s.w(15,0xE0000000)
            return True
        return False
    def g2d_init(s):
        # the drawing part: puts up to four layers together (layer 0 at the bottom) and writes the result to memory
        B=0xa0440000; s.ng=collections.Counter()
        def layer(L,X0,Y0,W,H,out,isrc=None):
            g=lambda o:s.regs.get(B+0x80+0x40*L+o,0)
            c,ad,pit,ofs,sz=g(0),g(4),g(8)&0xffff,g(0xc),g(0x10); w,h=sz>>16&0x7ff,sz&0x7ff
            sx=lambda v:(v&0xfff)-((v&0x800)<<1)
            x,y=sx(ofs>>16),sx(ofs); fmt=c&0x1f; rot=c>>16&7; bpp={1:2,2:2,3:3,8:4,0xc:4,9:3,0xa:3,0xd:3,0xe:3,0x13:3}.get(fmt)
            if bpp is None or not w or not h: s.ng['skip%x'%c]+=1; return
            n=pit*(h-1)+w*bpp
            try: m=np.frombuffer(bytes(s.mu.mem_read(ad,n))+b'\0'*(pit*h-n),np.uint8).reshape(h,pit)[:,:w*bpp].reshape(h,w,bpp).astype(np.uint32)
            except (UcError,ValueError) as e: s.ng['bad %x %s'%(ad,e)]+=1; return
            a=np.full((h,w),255,np.uint32); pre=False
            if bpp==2:
                raw=m[...,0]|m[...,1]<<8; r,gg,b=(raw>>11)*255//31,(raw>>5&63)*255//63,(raw&31)*255//31
            elif fmt in(3,0x13):
                b,gg,r=m[...,0],m[...,1],m[...,2]
                if fmt==0x13: b,r=r,b
                raw=r<<16|gg<<8|b
            elif fmt in(8,0xc): b,gg,r,a=m[...,0],m[...,1],m[...,2],m[...,3]; raw=a<<24|r<<16|gg<<8|b; pre=fmt==0xc
            elif fmt in(0xa,0xe): raw=m[...,0]|m[...,1]<<8|m[...,2]<<16; b,gg,r,a=[(raw>>q&63)*255//63 for q in(0,6,12,18)]; pre=fmt==0xe
            else: raw=m[...,0]|m[...,1]<<8|m[...,2]<<16; a=m[...,2]; r,gg,b=(raw>>11&31)*255//31,(raw>>5&63)*255//63,(raw&31)*255//31; pre=fmt==0xd
            if c>>7&1: k=c>>8&255; a=a*k//255; 
            else: a=np.full((h,w),255,np.uint32) if fmt<8 or fmt==0x13 else a; k=255
            if c>>23&1:
                key=g(0x14)&(0xffff if bpp==2 else 0xffffff if bpp==3 else 0xffffffff); a=np.where(raw==key,0,a)
            px=np.stack([r,gg,b],-1); q=np.concatenate([px,a[...,None]],-1)
            # turns: 1 mirror+270, 2 mirror, 3 270, 4 mirror+180, 5 90, 6 180, 7 mirror+90
            if rot: s.ng['rot%d'%rot]+=1
            if rot in(2,4,1,7): q=q[:,::-1]
            tn={0:0,2:0,3:1,1:1,6:2,4:2,5:3,7:3}[rot]
            if tn: q=np.rot90(q,tn)
            hh,ww=q.shape[:2]
            if rot==2 or rot==6 : x-=ww-1
            if rot==4 or rot==6: y-=hh-1
            if rot in(5,7): x-=ww-1
            if rot in(3,7): y-=hh-1
            x-=X0; y-=Y0; xa,ya,xb,yb=max(0,x),max(0,y),min(W,x+ww),min(H,y+hh)
            if xb<=xa or yb<=ya: return
            q=q[ya-y:yb-y,xa-x:xb-x]; al=q[...,3:]; o=out[ya:yb,xa:xb]
            if pre: o[:]=np.minimum(255,np.where(al>0,q[...,:3]*k//255,0)+o*(255-al)//255)
            else: o[:]=(q[...,:3]*al+o*(255-al)+127)//255
        def start(a,v):
            # done between two slices: work inside a register write that outlasts the slice would be repeated
            s.regs[a]=v
            if v&1: s.g2=True
            return True
        def g2run():
            s.g2=False; g=lambda o:s.regs.get(B+o,0)
            c=g(0x40); W,H=g(0x50)>>16&0xfff,g(0x50)&0xfff; X0,Y0=g(0x4c)>>16&0xfff,g(0x4c)&0xfff; dx,dy=g(0x68)>>16&0xfff,g(0x68)&0xfff
            if W and H:
                bg=g(0x54); out=np.empty((H,W,3),np.uint32); out[:]=[bg>>16&255,bg>>8&255,bg&255]
                for L in range(4):
                    if c>>(31-L)&1: layer(L,X0,Y0,W,H,out)
                f=c&0x1f; s.ng['to%x'%f]+=1; pit=g(0x48)&0xffff; ad=g(0x44)
                r,gg,b=out[...,0],out[...,1],out[...,2]
                if f==1: t=((r>>3)<<11|(gg>>2)<<5|b>>3).astype(np.uint16); bp=2; t=t.view(np.uint8).reshape(H,W*2)
                elif f==3: bp=3; t=np.stack([b,gg,r],-1).astype(np.uint8).reshape(H,W*3)
                elif f in(8,0xc): bp=4; t=np.stack([b,gg,r,np.full_like(r,bg>>24&255 if not c>>28 else 255)],-1).astype(np.uint8).reshape(H,W*4)
                else:
                    bp=3; al=np.full_like(r,63 if c>>28 else bg>>26&63); z=(b>>2)|(gg>>2)<<6|(r>>2)<<12|al<<18; t=np.stack([z&255,z>>8&255,z>>16&255],-1).astype(np.uint8).reshape(H,W*3)
                for yy in range(H): s.mu.mem_write(ad+(dy+yy)*pit+dx*bp,t[yy].tobytes())
            s.pend.add(0x21)
        s.g2=False; s.g2run=g2run; s.wh[B]=start; s.rh[B+0xc]=lambda a:1 if s.g2 else 0; s.rh[B+0x10]=lambda a:s.regs.get(a,0)
    def keys_init(s):
        s.adc=0xa00
        for k in range(8): s.rh[0xa0790010+4*k]=lambda a:s.adc     # battery voltage and the like
        # keypad: a bit at 0 means pressed; bits 1,12,23,34,45 are always low; the red key has its own input
        s.down={80}; s.kq=[]   # started by holding the red key
        def kw(n):
            def f(a):
                v=0xffff
                for b in(1,12,23,34,45):
                    if b//16==n: v&=~(1<<b%16)
                for b in s.down:
                    if b//16==n: v&=~(1<<b%16)
                return v
            return f
        for n in range(5): s.rh[0xa00d0004+4*n]=kw(n)
        s.rh[0xa00d0000]=lambda a:1 if s.down-{80} else 0
        s.rh[0xa0730048]=lambda a:0 if 80 in s.down else 1
    def key(s,n,down):
        (s.down.add if down else s.down.discard)(n); s.pend.add(0x15)
    def dsp(s):
        # the sound part answers "loaded" at once, and the start tune counts as not played
        s.hook(0x10324c5e,lambda p:p.w(0,1))
        s.hook(0x1004a1f8,lambda p:p.regs.__setitem__(p.r(7)+0x14,p.r(6))); s.hook(0x1004a2fe,lambda p:p.regs.__setitem__(p.r(7)+0x14,p.r(6)))
    KEEP=('regs','mask','ticks','cur','t32','us','ost','gc','gsta','lc','last','rep','down','lcdgo')
    def save(s,f):
        import pickle
        cp=[UC_CPREG(15,c,0,0) if 0 else c for c in()]
        rg={r:s.mu.reg_read(r) for r in range(1,UC_ARM_REG_ENDING) if 0}
        d={k:getattr(s,k) for k in s.KEEP}; d.update(pend=set(s.pend),ram=bytes(s.ram),iram=bytes(s.iram),flash=bytes(s.flash),nor=bytes(s.nor),scr={k:bytes(v) for k,v in s.scr.items()},buf=bytes(s.sfibuf),sfi=dict(s.sfi),modes=s.banked())
        pickle.dump(d,open(f,'wb'))
    def banked(s):
        # every processor mode has its own stack pointer, return address and saved status
        mu=s.mu; c0=mu.reg_read(UC_ARM_REG_CPSR); common=[mu.reg_read(UC_ARM_REG_R0+i) for i in range(13)]; pc=s.r(15); o={}
        for m in(0x1f,0x13,0x12,0x11,0x17,0x1b):
            mu.reg_write(UC_ARM_REG_CPSR,0xc0|m); o[m]=(s.r(13),s.r(14),mu.reg_read(UC_ARM_REG_SPSR),[mu.reg_read(UC_ARM_REG_R0+i) for i in range(8,13)])
        mu.reg_write(UC_ARM_REG_CPSR,c0)
        return c0,common,pc,o
    def load(s,f):
        import pickle; d=pickle.load(open(f,'rb')); mu=s.mu
        for k in s.KEEP: setattr(s,k,d.get(k,getattr(s,k)))
        s.pend.clear(); s.pend|=d['pend']; s.ram[:]=d['ram']; s.iram[:]=d['iram']; s.flash[:]=d['flash']; s.nor[:]=d['nor']; s.sfibuf[:]=d['buf']; s.sfi.update(d['sfi'])
        for k in(0,1): s.scr[k][:]=d['scr'][k]
        c0,common,pc,o=d['modes']
        for m,(sp,lr,sps,hi) in o.items():
            mu.reg_write(UC_ARM_REG_CPSR,0xc0|m); s.w(13,sp); s.w(14,lr)
            if m!=0x1f:   # the saved status needs real instructions
                mu.mem_write(0xE0000040,struct.pack('<2I',0xe16ff000,0xeafffffe)); s.w(0,sps); mu.emu_start(0xE0000040,0xE0000044)
            if m==0x11:
                for i,v in enumerate(hi): s.w(8+i,v)
        mu.reg_write(UC_ARM_REG_CPSR,c0)
        for i,v in enumerate(common): s.w(i,v)
        s.w(15,pc|(c0>>5&1)); mu.ctl_flush_tb()
    def run(s,secs,ms=2.0,cb=None):
        t0=time.time()
        while time.time()-t0<secs and not s.bad:
            s.ticks+=1; s.ost|=2; s.pend.add(0xb)
            if s.ticks==1500 and 80 in s.down: s.key(80,False)
            if cb: cb(s)
            s.try_irq(); s.go(s.r(15),ms)
            for _ in range(6):   # other interrupts that wait get their turn before the next tick
                if not any(not s.mask>>n&1 for n in s.pend) or s.bad: break
                s.try_irq(); s.go(s.r(15),ms)
    def set_swap(s,v):
        mu=s.mu; s.swapto=None
        a,b=(0x400000,0x800000) if s.swap else (0x800000,0x400000)
        s.swap=v; mu.mem_unmap(0,a); mu.mem_unmap(0x10000000,b)
        if v: mu.mem_map_ptr(0,0x400000,UC_PROT_ALL,s.rp); mu.mem_map_ptr(0x10000000,0x800000,UC_PROT_ALL,s.fp)
        else: mu.mem_map_ptr(0,0x800000,UC_PROT_ALL,s.fp); mu.mem_map_ptr(0x10000000,0x400000,UC_PROT_ALL,s.rp)
        mu.ctl_flush_tb()
    def watch(s):  # a lost time limit: the slice is ended from outside
        import threading
        def w():
            while True:
                time.sleep(.5)
                if s.inrun and time.time()-s.gone>1: s.gone=time.time(); s.mu.emu_stop()
        s.watching=True; threading.Thread(target=w,daemon=True).start()
    inrun=False; watching=False
    def late(s):   # the time limit of unicorn is sometimes lost when the computer is busy
        if time.time()-s.gone>.25: s.gone=time.time(); s.mu.emu_stop()
    gone=0
    def go(s,pc,ms):
        s.gone=time.time()
        if s.gslast: s.gsagain=s.gslast if s.gslast[0]==pc&~1 else None; s.gslast=None
        t=s.mu.reg_read(UC_ARM_REG_CPSR)&0x20
        if s.newcode: s.newcode=False; s.mu.ctl_flush_tb()
        if s.swapto is not None: s.set_swap(s.swapto)
        if getattr(s,'mapf0',False): s.mapf0=False; s.mu.mem_unmap(0xF0000000,0x400000); s.mu.mem_map_ptr(0xF0000000,0x400000,UC_PROT_ALL,s.rp)
        s.lastio=None
        if not s.watching: s.watch()
        s.inrun=True
        try: s.mu.emu_start(pc|(1 if t else 0),0xFFFFFFF0,timeout=int(ms*1000)); s.inrun=False
        except UcError as x: print('CRASH',x,s.state(),s.bad,flush=True); s.bad.append(str(x)); return
        if s.lastio:
            e=s.r(15)&~1; k,a,q,v=s.lastio
            if q<e<q+128 or e==q and (not s.mu.reg_read(UC_ARM_REG_CPSR)&0x20 or 5<=s.mu.mem_read(e,2)[1]>>4<=9): 
                s.again=(k,a,e,v); t=s.mu.reg_read(UC_ARM_REG_CPSR)&0x20
                try: s.mu.emu_start(s.r(15)|(1 if t else 0),0xFFFFFFF0,timeout=2000,count=1)
                except UcError as x: print('CRASH',x,s.state(),s.bad,flush=True); s.bad.append(str(x)); return
                s.again=None
        if s.g2: s.g2run()
        if s.lcdgo:
            # a real screen takes milliseconds: never done before the phone has noted that it waits for it
            s.lcdgo+=1
            if s.lcdgo>2 and (s.m32(0xf0134504)&255 or s.lcdgo>12): s.lcdgo=0; s.draw(); s.pend.add(0x1c)
def task(p):
    """name of the running task, from its control block"""
    try:
        t=p.m32(0xf0183068); 
        b=bytes(p.mu.mem_read(t,0x100)); 
        for i in range(0,0x40,4):
            a=struct.unpack('<I',b[i:i+4])[0]
            for s in(b[i:i+12],):
                n=s.split(b'\0')[0]
                if len(n)>=3 and all(48<=c<=95 for c in n): return n.decode()
        return hex(t)
    except Exception as e: return '?'
def tasks(p):
    o=[]; t0=t=p.m32(0xf00bb34c) if 0 else 0xf00a603c; seen=set()
    while t not in seen and len(o)<90:
        seen.add(t); b=bytes(p.mu.mem_read(t-0x10,0xa0)); w=struct.unpack('<40I',b)
        # magic at +0xc from the block's start
        nm=b[0x14:0x1c].split(b'\0')[0].decode('latin1')
        o.append((nm,b[0x1c:0x20].hex(),[hex(x) for x in w[:16]])); t=w[4] if 0 else w[5]
    return o
def fatal_hooks(p,stop=True):
    def h(p,n):
        sp=p.r(13); st=[p.m32(sp+4*i) for i in range(100)]
        print('FATAL',n,'%.1f'%0,[hex(p.r(i)) for i in range(4)],'lr',hex(p.r(14)),'task',task(p))
        print('  ',[hex(x) for x in st if x&1 and (0x10000000<=x<0x10480000 or 0xf025b000<=x<0xf03d8000 or 0x70008000<=x<0x7000a400)][:24]); 
        if stop: p.bad.append(n); p.mu.emu_stop()
    p.hook(0x1000f330,lambda p:h(p,'ex')); p.hook(0x10037e0c,lambda p:h(p,'assert'))
