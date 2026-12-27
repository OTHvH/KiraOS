import sys,random; a=int(sys.argv[1]); sys.argv=['x','f%d'%a]
from tv import *
import time
W=[wav([random.Random(i).randrange(3000) for _ in range(i%4+1)]) for i in range(5)]+[b'',b'RIFF',open('/tmp/xf%d.wav'%a,'rb').read()[:777]]
R=random.Random(a); t0=time.time(); n=0; hist=0; low=0; ks=list(KEY); ks.remove('END')
sl={};rec={}
while time.time()-t0<45:
  L=[]
  for _ in range(R.randrange(30,250)):
    k=R.choice(ks+list('23456789')*3+['OK','CALL','DOWN','RS','LS']); 
    if k=='CALL': k=R.choice(['CALL,2000','CALL'])
    elif R.random()<.05: k+=',700'
    L+= [k]+(['IDLE']*3 if R.random()<.05 else [])
  if n%6==0:
    sl={i:bytes([R.choice([0,1]),R.randrange(0,60)])+R.randbytes(482) for i in range(R.randrange(12))}; sl.update({224+i:b'\1\0\0\0'+R.randbytes(480) for i in range(24) if R.random()<.5}); rec={0:R.randbytes(480)} if R.random()<.5 else {}
  e=Emu('notes.bin',mem,FS if R.random()<.8 else [],L,slots=sl,fast=1,count=1); e.voice=[R.choice(W) for _ in range(300)]; e.rec=rec; e.bad=R.random()<.1
  try: e.run()
  except Exception as x: print('CRASH',a,n,repr(x)[:200],hex(e.u.reg_read(UC_ARM_REG_PC)),L[-3:]); break
  if e.log: print('LOG',a,n,e.log[:2]); break
  for k,v in e.slots.items(): assert len(v)==484 and k<248 and not 200<=k<224
  hist+=len(L); low=max(low,ST-e.lowsp); n+=1
print(a,'runs',n,'keys',hist,'stack',hex(low))
