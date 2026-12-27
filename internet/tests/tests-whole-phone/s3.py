import re
src=open('/tmp/bt/win/g1.py').read(); exec(src.split("p=phone();")[0])
import math
STEP=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
class Enc:
    v=0;i=0;t=0
    def piece(s,n):
        h=struct.pack('<HhB',n,s.v,s.i); o=bytearray()
        for _ in range(n):
            b=0
            for k in range(2):
                x=int(9000*math.sin(2*math.pi*500*s.t/16000)); s.t+=1
                d=x-s.v; c=8 if d<0 else 0; m=min(7,int(abs(d)*4/STEP[s.i])); c|=m
                q=STEP[s.i]*(2*m+1)>>3; s.v=max(-32768,min(32767,s.v+(-q if c&8 else q))); s.i=max(0,min(88,s.i+[-1,-1,-1,-1,2,4,6,8][m])); b|=c<<4*k
            o.append(b)
        return b'A'+h+bytes(o)
E=Enc()
class P3(P2):
    def data(s,p,b):
        n=s.hellos; super().data(p,b)
        if s.hellos!=n: print('version',b[30]&7); s.todo=s.todo
p=phone(); g=P3(); pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
hs={}; calls=[]
def rh(q):
    h=q.r(0)
    if q.m32(h+12)==0x08000000: hs['h']=h; hs['n']=hs.get('n',0)+1
p.hook(0x100303bc,rh); p.hook(0x103cafac,lambda q:calls.append(('play',round(q.us/1e6,2),[hex(q.r(i)) for i in range(4)],[q.m32(q.r(13)+4*i) for i in range(4)]))); p.hook(0x1038a45c,lambda q:calls.append(('stop',round(q.us/1e6,2))))
out=bytearray(); prev=None; t0=None
def eat():
    # what the sound part does later on: read on, from the file, as time passes
    global prev
    h=hs.get('h')
    if not h or p.m32(h+16)>=p.m32(h+12): return 0
    base,_,pos=[p.m32(h+8+4*i) for i in range(3)]
    if prev is None: prev=p.us; out.extend(p.mu.mem_read(base,pos)); return pos
    n=int((p.us-prev)*0.032)&~1; prev+=n/0.032
    out.extend(p.mu.mem_read(base+pos,n)); p.mu.mem_write(h+16,struct.pack('<I',pos+n)); return pos+n
try:
    p.press('3',7); print('hellos',g.hellos,'lent',hex(p.m32(0xF00D8F6C)))
    for i in range(40): 
        g.more(pc); p.sec(.1)
        if not g.todo: break
    print('picture sent',g.sent,'took',g.took); T=p.us; sent=0
    p.mu.mem_write(0xF015B5F3,b'\0'); p.mu.mem_write(0xF0157E20,b'\7'); p.mu.mem_write(0xF0157E08,b'\1')
    for i in range(int(sys.argv[1]) if len(sys.argv)>1 else 40):
        due=int((p.us-T)*0.008)
        while sent<due and g.sent-g.took<6000: d=E.piece(256); g.todo=[d]; sent+=256; g.more(pc) if g.sent-g.took<6000 else 0
        eat(); p.sec(.1)
        if i%10==9: h=hs.get('h'); print(i,'sent',sent,'handle',h and hex(h),[hex(p.m32(h+8+4*k)) for k in range(3)] if h else '','took',g.took,g.sent,flush=True)
    print(calls); print('state',p.mu.mem_read(0xF015B5F0,8).hex()); p.ims.append(K.img(p))
    p.sec(6); print('quiet for 6 s:',calls[1:],'state',p.mu.mem_read(0xF015B5F0,8).hex())
    p.press('end',3); print('closed'); 
finally:
    import wave; w=wave.open('/tmp/bt/s3.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(bytes(out[44:])); w.close(); p.out('/tmp/bt/s3.png'); print(len(out))
