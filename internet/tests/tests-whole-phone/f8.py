from full import *
import re
src=open('/tmp/bt/win/t_web.py').read(); exec(src[src.index('class Prog'):src.index('class W(')])
IPH=bytes.fromhex('112233445566')
p=phone(); g=Prog(); pc=Win(g,listen=(23,),v=1); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
# wake the Bluetooth task once so that the radio part can start: as a message from the phone itself
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\0'); 
for a in(0xf00db0d8,): p.mu.mem_write(a,struct.pack('<II',a,a))
try:
    for k in '34': p.press(k,3); p.press('back',1.5)
    print('still runs, radio not touched',s.ops)
finally: p.out('/tmp/bt/f8.png')
