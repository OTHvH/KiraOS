from full import *
import re
src=open('/tmp/bt/win/t_web.py').read(); exec(src[src.index('class Prog'):src.index('class W(')])
from PIL import Image
im=Image.open('/tmp/bt/web/site/photo.png').convert('RGB').resize((240,272))
def raw(x,y,w,h):
    o=b'R'+struct.pack('<4H',x,y,w,h)
    for j in range(h):
        for i in range(w): r,g,b=im.getpixel((x+i,y+j)); o+=b'\xf0'+struct.pack('<H',(r>>3)<<11|(g>>2)<<5|b>>3)
    return o
class P2(Prog):
    def data(s,p,b):
        n=s.hellos; super().data(p,b)
        if s.hellos!=n:
            d=b''.join(raw(0,y,240,16) for y in range(0,48,16))+b'P'+struct.pack('<BH',100,20)+b'E'
            s.todo=[d[i:i+900] for i in range(0,len(d),900)]; s.sent=0; s.took=0
        t=struct.unpack('<I',b[1:5])[0] if len(b)==32 else 0; s.took=t
    def more(s,p):
        while getattr(s,'todo',None) and s.sent-s.took<6000: x=s.todo.pop(0); s.sent+=len(x); p.send(b'\1'+struct.pack('<H',len(x))+x)
        p.send(b'\2\0\0')
p=phone(sys.argv[1]); g=P2(); pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
def big(): 
    a=p.m32(0xF00D8F6C); n=0; tot=[]
    while a and p.m32(a)==0xCACACACA and n<50: tot.append((hex(a),hex(p.m32(a+8)),p.mu.mem_read(a+32,8))); a=p.m32(a+4); n+=1
    return tot
print('before',big())
alt=[0]
def ready(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready
p.hook(0x103847a0,lambda q:q.ret(0)); p.hook(0xf02a9f98,lambda q:q.w(15,0xf02a9f8d)); p.hook(0x1039c88c,lambda q:q.ret(0)); p.mu.ctl_flush_tb()
def lg(q): print('  largest asked',flush=True)
def pl(): return bytes(p.mu.mem_read(0xf00f2731,1))[0]
def browse():
    g.todo=[]
    p.press('3',7); print('screen',hex(p.m32(0xf010a5cc)),'hellos',g.hellos,'player',pl(),'lent',big(),flush=True)
    for i in range(60):
        g.more(pc); p.sec(.12)
        if not g.todo and i>25: break
    p.ims.append(K.img(p)); print("took",getattr(g,"took",None),'left',len(g.todo),big()); g.quit(pc); p.sec(1.5)
    p.press('end',2.5); print('after',big(),'player',pl(),g.downs,flush=True)
def page(n):
    p.press('ok',2)
    for i in range(3*n): p.press('down',.35)
    p.sec(1)
try:
    for a in sys.argv[3:]:
        print('==',a,flush=True)
        if a=="browse": page(2); browse()
        elif a[:4]=="page": page(int(a[4:]))
        else: k,_,t=a.partition(','); p.press(k,float(t or 1)); print('  screen',hex(p.m32(0xf010a5cc)),'player',pl(),[x[:2] for x in big()],flush=True)
finally: p.out(sys.argv[2])
