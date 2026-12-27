"""Our Bluetooth part with the phone's real RFCOMM code: connect, send, ask, close, connect again."""
import struct,subprocess,sys,random
from rf import *
T=[0]*256
for i in range(256):
    c=i
    for _ in range(8): c=c>>1^0xE0 if c&1 else c>>1
    T[i]=c
def fcs(b):
    c=0xff
    for x in b: c=T[c^x]
    return 0xff-c
p=RF(); u=p.u; DEV=0xF0020000; CID=0x41; CH=0xF0021000; EV=0xF0022000; BUF=0xF0023000; sent=[]
def l2send(r):
    k=r[1]; hl=p.r(k+0x23,1); tail=p.r(k+0x1c,2); d=p.r(k+0xc,2)
    b=bytes(u.mem_read(k+0x32-hl,hl))+(bytes(u.mem_read(p.r(k+8),d)) if d else b'')+(bytes(u.mem_read(p.r(k+0x18),tail)) if tail else b'')
    sent.append(b); p.pend.append(k); return 2
p.stub(0x10367130,l2send)
def l2(ev,ptr=0,n=0,st=0):
    p.w(EV,ev,1); p.w(EV+2,st,2); p.w(EV+4,DEV); p.w(EV+0xc,n,2); p.w(EV+0x10,ptr); p.call(0x102dc3a9,CID,EV)
def flush():
    while p.pend: l2(6,p.pend.popleft())
def frame(dlci,ctl,data=b'',cr=1,credit=None):
    h=bytes([dlci<<2|cr<<1|1,ctl]); L=bytes([len(data)<<1|1]) if len(data)<128 else bytes([(len(data)&127)<<1,len(data)>>7])
    b=h+L+(bytes([credit]) if credit is not None else b'')+data+bytes([fcs(h if ctl&0xef==0xef else h+L)])
    u.mem_write(BUF,b); l2(5,BUF,len(b)); flush()
def show(t):
    print(t); [print('   phone sends',x.hex(' ')) for x in sent]; print('   ',p.log); p.log.clear(); o=sent[:]; sent.clear(); return o
NOW=[1000]
u.mem_map(0xA0180000,0x1000); p.w(0xA0180104,NOW[0])
assert p.call(0x102cf521)==0
for a in(0xF0166A88,0xF00DB124): p.w(a,a); p.w(a+4,a)
p.call(0x1035561d,CH); p.call(0x102d9fe1)
ch=p.r(0xF0166A70); num=p.r(0xF0166A66,1); print('listening',hex(ch),'callback',hex(p.r(ch+8)),'number',num); assert ch==CH
# our part, as the app puts it there
b=open('out/link.bin','rb').read(); b+=b'\0'*(-len(b)%4); L=0xF0030000; AREA=0xF0040000; RING=0xF0041000; ent=int([l.split()[0] for l in subprocess.check_output(['arm-none-eabi-nm','out/link.elf'],text=True).splitlines() if l.endswith(' event')][0],16)
u.mem_write(L,b); u.mem_write(AREA,b'0123456789abcdef'); u.mem_write(L+44,b'0123456789abcdef')
O={n:4*i for i,n in enumerate('magic entry alive beat open in out start sessions ring area'.split())}; assert O['area']==40
g=lambda n:p.r(L+O[n])
def st(n,v): p.w(L+O[n],v)
st('entry',ent); st('ring',RING); st('area',AREA); st('beat',NOW[0]); st('alive',1); p.w(ch+8,L+ent|1)
orig=[]; u.hook_add(UC_HOOK_CODE,lambda *a:orig.append(p.r(u.reg_read(UC_ARM_REG_R1),1)),begin=0x102ccddc,end=0x102ccddc)
D=num*2
def connect():
    l2(1); l2(2); show('L2CAP up')
    frame(0,0x3f); show('SABM 0')
    frame(0,0xef,bytes([0x83,0x11,D,0xf0,7,0,*struct.pack('<H',600),0,7])); show('parameters')
    frame(D,0x3f); show('SABM %d'%D)
    global hello
    frame(0,0xef,bytes([0xe3,5,D<<2|3,0x8d])); frame(0,0xef,bytes([0xe1,5,D<<2|3,0x8d]),cr=1); hello=[x for x in show('modem status') if len(x)>32 and x[-33]==0xa5 and x[-2]==0x5a]
def gone(why):
    print(why); 
def ask(credit=None):
    sent.clear(); frame(D,0xff if credit is not None else 0xef,b'\2\0\0',credit=credit); r=[x for x in sent if x[0]>>2==D]; sent.clear(); return r
connect(); assert g('open')==1,'not open'; assert hello,'no hello'
print('credits at the PC side start'); d=bytes(random.Random(3).randrange(256) for _ in range(9000))
# in pieces that do not fit the frames, as Windows cuts them
stream=b''; left=d[:8000]
while left: k=random.randrange(1,900); x,left=left[:k],left[k:]; stream+=bytes([1])+struct.pack('<H',len(x))+x
credits=0; nf=0
while stream: x,stream=stream[:500],stream[500:]; frame(D,0xef,x); nf+=1
assert g('in')-g('start')==8000; R=bytes(u.mem_read(RING,8192)); assert R[:8000]==d[:8000]; print('8000 bytes right in',nf,'frames')
tot=sum(x[3 if x[2]&1 else 4] for x in sent if x[0]>>2==D and x[1]==0xff); print('credits given back',tot); assert tot>=nf-6
st('out',g('out')+5000); 0
r=ask(); print('answer',r[0].hex(' ')); a=r[0][-33:-1]; assert a[0]==0xa5 and struct.unpack('<I',a[1:5])[0]==5000 and a[30]==1 and a[31]==0x5a
for i in range(5): assert len(ask(credit=2))>=1
print('orig calls',orig); assert not orig
# the PC goes away
sent.clear(); frame(D,0x53); show('PC closes'); print('open',g('open'),'orig',orig); assert g('open')==0
frame(0,0x53); l2(4); show('L2CAP down')
print('still listening',p.r(0xF0166A70)==ch,hex(p.r(ch+8)))
connect(); assert g('open')==1 and g('sessions')==2; c=ask()[0][-32:-28].hex(); print('second connection fine; consumed',c); assert c=='00000000'
# the app is gone while connected: overwritten
u.mem_write(AREA,b'X'); sent.clear(); w=g('in'); frame(D,0xef,b'\1\5\0hello'); show('app gone, data comes'); assert g('in')==w
frame(D,0x73); show('PC says yes to closing'); l2(4); show('down'); print('open',g('open')); assert g('open')==0
# without the app the phone's own function gets everything
p.stub(0x102ccddc,lambda r:p.log.append('phone\'s own function: event %d'%p.r(r[1],1)) or 0)
l2(1); l2(2); frame(0,0x3f); frame(0,0xef,bytes([0x83,0x11,D,0xf0,7,0,*struct.pack('<H',600),0,7])); p.log.clear(); frame(D,0x3f); print(p.log); assert "phone's own function: event 1" in p.log
print('ALL FINE')
