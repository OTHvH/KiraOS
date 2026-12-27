import sys
from boot import *
import keys as K
from PIL import Image
p=Phone(); fatal_hooks(p); p.dsp(); p.load('h7.snap'); p.down.clear(); K.sdattach(p)
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
def press(k,t=.4): p.key(K.KN[k],True); sec(.1); p.key(K.KN[k],False); sec(t)
import re
names=re.search(r'enum \{ (H_OPEN.*?)\}',open('/tmp/v6/sys/nk.h').read(),re.S).group(1).replace('\n',' ').split(',')
H=[n.strip() for n in names].index('H_MENU'); ims=[]
snap=lambda:ims.append(K.img(p).crop((0,0,240,320)))
press('side',.6)
for st in (eval(sys.argv[3]) if len(sys.argv)>3 else range(5)):
    p.mu.mem_write(sy['home_state']+2*H,struct.pack('<H',st)); press('end',1); press('ok',2.5); snap()
    for i in range(int(sys.argv[1])): press(sys.argv[2],.7)
    sec(1); snap(); press('up',1); snap()
o=Image.new('RGB',(5*250,3*330))
for i,m in enumerate(ims): o.paste(m,(i//3*250,i%3*330))
o.save('/tmp/vis.png'); print('ok')
