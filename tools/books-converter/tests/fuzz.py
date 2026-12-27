import sys,random; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/%s.LKS'
app,seed0,n=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
W={'OK':14,'DOWN':8,'UP':6,'LEFT':6,'RIGHT':6,'0':3,'1':3,'3':4,'4':3,'6':3,'7':1,'STAR':3,'HASH':1,'MENU':2,'LSOFT':1,'RSOFT':2,'BACK':2,'VOLUP':4,'VOLDOWN':3,'2':1,'8':1,'5':1,'9':1,'SIDE':1,'CALL':1,'HOLD:DOWN:40':1,'HOLD:UP:20':1}
ms=0
for seed in range(seed0,seed0+n):
    R=random.Random(seed); save=None; bad=seed%3==2
    if seed%5==4: save=bytes(R.randrange(256) for _ in range(472)); save=b'\1'+save[1:]    # nonsense record
    for run in range(3):
        a=Sim('out/%s.APP'%app,C,L%R.choice(['DUSK','TOWN']),save,(lambda p,s:R.random()<.02) if bad else (lambda p,s:False))
        a.run(R.choices(list(W),W.values(),k=45)); save=a.saved; ms=max(ms,a.stack)
print(app,seed0,'ok, stack',ms)
