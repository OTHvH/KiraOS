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
ims=[]
import sd as SDM
import collections as _c
GL=_c.deque(maxlen=60)
if os.environ.get('GLOG'):
    def w1(u,acc,a,sz,v,_): GL.append(('W' if acc==17 else 'r',hex(a),hex(v&0xffffffff) if acc==17 else hex(p.gsta),hex(p.r(15)),hex(p.r(14)),p.ticks))
    p.mu.hook_add(unicorn.UC_HOOK_MEM_WRITE,lambda u,acc,a,sz,v,_: (v>>23&1) and w1(u,acc,a,sz,v,_),begin=0xa0060020,end=0xa0060047)
    p.mu.hook_add(unicorn.UC_HOOK_MEM_WRITE|unicorn.UC_HOOK_MEM_READ,w1,begin=0xa00c0000,end=0xa00c0013)
    p.mu.hook_add(unicorn.UC_HOOK_MEM_WRITE|unicorn.UC_HOOK_MEM_READ,w1,begin=0xa00601a0,end=0xa00601ab) if 0 else None
WL=[]
_op=SDM.SD.put
def put_(t,b):
    WL.append((t.w,len(b),t.multi,hex(p.regs.get(0xa007022c,0)),len(t.wr))); return _op(t,b)
SDM.SD.put=put_
for n_ in ('home_draw','back_screen','main_screen'): p.hook(sy[n_]&~1,lambda q,n_=n_:os.environ.get('TRC') and print('   ..',n_,'%.2f'%(p.us/1e6),flush=True))
CALL=[0]
p.hook(0x103a5a30,lambda q:q.ret(CALL[0]) if CALL[0] else 0)
X=[0]
def ij(q):
    if X[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=X[0]; X[0]=0; q.w(0,0); q.w(15,a)
p.hook(0x103083ac,ij); p.mu.ctl_flush_tb()
def EXTRA(): print('   holds',p.mu.mem_read(sy['holds'],1).hex(),'shown',hex(p.m32(sy['home_shown'])),'pin',struct.unpack('<3H',p.mu.mem_read(sy['home_state']+2*58,6)),'touched',p.mu.mem_read(sy['touched'],1)[0],'front',p.m32(sy['in_front']))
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
if os.environ.get('STALL'):
    p.save('/tmp/stall.snap'); open('/tmp/stall.ram','wb').write(bytes(p.mu.mem_read(0xF0000000,0x400000)))
    [print('GL',g_) for g_ in GL]
    print('GPT',{hex(k):hex(v) for k,v in p.regs.items() if 0xa00c0000<=k<0xa00c0040},p.gc,p.gsta,p.cur,p.nirq)
    for q_ in range(6):
        print('STALL','dark',p.mu.mem_read(0xf010ee48,1)[0],p.ticks,'wake',p.m32(sy['wake_at']),'inside',p.m32(sy['inside']),'t32',hex(p.t32),'ms',((p.t32>>12)*125+((p.t32&4095)*125>>12)),'pend',p.pend,'mask',hex(p.mask),flush=True); sec(.2)
hh=p.mu.hook_add(unicorn.UC_HOOK_BLOCK,sm); sec(.2); print('BUSY',[(hex(a),n) for a,n in S.most_common(8)],p.pc if hasattr(p,'pc') and not callable(p.pc) else '',bt()[:200])

# ---- the card afterwards
from fatimg import Card
c=S_CARD
for w,n,m,a,l in WL:
    print('WR',w,'cl',(w-c.data)//c.spc+2 if w>=c.data else 'fat',(w-c.data)%c.spc,n,m,a,l)
# DUPCHK
for (w,n,m,a,l),(w2,n2,m2,a2,l2) in zip(WL,WL[1:]):
    if m and m2 and w2==w+n//512 and n==n2 and n<4096: print('DUP?',w,w2,n,all(c.read(w+i)==c.read(w2+i) for i in range(n//512)))
def F(n,t=0): return struct.unpack('<I',c.read(c.fat+t*((c.data-c.fat)//2)+n//128)[n%128*4:n%128*4+4])[0]&0xfffffff
def chain(cl):
    o=[]
    while 2<=cl<0xffffff0: o.append(cl); cl=F(cl); assert len(o)<200000
    return o
seen={}; files={}; bad=[]
def data(cl): return b''.join(c.read(c.data+(x-2)*c.spc+j) for x in chain(cl) for j in range(c.spc))
def walk(cl,path):
    for x in chain(cl):
        if x in seen: bad.append(('shared',x,path,seen[x]))
        seen[x]=path
    d=data(cl)
    for i in range(0,len(d),32):
        e=d[i:i+32]
        if e[0]==0: break
        if e[0]==0xe5 or e[11]==15 or e[0]==0x2e or e[11]&8: continue
        n=e[:11].decode('latin1'); k=struct.unpack('<H',e[20:22])[0]<<16|struct.unpack('<H',e[26:28])[0]; z=struct.unpack('<I',e[28:32])[0]
        if e[11]&16: walk(k,path+n.strip()+'/')
        else:
            ch=chain(k)
            for x in ch:
                if x in seen: bad.append(('shared',x,path+n,seen[x]))
                seen[x]=path+n
            if len(ch)!=(z+c.spc*512-1)//(c.spc*512) and z and k and 'SONG' not in n: bad.append(('length',path+n,len(ch),z))
            files[path+n]=(k,z)
walk(2,'/')
o=Card(os.environ['SDC'],total=2200000,frag=False); old=c; now=files; ns=seen
c=o; files={}; seen={}; b2=bad; bad=[]; walk(2,'/'); of=files; os_=dict(seen)
diff=[]
for n,(k,z) in of.items():
    if n not in now: diff.append(('GONE',n)); continue
    c=o; a=data(k)[:z] if k else b''; c=old; b=data(now[n][0])[:now[n][1]] if now[n][0] else b''
    if a!=b: diff.append(('CHANGED',n,len(a),len(b)))
new=[n for n in now if n not in of]
import gc as _g; print('NGS',p.ngs); print('AGAIN',[x.log.get('dma again') for x in _g.get_objects() if isinstance(x,SDM.SD)])
print('CARD bad',b2[:5],'diff',diff,'new',[(n,now[n]) for n in new])
c=old
for n in new: open(OUT[:-4]+'-'+n.split('/')[-1].replace(' ',''),'wb').write(data(now[n][0])[:now[n][1]])
# clusters taken in the table but in no file: lost ones
lost=[x for l in c.sec if c.fat<=l<c.fat+(c.data-c.fat)//2 for x in range((l-c.fat)*128,(l-c.fat)*128+128) if F(x) and x>2 and x not in ns]
print('LOST',len(lost),'second table same',all(F(x)==F(x,1) for l in c.sec if c.fat<=l<c.fat+(c.data-c.fat)//2 for x in range((l-c.fat)*128,(l-c.fat)*128+128)))
if os.environ.get('SHOWEV'):
    sdd=[x for x in _g.get_objects() if isinstance(x,SDM.SD)][0]
    print('TICKS',p.ticks); [print('EV',e) for e in list(sdd.ev)[-60:]]
