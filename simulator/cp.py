# cv.py in.snap out.png step,step...: keys as in rc.py, "shut,2" and "open,2" are real cover messages
import sys
CARRY="vup"
OUT=sys.argv[2]; steps=sys.argv[3:]
src=open('lon.py').read().split("for k in sys.argv[3:]:\n    k,_")[0]
exec(src.replace("print('   LAMP'","0 and print('   LAMP'").replace("print('  level'","0 and print('  level'"))
from PIL import Image
due=[0]
def inj(u,ad,s_,_):
    if due[0] and p.m32(u.reg_read(UC_ARM_REG_R0))&0xffff==0x24 and u.mem_read(u.reg_read(UC_ARM_REG_R0)+9,1)[0]==1:
        v=due[0]; due[0]=0; print(' cover event',v,flush=True)
        u.mem_write(0x700065f0,bytes([1,0,8,0,v,0,0,0])); u.reg_write(UC_ARM_REG_R0,0x700065f0); u.reg_write(UC_ARM_REG_PC,0x103056dd)
p.mu.hook_add(unicorn.UC_HOOK_CODE,inj,begin=0x1031d0dc,end=0x1031d0dc)
def noas(u,ad,s_,_): u.reg_write(UC_ARM_REG_PC,0x1001548f)
p.mu.hook_add(unicorn.UC_HOOK_CODE,noas,begin=0x1001548a,end=0x1001548a)
def nohw(u,ad,s_,_):
    if u.reg_read(UC_ARM_REG_R0)!=0x700065f0: print('  (own cover message left out)'); u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
p.mu.hook_add(unicorn.UC_HOOK_CODE,nohw,begin=0x103056dc,end=0x103056dc)
p.mu.ctl_flush_tb()
import re
HS=[n.strip() for n in re.search(r'enum \{ (H_OPEN.*?)\}',open('/tmp/v6/sys/nk.h').read(),re.S).group(1).replace('\n',' ').split(',')].index('H_STARTED')
alt=[0]
def ready_(a): alt[0]^=2; return alt[0]
for a in (0x82207cc0,0x82207c6e,0x82207b0e): p.rh[a]=ready_      # the sound part: ready at once
p.hook(0xf02a9f98,lambda q:q.w(15,0xf02a9f8d)); p.hook(0x1039c88c,lambda q:q.ret(0)); p.mu.ctl_flush_tb()
ims=[]
for n_ in ('home_draw','back_screen','main_screen'): p.hook(sy[n_]&~1,lambda q,n_=n_:os.environ.get('TRC') and print('   ..',n_,'%.2f'%(p.us/1e6),flush=True))
CALL=[0]
p.hook(0x103a5a30,lambda q:q.ret(CALL[0]) if CALL[0] else 0)
X=[0]
def ij(q):
    if X[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=X[0]; X[0]=0; q.w(0,0); q.w(15,a)
p.hook(0x103083ac,ij); p.mu.ctl_flush_tb()
OLD=[0]
def osave(q):
    if OLD[0] and q.r(1)==4: OLD[0]=0; a=q.r(0); q.mu.mem_write(a,struct.pack('<I',(1234+0x51ED)*0x9E3779B1&0xffffffff)); print('   old record written',flush=True)
    elif q.r(1) in (4,8): print('   save',q.r(1),q.mu.mem_read(q.r(0),4).hex(),flush=True)
p.hook(sy['save']&~1,osave)
MUS=[0]
def mset(v):
    def f(q):
        if MUS[0]: print('   MUSIC',{1:'goes',2:'waits'}[v],flush=True); q.mu.mem_write(0xF00F2731,bytes([v])); q.ret(0)
    return f
def mnext(q):
    if MUS[0]: print('   MUSIC next',flush=True); q.ret(0)
p.hook(0x103E9048,mnext); p.hook(0x1036F634,lambda q:mset(1)(q)); p.hook(0x103CB438,mset(2)); p.hook(0x103CBC2C,mset(1)); p.mu.ctl_flush_tb()
def mst():
    a=p.mu.mem_read(0xF00F2731,1)[0]; b=p.mu.mem_read(0xF00F274D,1)[0]; c=p.mu.mem_read(0xF013634C,1)[0]; print('   music state',a,'vol',b,'next',c)
    p.mu.mem_write(0xF013634C,b'\0')
def EXTRA():
    MUS[0] and mst(); EXTRA_()
def EXTRA_(): print('   holds',p.mu.mem_read(sy['holds'],1).hex(),'shown',hex(p.m32(sy['home_shown'])),'pin',struct.unpack('<3H',p.mu.mem_read(sy['home_state']+2*58,6)),'touched',p.mu.mem_read(sy['touched'],1)[0],'front',p.m32(sy['in_front']))
def snapimg(): ims.append(K.img(p))
for k in steps:
    k,_,t=k.partition(','); h=.12
    print(k,flush=True)
    if k in('shut','open'):
        due[0]={'shut':9,'open':8}[k]
        p.key(K.KN['volup' if 0 else '9'],True) if 0 else None
        # any broadcast to the light handler carries it: a timer event of the phone
        c=CARRY; p.key(K.KN[c],True); sec(.05); p.key(K.KN[c],False)
    elif k[0]=='x':        # the phone opens a screen of its own
        X[0]=int(k[1:],16); p.key(K.KN['vup'],True); sec(.05); p.key(K.KN['vup'],False)
    elif k=='age':          # the last key was so many minutes ago
        p.mu.mem_write(sy['used_at'],struct.pack('<i',struct.unpack('<i',p.mu.mem_read(sy['used_at'],4))[0]-int(t))); t='0.3'
    elif k=='old': OLD[0]=1; t='.1'
    elif k=='first': p.mu.mem_write(sy['home_state']+2*58,b'\x4d\0'); p.mu.mem_write(sy['home_state']+2*HS,b'\0\0'); t='.1'
    elif k=='music': MUS[0]=1; p.mu.mem_write(0xF00F2731,b'\1'); p.mu.mem_write(0xF00F274D,b'\x08'); t='.1'
    elif k=='calls': CALL[0]=int(float(t)); t='.1'
    elif k!='wait':
        if k[0]=='H': h=1.5; k=k[1:]
        p.key(K.KN[k],True); sec(h); p.key(K.KN[k],False)
    sec(float(t or .5)); print(st()[:44],'cover',p.mu.mem_read(0xf0149fa8,1).hex(),'scr',hex(p.m32(0xf010a5cc)),flush=True); snapimg(); EXTRA()
n=len(ims); w=5; o=Image.new('RGB',(w*380,-(-n//w)*324))
for j,m in enumerate(ims): o.paste(m,(j%w*380,j//w*324))
o.save(OUT)
from collections import Counter
S=Counter()
def sm(u,ad,sz,_): S[ad]+=1
if due[0]: p.save('frozen.snap')
hh=p.mu.hook_add(unicorn.UC_HOOK_BLOCK,sm); sec(.2); print('BUSY',[(hex(a),n) for a,n in S.most_common(8)],p.pc if hasattr(p,'pc') and not callable(p.pc) else '',bt()[:200])
