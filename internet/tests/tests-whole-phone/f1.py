from full import *
import re
src=open('/tmp/bt/win/t_web.py').read(); exec(src[src.index('class Prog'):src.index('class W(')])
IPH=bytes.fromhex('112233445566')
p=phone(); g=Prog(); pc=Win(g,listen=(23,),v=1); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
# wake the Bluetooth task once so that the radio part can start: as a message from the phone itself
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); 
for a in(0xf00db0d8,): p.mu.mem_write(a,struct.pack('<II',a,a))
try:
    p.press('3',4)
    print('HELLO' if g.hellos else 'no hello','calls',s.calls,[hex(x) for x in s.ops])
    p.press('ok',1); p.press('5',1); print('keys',g.keys); g.quit(pc); p.sec(2); p.ims.append(K.img(p)); p.sec(3); print('closed',g.downs)
    if len(sys.argv)>1: p.press('3',4); print('again',g.hellos); p.press('end',4); print('closed',g.downs)
finally: p.out('/tmp/bt/f1.png')
