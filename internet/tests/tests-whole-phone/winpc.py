"""A pretend Windows PC on the phone's real Bluetooth stack: L2CAP + RFCOMM, both directions."""
import struct,sys
sys.path[:0]=['/tmp/pylib','/tmp/bt/web','/tmp/bt/pan']
T=[0]*256
for i in range(256):
    c=i
    for _ in range(8): c=c>>1^0xE0 if c&1 else c>>1
    T[i]=c
def fcs(b):
    c=0xff
    for x in b: c=T[c^x]
    return 0xff-c
SABM,UA,DM,DISC,UIH=0x3f,0x73,0x1f,0x53,0xef
class PC:
    """app: object with opened(pc), data(pc,b), closed(pc). listen: channels that take calls"""
    MAC=bytes.fromhex('998877665544')
    def __init__(s,app,listen=(),v=1,msc_late=0,frame=1011,credit=32,nopsm=0):
        s.app=app; s.listen=set(listen); s.v=v; s.q=[]; s.log=[]; s.ident=0x20; s.scid=None; s.mine=s.theirs=0; s.up=0; s.d=None; s.mux=0; s.calling=None; s.nopsm=nopsm; s.credit_give=credit; s.can=0; s.out=b''; s.fs=127; s.frame=frame; s.initiator=0; s.opened=0; s.now=0; s.maxdata=0
    def p(s,*a):
        a=("%.1f"%(s.now/1000),)+a
        t=' '.join(map(str,a)); s.log.append(t)
        if s.v: print('   PC:',t)
    def sig(s,c,i,d): s.q.append((1,struct.pack('<BBH',c,i,len(d))+d))
    def recv(s,d):
        n,cid=struct.unpack_from('<HH',d); d=d[4:]; assert n==len(d)
        if cid==1:
            while d:
                c,i,l=struct.unpack_from('<BBH',d); s.signal(c,i,d[4:4+l]); d=d[4+l:]
        elif cid==0x41: s.rf(d)
        else: s.p('data on unknown channel',hex(cid),d.hex())
    def signal(s,c,i,a):
        if c==2:
            psm,sc=struct.unpack('<HH',a); s.p('asked for psm',psm)
            if psm!=3 or s.nopsm: s.sig(3,i,struct.pack('<HHHH',0,sc,2,0)); return
            s.scid=sc; s.sig(3,i,struct.pack('<HHHH',0x41,sc,0,0)); s.ident+=1; s.sig(4,s.ident,struct.pack('<HHBBH',sc,0,1,2,1024)); s.mine=s.theirs=0
        elif c==3:
            dc,sc,r,st=struct.unpack('<HHHH',a); s.p('phone answers channel: result',r,'status',st)
            if r==0: s.scid=dc; s.mine=s.theirs=0; s.ident+=1; s.sig(4,s.ident,struct.pack('<HHBBH',dc,0,1,2,1024))
            elif r!=1: s.app.closed(s)
        elif c==4: s.p('settings',a.hex()); s.sig(5,i,struct.pack('<HHH',s.scid,0,0)); s.theirs=1; s.chk()
        elif c==5: s.p('my settings answered',a.hex()); s.mine=1; s.chk()
        elif c==6: s.p('L2CAP closed by phone'); s.sig(7,i,a); s.gone()
        elif c==7: s.p('L2CAP close answered'); s.gone()
        elif c==0x0a: t=a[0]|a[1]<<8; s.sig(0x0b,i,a+(b'\0\0'+(b'\x80\0\0\0' if t==2 else b'\x06'+b'\0'*7)))
        else: s.p('signal',c,a.hex())
    def gone(s):
        o=s.opened; s.up=s.mux=s.opened=0; s.d=None; s.can=0
        if o: s.app.closed(s)
    def chk(s):
        if s.mine and s.theirs and not s.up:
            s.up=1; s.p('L2CAP up')
            if s.initiator: s.fr(0,SABM,cmd=1)
    def call(s,ch):
        s.initiator=1; s.calling=ch; s.ident+=1; s.sig(0x0a,s.ident,b'\2\0'); s.ident+=1; s.sig(2,s.ident,struct.pack('<HH',3,0x41))
    def fr(s,dlci,ctl,data=b'',cmd=1,credit=None):
        cr=cmd if s.initiator else 1-cmd
        h=bytes([dlci<<2|cr<<1|1,ctl|(0x10 if credit is not None else 0)]); L=bytes([len(data)<<1|1]) if len(data)<128 else bytes([(len(data)&127)<<1,len(data)>>7])
        s.q.append((s.scid,h+L+(bytes([credit]) if credit is not None else b'')+data+bytes([fcs(h if ctl==UIH else h+L)])))
    def mc(s,typ,d,cmd=1): s.fr(0,UIH,bytes([typ<<2|cmd<<1|1,len(d)<<1|1])+d)
    def msc(s,cmd): s.mc(0x38,bytes([s.d<<2|3,0x8d]),cmd)
    def rf(s,b):
        dl=b[0]>>2; ctl=b[1]&~0x10; pf=b[1]>>4&1; k=3; n=b[2]>>1
        if not b[2]&1: n|=b[3]<<7; k=4
        if ctl==UIH and pf and dl: s.can+=b[k]; k+=1
        d=b[k:k+n]; assert len(b)==k+n+1,(len(b),k,n); assert fcs(b[:2] if ctl==UIH else b[:k])==b[-1],'fcs'
        if ctl!=UIH: s.p('rfcomm dlci',dl,{SABM&~16:'SABM',UA&~16:'UA',DM&~16:'DM',DISC&~16:'DISC'}[b[1]&~16])
        x=b[1]&~16
        if x==SABM&~16:
            if dl==0: s.mux=1; s.fr(0,UA,cmd=0)
            elif dl>>1 in s.listen: s.d=dl; s.fr(dl,UA,cmd=0); s.msc(1); s.begin()
            else: s.fr(dl,DM,cmd=0)
        elif x==UA&~16:
            if dl==0: s.mux=1; s.dd=s.calling<<1|0; s.mc(0x20,struct.pack('<BBBBHBB',s.dd,0xf0,7,0,s.frame,0,7))
            elif s.d is None: s.d=dl; s.msc(1); s.begin()
            else: s.p('close answered'); s.d=None; s.opened=0; s.app.closed(s)
        elif x==DM&~16: s.p('REFUSED'); s.d=None; s.app.closed(s)
        elif x==DISC&~16:
            s.fr(dl,UA,cmd=0)
            if dl and s.opened: s.opened=0; s.d=None; s.app.closed(s)
        elif dl==0:
            t,c,m=d[0]>>2,d[0]>>1&1,d[2:]
            if t==0x20:
                dd,cl,pr,_,fs,_,k=struct.unpack('<BBBBHBB',m); s.p('settings of dlci',dd,'cl',hex(cl),'frame',fs,'credits',k,'cmd',c)
                if c: s.fs=min(fs,s.frame); s.can=k if cl==0xf0 else 999; s.mc(0x20,struct.pack('<BBBBHBB',dd,0xe0,pr,0,s.fs,0,7),0)
                else: s.fs=fs; s.can=k; s.fr(dd,SABM,cmd=1)
            elif t==0x38: 
                s.p('modem status',m.hex(),'cmd',c)
                if c: s.mc(0x38,m,0)
            else: s.p('mux',hex(t),c,m.hex())
        else:
            s.maxdata=max(s.maxdata,len(d))
            if d: s.app.data(s,d); s.fr(dl,UIH,b'',credit=1)
        s.push()
    def begin(s): s.opened=1; s.p('OPEN'); s.fr(s.d,UIH,b'',credit=s.credit_give); s.app.opened(s)
    def send(s,b): s.out+=b; s.push()
    def push(s):
        while s.out and s.can>0 and s.d is not None and s.opened: s.fr(s.d,UIH,s.out[:s.fs]); s.out=s.out[s.fs:]; s.can-=1
    def hang(s): 
        if s.d is not None: s.fr(s.d,DISC,cmd=1)
    def tick(s,now): s.now=now
