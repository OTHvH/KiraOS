from t_web import *
import sys
def listen(*n):
    def f(s): s.phone.listen=set(n); return True
    return f
def nears(v):
    def f(s): s.phone.away=not v; return True
    return f
def quitw(s): s.phone.prog.quit(s.phone); return True
def lost(s): return s.phone.prog.downs>=1
def pcdrop(s): s.phone.hang(); return True
def btoff(s):
    acl_down(s); s.b.w(0xF0007018,0,1); s.b.w(0xF0166A70,0); s.radio_off=1; return True
def bton(s):
    s.radio_off=0; s.b.boot(); s.b.w(0xF0007018,1,1); s.dropped=0; s.b.ops.clear(); return True
def cross(s,ms):                          # the PC's call comes while ours is still ringing; ours then ends with 'there is one already'
    b=s.b; assert b.soon,'our call is not ringing'
    s.near=True; b.soon=(s.now+ms,3,b'\x0b'+b.soon[2][1:]); b.hev(4,Win.MAC[::-1]+b'\x0c\1\x2a\1'); return True
def incoming(s):
    if s.b.soon: return False            # a radio that is calling does not hear others
    s.b.hev(4,Win.MAC[::-1]+b'\x0c\1\x2a\1'); return True
def call(s): s.phone.call(s.b.r(0xF0166A66,1)); return True
T={
 'start later':lambda n:do(n,[4000,'snap:noprog',listen(23),U(1),500,quitw],Win(None,v=0,listen=())),
 'second number':lambda n:do(n,[U(1),500,quitw],Win(None,v=0,listen=(26,))),
 'third number':lambda n:do(n,[U(1),500,quitw],Win(None,v=0,listen=(29,))),
 'iphone first':lambda n:do(n,[2000,'snap:calling',U(1),500,quitw],Win(None,v=0,listen=(23,)),devices=[IPH,Win.MAC]),
 'nobody':lambda n:do(n,[25000,'snap:nobody','BACK',500],Win(None,v=0,listen=(23,)),devices=[IPH]),
 'none paired':lambda n:do(n,[2500,'snap:unpaired','BACK',500],Win(None,v=0,listen=(23,)),devices=[]) ,
 'bt off':lambda n:do(n,[2500,'snap:btoff','BACK',500],Win(None,v=0,listen=(23,)),bt=0),
 'pc hangs up':lambda n:do(n,[U(1),500,pcdrop,lost,U(2),500,quitw],Win(None,v=0,listen=(23,))),
 'close while on':lambda n:do(n,[U(1),500,'END',500],Win(None,v=0,listen=(23,))),
 'close while calling':lambda n:do(n,[200,'END',500],Win(None,v=0,listen=(23,))),
 'both call at once':lambda n:do(n,[lambda s:s.now>400 and cross(s,1),U(1),500,quitw],Win(None,v=0,listen=(23,)),near=False),
 'both call at once, late':lambda n:do(n,[lambda s:s.now>400 and cross(s,1500),U(1),500,quitw],Win(None,v=0,listen=(23,)),near=False),
 'link before':lambda n:do(n,[U(1),500,quitw],Win(None,v=0,listen=(23,)),pre=incoming),
 'link before, pc calls':lambda n:do(n,[300,call,U(1),500,quitw],Win(None,v=0,listen=()),pre=incoming),
 'pc calls':lambda n:do(n,[1500,incoming,lambda s:s.acl,300,call,U(1),1500,quitw],Win(None,v=0,listen=()),devices=[IPH,Win.MAC]),
 'no listening':lambda n:do(n,[U(1),500,quitw],Win(None,v=0,listen=(23,)),own=False),
 'radio lost':lambda n:do(n,[U(1),500,acl_down,U(2),500,quitw],Win(None,v=0,listen=(23,))),
 'bt off and on':lambda n:do(n,[U(1),500,btoff,8000,'snap:btoff2',bton,U(2),500,quitw],Win(None,v=0,listen=(23,))),
}
for n in sys.argv[1:] or T: T[n](n)
