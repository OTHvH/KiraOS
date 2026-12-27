# the look changes by itself at sunrise and sunset; sun9.py out.png
import sys
OUT=sys.argv[1]; sys.argv=['x','h7.snap','x']
src=open('lon.py').read().split("for k in sys.argv[3:]:\n    k,_")[0]
exec(src.replace("print('   LAMP'","0 and print('   LAMP'").replace("print('  level'","0 and print('  level'"))
from PIL import Image
now=[[0,30,21,25,4,12,26]]
for i,a in enumerate((0x14,0x18,0x1c,0x20,0x24,0x28,0x2c)): p.rh[0xa0710000+a]=(lambda i:lambda ad:now[0][i])(i)
ims=[]
def st9(n): print(n,'mode',p.m32(sy['mode_shown']),'holds',p.mu.mem_read(sy['holds'],1)[0],'front',p.m32(sy['in_front']),flush=True); ims.append(K.img(p))
def key(k,t=1.5,h=.12): p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False); sec(t)
def at(h,m,d=26,mo=12): now[0]=[0,m,h,d,4,mo,26]; sec(1); poke()
def poke(): key('down',0); key('end',2.5)       # makes the phone draw its start screen
X=[0]
def ij(q):
    if X[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=X[0]; X[0]=0; q.w(0,0); q.w(15,a)
p.hook(0x103083ac,ij); p.mu.ctl_flush_tb()
def again(): X[0]=0x10467D79; key('up',2)
key('ok')
for h,m in((16,30),(17,0),(7,0),(8,0)):
    now[0]=[0,m,h,26,4,12,26]; key('ok',2); key('end',3); st9('%d:%02d'%(h,m))
o=Image.new('RGB',(5*380,2*324)); [o.paste(m,(i%5*380,i//5*324)) for i,m in enumerate(ims)]; o.save(OUT)
