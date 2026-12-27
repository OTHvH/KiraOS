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
p=phone(); g=P2(); pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
def big(): 
    a=p.m32(0xF00D8F6C); n=0; tot=[]
    while a and p.m32(a)==0xCACACACA and n<50: tot.append((hex(a),hex(p.m32(a+8)),p.mu.mem_read(a+32,8))); a=p.m32(a+4); n+=1
    return tot
print('before',big())
try:
    p.press('3',7); print('hellos',g.hellos,'lent',big())
    for i in range(60):
        g.more(pc); p.sec(.12)
        if not g.todo and i>40: break
    p.ims.append(K.img(p)); print('sent',g.sent,'took',g.took,'left',len(g.todo),big())
    g.quit(pc); p.sec(1.5); p.ims.append(K.img(p)); print('closed',g.downs,'after',big())
    p.press('3',3); print('again',g.hellos,big()); p.press('end',3); print('after end',big(),g.downs); p.press('ok',1)
finally: p.out('/tmp/bt/g1.png')
