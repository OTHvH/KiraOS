# tv.py speaker : teaches words in Notes by holding the key, then says them
import sys; sys.argv,A=[sys.argv[0]],sys.argv[1]
from tn import *
import numpy as np,random
W='/root/w/'; meta=[l.split() for l in open(W+'meta.txt')]; files=[l.strip() for l in open(W+'list.txt')]; rng=np.random.default_rng(5)
def pcm(i): return np.frombuffer(open(W+files[i],'rb').read()[44:],np.int16)
def wav(ids,gap=.45,data=None):
  p=[rng.normal(0,12,4000)]
  for i in ids: p+=[(pcm(i) if data is None else data[i]).astype(float),rng.normal(0,12,int(16000*gap))]
  d=np.clip(np.concatenate(p),-32768,32767).astype('<i2').tobytes()
  subprocess.run('ffmpeg -v error -y -f s16le -ar 16000 -ac 1 -i - -c:a adpcm_ima_wav /tmp/x%s.wav'%A,shell=True,input=d,check=True); return open('/tmp/x%s.wav'%A,'rb').read()
T={2:'abc',3:'def',4:'ghi',5:'jkl',6:'mno',7:'pqrs',8:'tuv',9:'wxyz'}
def typ(w): return [x for ch in w for k,l in T.items() if ch in l for x in [str(k)]*(l.index(ch)+1)+['PAUSE']]
if __name__=='__main__':
  ws=sorted({m[1] for m in meta if m[0]==A})[:6]; ix={(m[1],m[2]):i for i,m in enumerate(meta) if m[0]==A}
  C='CALL,3000'; keys=['LS','LS','snap:menu','2','snap:none']; voice=[]
  for n,w in enumerate(ws):
    keys+=['OK']+(['snap:type'] if not n else [])+typ(w)+(['snap:typed'] if not n else [])+['OK']+(['snap:say'] if not n else [])+[C]*3; voice+=[wav([ix[w,str(j)]]) for j in range(3)]
  say=random.Random(4).sample(ws,6); voice.append(wav([ix[x,'3'] for x in say]))
  keys+=['snap:words','BACK',C,'snap:wrote','LS','snap:check','OK','IDLE','IDLE','IDLE']
  e=run(keys,voice=voice); t=notes(e)
  print(A,'taught',len([1 for k,v in e.slots.items() if k<200 and v[0]]),'said ',' '.join(say)); print('   wrote',t,'stack',hex(ST-e.lowsp))
  sheet(e,'v_%s.png'%A)
