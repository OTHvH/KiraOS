# what the manga app shows = the file, for every step of every size
import sys; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; import glob
f=glob.glob(C+'/MANGA/TEST*/C0000000.NKM')[0]; d=open(f,'rb').read(); u=struct.unpack_from
def page(n,z):
    b=512+64*n; w,h,k=u('<HHI',d,b+8*z); pal=u('<16H',d,b+24); t=(w+63)//64
    return w,h,[pal[d[(k+(y>>4)*t+(x>>6))*512+(y&15)*32+((x&63)>>1)]>>(0 if x&1 else 4)&15] for y in range(h) for x in range(w)]
from math import ceil
for z in(0,1,2):
    w,h,P=page(1,z); A=ceil(w/240);D=ceil(h/320); seen=set()
    for r in range(D):
        for c in range(A):
            a=Sim('out/MANGA.APP',C,'/tmp/KiraOS/card/APPS/LOOKS/DUSK.LKS'); a.run('DOWN DOWN OK '+'3 '*z+'4 '+'OK '*(r*A+c))
            x0=(A-1-c)*(w-240)//(A-1) if A>1 else 0; y0=r*(h-320)//(D-1) if D>1 else 0; L=max(0,(240-w)//2);T=max(0,(320-h)//2); bad=0
            for y in range(min(h,320)):
                for x in range(min(w,240)):
                    if a.fb[(y+T)*240+x+L]!=P[(y0+y)*w+x0+x]: bad+=y+T<318
                    seen.add((x0+x,y0+y))
            assert not bad,(z,r,c,bad)
    print('size',z,w,h,A,'x',D,'exact, all shown:',len(seen)==w*h)
