# cv.py in.snap out.png step,step...: keys as in rc.py, "shut,2" and "open,2" are real cover messages
import sys
CARRY="9"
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
ims=[]
X=[0]
def ij(q):
    if X[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=X[0]; X[0]=0; q.w(0,0); q.w(15,a)
p.hook(0x103083ac,ij); p.mu.ctl_flush_tb()
def EXTRA(): print('   holds',p.mu.mem_read(sy['holds'],1).hex(),'shown',hex(p.m32(sy['home_shown'])),'mode',p.m32(sy['mode_shown']))
def snapimg(): ims.append(K.img(p))
for k in steps:
    k,_,t=k.partition(','); h=.12
    print(k,flush=True)
    if k in('shut','open'):
        due[0]={'shut':9,'open':8}[k]
        p.key(K.KN['volup' if 0 else '9'],True) if 0 else None
        # any broadcast to the light handler carries it: a timer event of the phone
        c='side' if k=='open' else CARRY; p.key(K.KN[c],True); sec(.05); p.key(K.KN[c],False)
    elif k[0]=='x':        # the phone opens a screen of its own
        X[0]=int(k[1:],16); p.key(K.KN['vup'],True); sec(.05); p.key(K.KN['vup'],False)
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
