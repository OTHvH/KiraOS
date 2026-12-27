import sys,os,collections
SRC=open('user10.py').read()
PRE,POST=SRC.split("sec(.2)\nerr=None",1)
A0=sys.argv[:]; sys.argv=[A0[0],A0[1],'/tmp/us/idle.png']
exec(PRE)
io=collections.Counter(); wr={}
def rd(u,acc,a,sz,v,_):
    if acc==UC_MEM_WRITE: io['W',a,p.r(15)]+=1; wr[a]=v&0xffffffff
    else: io['R',a,p.r(15)]+=1
def lamps(): return [hex(p.regs.get(a,0)) for a in (0xa0700c10,0xa0700c20,0xa0700c30,0xa0700c40,0xa0020c20,0xa0020314)]
tm=collections.Counter(); fired=[]
def ts(q): tm[hex(q.r(1)),q.r(0),hex(q.r(14))]+=1
p.hook(0xf02c6f58,ts)
def go(name,act,t):
    act(); print('==',name,'us',round(p.us/1e6,2),'lamps',lamps(),flush=True)
    for i in range(int(t//5)):
        tm.clear(); sec(5); print('  +%d'%(5*(i+1)),lamps(),'cover',p.mu.mem_read(0xf0149fa8,1)[0],'dark',p.mu.mem_read(0xf010ee48,1)[0],'timers',dict(tm),flush=True)
sec(.5)
def cl(v,k):
    due[0]=v; press(k,.1,1.0); due[0]=0
go('open idle',lambda:None,25)
go('close',lambda:cl(9,'9'),30)
h1=p.mu.hook_add(UC_HOOK_MEM_WRITE|UC_HOOK_MEM_READ,rd,begin=0xa0000000,end=0xa0ffffff)
p.mu.ctl_flush_tb(); u0=p.us; n0=p.ticks; ir=dict(p.nirq); sec(5)
print('irq',{k:v-ir.get(k,0) for k,v in p.nirq.items()},'ticks',p.ticks-n0)
c=collections.Counter()
for (k,a,pc),n in io.items(): c[k,hex(a),hex(pc)]+=n
for x,n in c.most_common(70): print(n,*x)
if len(A0)>2: p.save(A0[2])
