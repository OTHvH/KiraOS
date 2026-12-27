import re,subprocess,sys
sys.path.insert(0,'/root/w/v4')
from emu5 import *
mem=int(subprocess.check_output("arm-none-eabi-nm notes.elf | awk '$3==\"__memory\"{print $1}'",shell=True),16)
D=[open('/root/w/app/new/'+f+'.DIC','rb').read() for f in('EN','FR','IT')]
FS=[dict(id=20+i,name=n,ext='DIC',dir='WORDS',size=len(d),data=d,**{'in':0}) for i,(n,d) in enumerate(zip(('EN','FR','IT'),D))]
FS+=[dict(id=40+i,name=n,ext='NXT',dir='WORDS',size=len(d),data=d,**{'in':0}) for i,(n,d) in enumerate((n,open('/root/w/ph/WORDS/%s.NXT'%n,'rb').read()) for n in('EN','FR','IT'))]
K={c:str(d) for d,l in zip(range(2,10),'abc def ghi jkl mno pqrs tuv wxyz'.split()) for c in l}
def node(d,ks):
  r=0
  for k in ks: r=struct.unpack_from('<I',d,512+r*128+(int(k)-2)*4)[0]; assert r,ks
  return [d[512+r*128+32+i*16:][:16].split(b'\0')[0].decode() for i in range(6)]
def word(w,d=D[0]):
  ks=''.join(K[c] for c in w); best=None
  for i in range(1,len(ks)+1):
    c=[x.lower() for x in node(d,ks[:i])]
    if w in c: j=c.index(w); best=min(best or (99,),(i+j,i,j))
  return list(ks[:best[1]])+['DOWN']*best[2]
def words(t,d=D[0]): return sum((word(w,d)+['OK'] for w in t.split()),[])
def notes(e): return {k-224:v[4:].split(b'\0')[0].decode('latin1') for k,v in e.slots.items() if k>=224 and v[0]}
def run(keys,**k):
  fs=k.pop('fs',FS); voice=k.pop('voice',[]); rec=k.pop('rec',{}); bad=k.pop('bad',0)
  e=Emu('notes.bin',mem,fs,keys,**k); e.voice=list(voice); e.rec=rec; e.bad=bad; e.run()
  if e.log: print('LOG',e.log[:3])
  return e
def sheet(e,f,names=None):
  n=names or list(e.shots); im=Image.new('RGB',(min(len(n),6)*248,328*((len(n)+5)//6)),'white')
  for i,x in enumerate(n): im.paste(e.shots[x],(i%6*248,i//6*328))
  im.save(f)
if __name__=='__main__':
  k=['snap:g','LS','snap:0','4','6','9','snap:how']+['RIGHT','snap:next','DOWN','DOWN','snap:next2','DOWN','RIGHT','snap:arey','RIGHT','snap:after','1','3','HASH','7','snap:s','RIGHT','snap:x','RIGHT','LEFT','LEFT','snap:mid','RIGHT','RIGHT','RIGHT','8','snap:ctx','RIGHT','BACK','BACK','BACK','snap:part','IDLE','IDLE','IDLE','LS','5','snap:help']
  e=run(k,count=1); print(notes(e),'stack',hex(ST-e.lowsp),'reads',e.reads); sheet(e,'n1.png')
