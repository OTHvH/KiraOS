import sys; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/%s.LKS'
a=Sim('out/MANHWA.APP',C,L%'DUSK').run('snap:b0 OK snap:b1 cost DOWN cost snap:b2 HOLD:DOWN:60 cost snap:b3 OK cost snap:b4 OK OK snap:b5 VOLUP snap:b6 STAR snap:b7 DOWN snap:b8 UP snap:b9 3 cost snap:b10 DOWN cost RIGHT snap:b11 LEFT LEFT snap:b12 1 snap:b13 0 snap:b14 OK snap:b15 DOWN OK snap:b16 OK OK snap:b17 0 DOWN OK snap:b18 OK snap:b19 0 DOWN DOWN DOWN DOWN DOWN OK snap:b20 OK BACK RIGHT RIGHT snap:b21 OK UP UP UP UP UP UP snap:b22 BACK snap:b23 OK snap:b24 END')
print(a.costs,a.stack,a.saves,a.left,len(a.saved)); sheet(['b%d'%i for i in range(25)],'/tmp/w.png',7)
