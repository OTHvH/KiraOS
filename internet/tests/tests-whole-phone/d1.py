import sys; sys.argv=['x','none']
src=open('w2.py').read().split('for n in sys.argv')[0]; exec(src)
import t_web
o=W.__init__
def init(s,*a,**k):
    o(s,*a,**k); b=s.b; r=b.radio; h=b.hev
    b.radio=lambda op,p:(print('%.1f  cmd %04x %s'%(s.now/1000,op,p.hex())),r(op,p))
    b.hev=lambda c,d:(print('%.1f  event %02x %s'%(s.now/1000,c,d[:12].hex())),h(c,d))
W.__init__=init; W.most=30000
pc=Win(None,v=1,listen=(23,))
try: do("x",[lambda s:s.now>0 and incoming(s),U(1),500,quitw],pc)
except BaseException as e: print(e)
