import sys; sys.argv=['x','zz']
from t_road import *
import subprocess
SYM={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['arm-none-eabi-nm','/tmp/bt/web/out/road/road.elf'],text=True).splitlines()}
RB=LENT+4*240*320+8+512+0x18000+0x2000+0x2000+12
def rs(s,n,o=0,z=4): return s.b.r(RB+SYM[n]+o,z)
def feed2(s):
    L=s.blocks[0][0]; q=(rs(s,'state',0,1),rs(s,'net',64,1),rs(s,'net',8),rs(s,'part'),rs(s,'left'),s.b.r(L+0x34),s.b.r(L+0x38),s.b.r(L+0x30))
    if q!=getattr(s,'lq',0): s.lq=q; print(int(s.now),'state,line,why,part,left,in,out,open',q)

    pr=s.phone.program
    s.k=getattr(s,'k',0)+1
    if s.k%40==0: print(int(s.now),'sent',pr.sent,'taken',pr.taken,'out',len(pr.conn['out']),'insent',pr.conn.get('sent'),'win',pr.conn['win'],'lk',s.b.r(s.blocks[0][0]+0x10+0),'tcp',list(s.phone.tcp),'lost',s.b.r(s.blocks[-1][0]+32))
    if s.k>800: s.queue.append(KEY['END'])
    return feed(s)
p=Phone(NOKIA,{},v=1); go('d',[hello,when('c'),big,feed2,'END'],p)
