import sys; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/%s.LKS'
a=Sim('out/MANGA.APP',C,L%'TOWN').run('snap:b0 DOWN snap:b1 OK snap:b2 cost OK cost snap:b3 3 snap:b4 cost OK cost snap:b5 OK OK OK OK snap:b6 3 snap:b7 cost OK cost snap:b8 VOLUP VOLUP snap:b9 LEFT LEFT DOWN DOWN DOWN snap:b10 1 1 STAR snap:b11 '+'4 '*12+'snap:b12 OK snap:b13 0 snap:b14 DOWN DOWN DOWN OK RIGHT RIGHT snap:b15 OK snap:b16 OK OK OK snap:b17 OK snap:b18 OK 0 DOWN OK snap:b19 OK snap:b20 0 OK snap:b21 OK 0 UP OK snap:b22 OK BACK 0 UP UP OK snap:b23 BACK BACK snap:b24 UP OK snap:b25 OK snap:b26 OK OK snap:b27 END')
print(a.costs,a.stack,a.saves,a.left,len(a.saved)); sheet(['b%d'%i for i in range(28)],'/tmp/m.png',7)
