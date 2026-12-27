# wsim.py: the write program against a strict pretend chip, with the power lost at every point
import struct,sys,random,re,subprocess
from unicorn import *
from unicorn.arm_const import *
O='/tmp/perm/o2/'; W=open(O+'write.bin','rb').read()
class Off(Exception): pass
class Chip:
    def __init__(s,data,**k): s.d=bytearray(data); s.wel=s.busy=0; s.n=0; s.cut=None; s.part=.5; s.lock=False; s.badpage=0; s.log=[]; s.__dict__.update(k)
    def change(s,name,a,do,full):
        s.n+=1; s.log.append((name,a))
        if s.cut==s.n: do(s.part); raise Off()
        do(1); s.wel=0; s.busy=3
    def cmd(s,out,back):
        c=out[0]
        if s.busy and c!=5: raise Exception('command %02x while busy'%c)
        a=int.from_bytes(out[1:4],'big')&0x3fffff
        if c==5:
            r=(1 if s.busy else 0)|s.wel<<1; s.busy=max(0,s.busy-1); return bytes([r])*back
        if c==6: s.wel=1; return b''
        if c==0x9f: return b'\xef\x40\x16'
        if c in(0x35,0x15): return b'\0'
        if c==3: return bytes(s.d[a:a+back])
        if c in(0x20,2):
            assert 0x5000<=a<0x3a0000,hex(a)
            if not s.wel or s.lock: s.wel=0; return b''
            if c==0x20:
                assert not a&4095
                def er(f):
                    n=int(4096*f); s.d[a:a+n]=b'\xff'*n
                    if f<1:
                        for i in range(n,4096): s.d[a+i]|=random.getrandbits(8)
                s.change('erase',a,er,1)
            else:
                dat=out[4:]; assert (a&255)+len(dat)<=256
                def pr(f):
                    for i,b in enumerate(dat[:int(len(dat)*f)]): s.d[a+i]&=b
                    if s.badpage: s.d[a]&=0xfe; s.badpage-=1
                s.change('program',a,pr,1)
            return b''
        raise Exception('unknown command %02x'%c)
def session(chip,send,maxi=60_000_000):
    """Runs write.bin with these bytes from the computer. Gives its answers; None = the power went"""
    mu=Uc(UC_ARCH_ARM,UC_MODE_ARM); mu.mem_map(0x70000000,0x10000); mu.mem_write(0x70008000,W); mu.mem_map(0xfff00000,0x10000)
    T=0xfff00100; mu.mem_write(T,struct.pack('<12I',*[0xfff00800]*12)+struct.pack('<12I',*([0]*4+[0xfff00900,0xfff00904]+[0]*6))+struct.pack('<2I',T,T+48))
    mu.mem_write(0xfff00900,struct.pack('<2I',0xe12fff1e,0xe12fff1e)); mu.mem_map(0xa0700000,0x1000)
    buf=bytearray(0x200); r={0:0,0x10:0,0x14:0}; got=bytearray(); q=list(send); err=[]
    def rd(u,o,sz,_):
        if 0x800<=o<0xa00: return int.from_bytes(buf[o-0x800:o-0x800+sz],'little')
        if o==8: return 0x100
        if o==0: return (r[0]&~3)|(2 if r[0]&4 else 0)
        return r.get(o,0)
    def wr(u,o,sz,v,_):
        if 0x800<=o<0xa00: buf[o-0x800:o-0x800+sz]=(v&0xffffffff).to_bytes(4,'little')[:sz]; return
        if o==0 and v&4 and not r[0]&4:
            n,b=r[0x10],r[0x14]; assert n+b<=0xa0,(n,b)
            try: buf[n:n+b]=chip.cmd(bytes(buf[:n]),b).ljust(b,b'\0')
            except (Off,Exception) as e: err.append(e); u.emu_stop()
        r[o]=v
    mu.mmio_map(0xa0140000,0x1000,rd,0,wr,0)
    def h(u,a,s,_):
        if a==0xfff00900:
            if q: u.reg_write(UC_ARM_REG_R0,q.pop(0))
            else: u.emu_stop()
        elif a==0xfff00904: got.append(u.reg_read(UC_ARM_REG_R0)&255)
    mu.hook_add(UC_HOOK_CODE,h,begin=0xfff00900,end=0xfff00904)
    mu.emu_start(0x70008000,0xffffffff,count=0)
    if err and not isinstance(err[0],Off): raise err[0]
    return None if err else bytes(got)
def blk(at,d):
    s=at
    for b in d: s=((s<<5|s>>27)+b)&0xffffffff
    return b'B'+at.to_bytes(3,'big')+d+s.to_bytes(4,'little')
if __name__=='__main__':
    im=open(O+'image.bin','rb').read(); P=0x3a0000; R=random.Random(1); FW=open('/tmp/fw/fw.bin','rb').read(); orig=FW+R.randbytes(0x400000-len(FW)); B=im[0x5000:0x6000]; im=orig[:0x5000]+B+orig[0x6000:]
    put=blk(0x5000,B); back=blk(0x5000,orig[0x5000:0x6000])
    c=Chip(orig); print('talk',session(c,b'HI'+put),'right',bytes(c.d)==im,c.n); N=c.n; c=Chip(im); print('back',session(c,b'H'+back),'right',bytes(c.d)==orig,c.n); M=c.n
    print('refused',[session(Chip(orig),blk(a,bytes(4096))) for a in(0,0x4000,0x6000,0x367000,0x368000,0x3a0000,0x5800)])
    bad=t=0
    for start,job,n in((orig,put,N),(im,back,M)):
        for cut in range(1,n+1):
            for part in(0,.3,.5,.9):
                c=Chip(start,cut=cut,part=part); assert session(c,job) is None; t+=1; hurt=bytes(c.d); assert hurt[:0x5000]==orig[:0x5000] and hurt[0x6000:]==orig[0x6000:]
                for j,want in((back,orig),(put,im)):
                    d=Chip(hurt); a=session(d,j); bad+=a!=b'OK' or bytes(d.d)!=want
    print('power lost',t,'not repaired',bad)
