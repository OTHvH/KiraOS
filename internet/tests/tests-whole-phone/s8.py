import sys; sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win']; import webdir
"""The microphone through the whole phone: its own recorder, our app, its own Bluetooth."""
src=open('/tmp/bt/win/g1.py').read(); exec(src.split("p=phone();")[0])
from ima import blocks
class P4(P2):
    ask=2
    def data(s,p,b):
        s.raw=getattr(s,'raw',b'')+b
        while len(s.raw)>=32:
            a=s.raw; assert a[0] in(0xA5,0xA6),a[:40].hex()
            if a[0]==0xA5: s.raw=a[32:]; super().data(p,a[:32]); s.ver=a[30]&7; continue
            if len(a)<35: return
            n=struct.unpack_from('<H',a,33)[0]
            if len(a)<35+n: return
            s.raw=a[35+n:]; s.state.append(a[32]); s.voice+=a[35:35+n]; s.big=max(s.big,n); s.took=struct.unpack('<I',a[1:5])[0]
    voice=b''; state=[]; big=0
def cmd(g,pc,x): g.sent+=len(x); pc.send(b'\1'+struct.pack('<H',len(x))+x)
p=phone(); g=P4(); g.state=[]; pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
calls=[]
p.hook(0x103EFA60,lambda q:calls.append(('record',round(q.us/1e6,2),hex(q.r(1))))); p.hook(0x10407BEC,lambda q:calls.append(('stop',round(q.us/1e6,2))))
R=0xF00C7548; data=blocks(600,30); 
def rec(end):
    global sent
    p.mu.mem_write(0xF015B5F3,b'\0'); cmd(g,pc,b'M\1'); n0=len(g.voice); g.state=[]; pos=0; t=None
    for i in range(400):
        p.sec(.05); buf=p.m32(R+0x2C); size=p.mu.mem_read(R+0x30,4); size=struct.unpack('<I',size)[0]
        if p.mu.mem_read(0xF015B5F3,1)[0] in(3,4) and buf:
            if t is None: t=p.us; print('recorder: buffer',hex(buf),'size',hex(size),'at',hex(p.m32(R+0x34)))
            want=min(len(data),int((p.us-t)*0.008111))&~1
            while pos<want: w=(30+pos//2)%size; p.mu.mem_write(buf+2*w,data[pos:pos+2]); pos+=2
            p.mu.mem_write(R+0x34,struct.pack('<I',(30+pos//2)%size))
        pc.send(b'\3\0\0')
        if t and p.us-t>end*1e6: break
    v=g.voice[n0:]; print('states',sorted(set(g.state)),'made',pos,'got',len(v),'the same:',v==data[:len(v)],'biggest answer',g.big,calls)

L=[]
p.hook(0xF02C62D8,lambda q:L.append(('alloc',q.r(0))))
p.hook(0x10036034,lambda q:L.append(('open',q.r(1))))
old=p.mu.mem_read
try:
    p.press('3',7); print(L[:6]); print('hellos',g.hellos,'version',getattr(g,'ver',0),'film bit',flush=True)
    L=p.m32(0xF00D8F6C); b=L; lent=0
    for i in range(50):
        if not b: break
        if p.m32(b+32)==0x42574B4E: lent=b+32; print('lent',hex(lent)); break
        b=p.m32(b+4)
    d=open('/tmp/sp/w.film','rb').read(); print('bytes',len(d)); t=p.us
    for i in range(0,len(d),700):
        cmd(g,pc,d[i:i+700])
        for k in range(100):
            p.sec(.02); pc.send(b'\3\0\0')
            if g.sent-g.took<4000: break
    pc.send(b'\3\0\0'); p.sec(.3); pk=lent+4*240*320+8+512+0x18000; fc=(pk+0x2000+0x800+31)&~31; print('ver',g.ver,p.mu.mem_read(fc+20,16).hex(), 'in',p.mu.mem_read(pk,8).hex(), 'sizes',hex(p.m32(0xF02BB640)))
    p.sec(1); f=bytes(p.mu.mem_read(lent+8+2*240*320,130560)); m=open('/tmp/sp/w.got','rb').read(); print('same',f==m,'took',g.took,g.sent)
    p.ims.append(K.img(p)); p.press('end',3); print('closed',g.downs,'list',hex(p.m32(0xF00D8F6C)))
finally: p.out('/tmp/bt/s8.png')
