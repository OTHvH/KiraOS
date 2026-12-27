import sys; sys.path.insert(0,'test'); from appsim import *
C='/tmp/KiraOS/card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/%s.LKS'
s=[]
for app,look,k in(('BOOKS','DUSK','snap:a OK OK OK snap:b OK snap:c END'),('MANGA','DUSK','snap:d OK snap:e 6 6 6 6 snap:f 3 snap:g END'),('MANHWA','DUSK','snap:h OK snap:i OK OK OK OK snap:j RIGHT OK OK OK OK OK OK OK snap:k END')):
    Sim(C+'/%s.APP'%app,C,L%look).run(k)
sheet(list('abcdefghijk'),'/tmp/all.png',6)
