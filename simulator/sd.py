# SD card in the simulator: classic MediaTek card registers, card contents from a folder (fatimg.Card)
import struct,collections,os
from fatimg import Card
class SD:
    def __init__(t,p,src,**k):
        t.p=p; t.c=Card(src,**k); t.log=collections.Counter(); t.tr=[]; t.reset(); t.arg=0; t.resp=[0]*4; t.sta=t.dsta=0; t.fifo=bytearray(); t.wr=None; t.more=None; t.ints=0; t.w=0; t.multi=False
        B=0xa0130000; t.B=B
        for o in range(0,0x100,4):
            p.rh[B+o]=(lambda o:lambda a:t.rdo(o))(o); p.wh[B+o]=(lambda o:lambda a,v:t.wrt(o,v))(o)
        t.lastst=None
        def start(a,v):
            # a time slice can also end inside this write; the phone then starts the same transfer again (seen as the same
            # sectors written twice, the second time into the next cluster)
            k=(v,p.regs.get(0xa007022c,0),p.regs.get(0xa0070210,0))
            if v&0x8000 and not os.environ.get('OLDSIM') and t.lastst==k: t.log['dma again']+=1; return True
            t.lastst=k if v&0x8000 else None
            t.nst=getattr(t,'nst',0)+1
            if os.environ.get('STOPEVERY') and t.nst%int(os.environ['STOPEVERY'])==0 and v&0x8000: p.mu.emu_stop()   # on purpose, to test the note above
            t.ev.append(('DMA',hex(v),hex(p.regs.get(0xa0070210,0)),len(t.fifo),t.gn,p.ticks))
            p.regs[a]=v
            if v&0x8000: t.dma=True; t.pump()
            return True
        t.dma=False; p.wh[0xa0070218]=start; p.rh[0xa0070230]=0
        t.last_rd=None; t.replay=0; t.gn=0; t.ev=collections.deque(maxlen=400)
        go=p.go
        def go2(pc,ms):
            # a time slice can end inside a read, and the phone then does the same read again
            if t.last_rd and t.last_rd[0]==pc: t.replay=1; t.log['again']+=1
            t.gn+=1; go(pc,ms)
        p.go=go2
    def rdo(t,o):
        pc=t.p.r(15)&~1
        if t.replay:
            t.replay=0
            if t.last_rd[0]==pc and t.last_rd[1]==o: v=t.last_rd[2]; t.last_rd=None; return v
        if o!=0xc: t.last_cmd=None
        v=t.rd(o); t.last_rd=(pc,o,v)
        if o==0x44 and v==0 and t.ev and t.ev[-1][:3]==('r',hex(pc),'0x44'): return v
        t.ev.append(('r',hex(pc),hex(o),hex(v),t.gn,t.p.ticks)); return v
    def pump(t):
        if t.dma and os.environ.get('DD'): pass
        # the memory channel used by the card: moves the whole amount as soon as the card has data
        if not t.dma: return
        g=lambda o:t.p.regs.get(0xa0070200+o,0); n=g(0x10)*(1<<(g(0x14)&3)); ad=g(0x2c); rd=g(0x14)>>18&1
        if rd:
            if not t.fifo and not t.more: return
            while len(t.fifo)<n and t.more: t.more()
            t.p.mu.mem_write(ad,bytes(t.fifo[:n])); del t.fifo[:n]
        else:
            if t.wr is None: return
            t.put(bytes(t.p.mu.mem_read(ad,n)))
        t.dma=False; t.log['dma']+=1
        if g(0x14)&0x8000: t.p.pend.add(0x13)
    def reset(t): t.st='idle'; t.app=0; t.tries=0
    def multir(t): return bool(t.more)
    def irq(t,b):
        t.ints|=b; 
        if t.ints and t.p.regs.get(t.B+0xc,0)>>16&0 or t.on(b): t.p.pend.add(0x1a)
    def on(t,b): return True
    def rd(t,o):
        g=t.p.regs.get(t.B+o,0)
        if o==0: return g&~2
        if o==4:
            n=len(t.fifo)
            if t.wr is not None: return 4   # room, asks for data
            return (4 if n else 0)|(2 if not n else 0)|(1 if n>=64 else 0)|(min(n//4,15)<<4)
        if o==0x10:
            if len(t.fifo)<4 and t.more: t.more()
            v=struct.unpack('<I',bytes(t.fifo[:4]).ljust(4,b'\0'))[0]; del t.fifo[:4]; return v
        if o==0xc: v=t.ints; t.ints=0; return v
        if o==0x2c: return 0
        if o==0x40: return t.sta
        if o==0x44:
            if t.fifo and not t.multir() or t.wr is not None and len(t.wr): return 0
            return t.dsta
        if 0x30<=o<0x40: return t.resp[(o-0x30)//4]
        return g
    def wrt(t,o,v):
        t.p.regs[t.B+o]=v
        if o==0 and v&2: t.fifo=bytearray()
        if o==0x10 and t.wr is not None: t.put(struct.pack('<I',v&0xffffffff))
        if o==0x28: t.arg=v&0xffffffff
        if o==0x24: t.cmd(v)
        return True
    def put(t,b):
        t.wr+=b
        while len(t.wr)>=512:
            t.c.sec[t.w]=bytes(t.wr[:512]); del t.wr[:512]; t.log['write']+=1; t.last=t.w; t.w+=1
            if not t.multi: t.wr=None; t.dsta=1; t.st='tran'; t.irq(2); break
    def cmd(t,v):
        t.ev.append(('CMD',v&63,hex(t.arg),hex(t.p.r(14)),t.gn,t.p.ticks))
        if v&63==0 and os.environ.get('EV'): print(*[e for e in list(t.ev)[-230:] if e[2] not in ('0x0','0x20','0x8')],sep='\n',flush=True); print('----')
        n=v&63; a=t.arg; app=t.app; t.app=0; t.log[('A' if app else '')+str(n)]+=1; t.sta=1; t.dsta=0; t.irq(4); R=t.resp
        if len(t.tr)<9000: t.tr.append((n,app,hex(v),hex(a),hex(t.p.regs.get(t.B,0)),hex(t.p.regs.get(t.B+0x20,0))))
        R[0]=0x900 if t.st=='tran' else 0x700
        def data(b): t.fifo=bytearray(b); t.dsta=1; t.irq(2); t.pump()
        if n==0: t.reset(); return
        if n==8:
            if t.st!='idle': data(b'\0'*512); return
            R[0]=a&0xfff; return
        if n==55: t.app=1; R[0]=0x120; return
        if app and n==41: t.tries+=1; R[0]=0xc0ff8000; t.st='ready'; return
        if n==5 or n==1 or n==52: t.sta=2; return
        if n==2: t.st='ident'; R[:]=[0x11223344,0x55667788,0x4e435344,0x1b534d41]; return
        if n==3: t.st='stby'; R[0]=0xaaaa0520; return
        if n==9:
            csd=(1<<126)|(0x0e<<112)|(0x32<<96)|(0x5b5<<84)|(9<<80)|(119999<<48)|(1<<46)|(0x7f<<39)|(2<<26)|(9<<22); R[:]=[csd>>(32*i)&0xffffffff for i in range(4)]; return
        if n==10: R[:]=[0x11223344,0x55667788,0x4e435344,0x1b534d41]; return
        if n==7: t.st='tran' if a else 'stby'; return
        if app and n==51: data(bytes.fromhex('0235800000000000')); return
        if app and n in(13,): data(b'\x80'+b'\0'*63); return
        if n==6 and not app: data(b'\0'*64); return
        if n==13: R[0]=0x900 if t.st=='tran' else 0xd00; return
        if n==12: t.st='tran'; t.more=None; t.fifo=bytearray(); t.wr=None; t.dsta=1; return
        if n==17: data(t.c.read(a)); return
        if n==18:
            t.w=a
            def more(): t.fifo+=t.c.read(t.w); t.w+=1
            more(); t.more=more; t.dsta=1; t.irq(2); t.pump(); return
        if n in(24,25): t.wr=bytearray(); t.multi=n==25; t.w=a; t.st='rcv'; t.dsta=1; t.pump(); return
