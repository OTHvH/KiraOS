import sys
from boot import *
import keys as K
p=Phone(); fatal_hooks(p); p.dsp(); p.load('h7.snap'); p.down.clear(); K.sdattach(p)
def sec(t):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(75,2.0,cb=cb)
    except StopIteration: pass
def press(k,t=.4): p.key(K.KN[k],True); sec(.1); p.key(K.KN[k],False); sec(t)
press('side',.6); press('ok',2)
for i in range(6): press('down')
if len(sys.argv)>1:      # Photos first, with a better photo looked at and left
    for k,t in(('1',8),('2',5),('ls',9),('rs',3),('back',3),('back',3)): press(k,t)
sec(1); K.img(p).save('/tmp/page3.png'); p.save(sys.argv[1] if len(sys.argv)>1 else 'p390.snap'); print('ok')
