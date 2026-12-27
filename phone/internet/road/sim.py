"""WEB.APP with both roads in an ARM emulator, the phone's own Bluetooth code in a second one, a pretend iPhone with a program on port 1082."""
import sys,struct,os,shutil,tempfile,socket,time
sys.path[:0]=['/tmp/pylib','/tmp/ipt','/tmp/bt/web']
import t_pan; from t_pan import *
LENT=0xF0190000; ROOM=4*240*320+8+512+0x18000+0x2000+0x2000+0x4C00
t_pan.APP='/tmp/bt/web/out/WEB.APP'
def hx(b): return bytes(b).hex()
class Road(World):
    limit=400000; noops=1; real=False
    def tree(s,p):
        if p==s.card and not os.path.isdir(p+'/WEB'):
            os.mkdir(p+'/WEB'); [shutil.copy('/tmp/bt/web/out/'+n,p+'/WEB/'+n) for n in('FILM.BIN','ROAD.BIN') if n not in s.leave]
        return super().tree(p)
    leave=()
    def __init__(s,*a,**k):
        s.taken=0; s.blocks=[]; s.down=0; super().__init__(*a,**k); u=s.u; b=s.b
        for x in(0x102D9FE0,): b.stub(x,lambda r:0)
        CH=0xF0021000; b.w(0xF0166A70,CH); b.w(CH+8,0x102CCDDD)
        b.w(0xF00D8F6C,0)
        def ph(f):
            def h(u,a,n,_): u.reg_write(UC_ARM_REG_R0,f(u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R2)))
            return h
        def alloc(n,t): assert n==ROOM and not s.taken,(n,ROOM); s.taken=t; u.mem_write(LENT,b'\xA5'*n); return LENT
        def free(p,_): assert p==LENT and s.taken; s.taken=0; return 0
        s.enough=1; u.hook_del(s.hw); u.hook_add(UC_HOOK_MEM_WRITE,s.wr,begin=0,end=LENT-1); u.hook_add(UC_HOOK_MEM_WRITE,s.wr,begin=LENT+ROOM,end=0xffffffff)
        for a,f in {0xF02C62D8:alloc,0xF02C6630:free,0xF02BB640:lambda *a:795000 if s.enough else 100000}.items(): u.mem_write(a,b'\x70\x47'); u.hook_add(UC_HOOK_CODE,ph(f),begin=a,end=a)
        b.w(0xF015B5F3,0,1)
    def h_held(s,r,t): return s.down
    said=b''
    def h_mic(s,r,t):           # its recorder: random bytes, 8 KB a second
        import random
        if r[0]==2: return 1 if s.rec else 0
        if r[0]==1: s.rec=s.now or 1; s.all=b'\0'*60+random.Random(5).randbytes(200000); s.recn=60; s.b.w(0xF00C7574,0xF0180000); s.b.w(0xF00C7578,0x1d80); s.b.w(0xF00C757C,30); s.said=b''; return 1
        s.rec=None; return 1
    rec=None
    def record(s):
        if not s.rec: return
        n=60+int((s.now-s.rec)*8.112)//2*2
        while s.recn<n: o=s.recn%0x3b00; k=min(n-s.recn,0x3b00-o); s.b.u.mem_write(0xF0180000+o,s.all[s.recn:s.recn+k]); s.recn+=k
        s.said=s.all[60:n]; s.b.w(0xF00C757C,(s.recn//2)%0x1d80)
    def step(s,*a): s.record(); return super().step(*a)
    def getmem(s,u,*_): n=u.reg_read(UC_ARM_REG_R0); assert n<=2048; a=s.b.alloc([n]); s.blocks.append((a,n)); u.reg_write(UC_ARM_REG_R0,a)
    def wr(s,u,t,a,n,v,_):
        if any(p<=a<p+q for p,q in s.blocks) or a==0xF0021008 or s.taken and LENT<=a and a+n<=LENT+ROOM: return
        super().wr(u,t,a,n,v,_)
    def take_back(s):
        s.b.call(s.taken,LENT); s.taken=0; s.u.mem_write(LENT,b'\x5A'*ROOM); s.enough=0; return True
class Program:
    """A small stand-in for the program on the iPhone"""
    def __init__(p,v=1): p.open=True; p.conn=None; p.v=v; p.answers=[]; p.calls=0
    def call(p,sp): p.calls+=1; p.conn=None; return p.open
    def got(p,c,d):
        if p.conn is not c: p.conn=c; p.buf=b''; p.sent=0; p.first=1; p.answers=[]
        p.buf+=d
        while len(p.buf)>=32:
            k=32
            if p.buf[0]==0xA6:
                if len(p.buf)<35 or len(p.buf)<35+(p.buf[33]|p.buf[34]<<8): return
                k=35+(p.buf[33]|p.buf[34]<<8); p.states=sorted(set(getattr(p,'states',[]))|{p.buf[32]}); p.snd=getattr(p,'snd',b'')+p.buf[35:k]
            a,p.buf=p.buf[:32],p.buf[k:]; assert a[0] in(0xA5,0xA6) and a[31]&0xFE==0x5A,a.hex(); p.answers.append(a); p.taken=struct.unpack_from('<I',a,1)[0]; assert p.taken<=p.sent,(p.taken,p.sent)
            if p.first: p.first=0; p.hello(a)
    def say(p,b): 
        p.sent+=len(b)
        while b: k=b[:1500]; b=b[1500:]; p.conn['out']+=bytes([1])+struct.pack('<H',len(k))+k
        p.phone.push(p.conn)
    def ask(p): p.conn['out']+=b'\2\0\0'; p.phone.push(p.conn)
    def gone(p,sp): p.lost=getattr(p,'lost',0)+1
    def hello(p,a): p.say(b'L\0\x05Hello'+b'L\2\4Left'+b'L\3\4Back')
