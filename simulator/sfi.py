import struct
def attach(p,ID,log=False):
    """Serial flash controller: runs the command in its buffer when triggered."""
    B=0xa0140000; buf=bytearray(0x200); st={'wel':0,'ctl':0,'n':0}; p.sfi=st; st['ops']={}
    def cmd():
        o=p.regs.get(B+0x10,0); i=p.regs.get(B+0x14,0); c=buf[0]; a=(buf[1]<<16|buf[2]<<8|buf[3])&0x3fffff
        st['ops'][c]=st['ops'].get(c,0)+1; r=b'\0'*i; nor=p.nor
        if c==0x9f or c==0xaf: r=(ID+b'\0'*i)[:i]
        elif c==0x05: r=bytes([st['wel']<<1])*i
        elif c==0x06: st['wel']=1
        elif c==0x04: st['wel']=0
        elif c in(0x03,0x0b,0xeb,0xbb,0x6b): r=bytes(nor[a:a+i])
        elif c in(0x02,0x32,0x38):
            for k in range(o-4): nor[(a&~255)|((a+k)&255)]&=buf[4+k]
            sync(a&~255,256); st['wel']=0
        elif c in(0x20,0xd8,0x52):
            n={0x20:0x1000,0xd8:0x10000,0x52:0x8000}[c]; a&=~(n-1); nor[a:a+n]=b'\xff'*n; sync(a,n); st['wel']=0; st.setdefault('erased',set()).add(a)
        elif c==0x60 or c==0xc7: raise Exception('CHIP ERASE')
        elif i and c not in(0x35,0x15): print('  sfi cmd %02x out %d in %d'%(c,o,i))
        if log: print('sfi',buf[:o].hex(),i)
        buf[o:o+i]=r
    def sync(a,n):
        # the same flash seen through the cached address, except where the unpacked part lies
        return      # the unpacked part covers everything from 0x251200 on
    def ctl_w(a,v):
        if v&4 and not st['ctl']&4: cmd()
        st['ctl']=v; return True
    def ctl_r(a):
        v=st['ctl']&~3
        if v&4: v|=2
        return v
    p.wh[B]=ctl_w; p.rh[B]=ctl_r
    for k in range(0,0x200):
        def w(a,v,k=k): return True
    def bw(off,sz,v): buf[off:off+sz]=v.to_bytes(sz,'little')
    p.sfibuf=buf
