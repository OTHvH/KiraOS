from full import *
import re
src=open('/tmp/bt/win/t_web.py').read(); exec(src[src.index('class Prog'):src.index('class W(')])
IPH=bytes.fromhex('112233445566')
p=phone(); g=Prog(); pc=Win(g,listen=(23,),v=1); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
# wake the Bluetooth task once so that the radio part can start: as a message from the phone itself
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); 
for a in(0xf00db0d8,): p.mu.mem_write(a,struct.pack('<II',a,a))
try:
    p.press('3',1); p.press('back',5.5)
    for t in(2,.3,.1,1,3,.6):
        h=g.hellos; p.press('3',2.2); ok=g.hellos-h; p.press('back',.3); k=g.keys[-1:]; g.quit(pc); p.sec(.6+t); print('opened, new hellos',ok,'last key',k,'closed',g.downs,'then waits',t,'s',flush=True)
    print('hellos',g.hellos,'closed',g.downs)
finally: p.out('/tmp/bt/f9.png')
