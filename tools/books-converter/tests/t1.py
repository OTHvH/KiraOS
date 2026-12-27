import sys; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/%s.LKS'
a=Sim('out/BOOKS.APP',C,L%'DUSK').run('snap:b0 cost OK cost snap:b1 '+'OK '*24+'cost OK cost snap:b2 OK snap:b3 STAR snap:b4 7 3 snap:b5 7 7 1 1 snap:b6 0 snap:b7 OK snap:b8 DOWN DOWN DOWN DOWN DOWN DOWN OK snap:b9 0 DOWN OK snap:b10 BACK DOWN DOWN DOWN DOWN OK UP LEFT snap:b11 OK snap:b12 0 UP OK snap:b13 OK BACK BACK snap:b14 DOWN DOWN OK OK snap:b15 LEFT 3 snap:b16 BACK BACK')
print(a.costs,a.stack,a.saves,a.left,len(a.saved)); sheet(['b%d'%i for i in range(17)],'/tmp/b.png')
