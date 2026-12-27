#!/bin/bash
# all apps of the phone in the look: apps.sh out.png [snap] ; each opened from our menu
cd /tmp/b; export SDC=${SDC:-/tmp/v6/card/APPS}; S=${2:-h7.snap}
r(){ timeout 22 python3 -u mk.py $S $1.snap ok,2 "${@:2}" 2>&1 | grep -v poll > $1.txt; rm -f $1.snap; }
D="down,.5 down,.5 down,.5"; U="up,.7"
i=0; if [ "$3" = few ]; then L="1,3 ok,3|3,3 ok,3|7,3 rs,3|9,3 ok,3|$D 8,3 ok,3|$D $D 9,3 rs,3|$U 1,3 ok,3|$U 5,3 w1|end,1 up,3 ok,2"; N=9; else L="1,3 ok,3|2,3 ok,3|3,3 ok,3|4,3 w1|5,3 ok,3|6,3 w1|7,3 rs,3|8,3 w1|9,3 ok,3|$D 8,3 ok,3|$D $D 9,3 rs,3|$U 1,3 ok,3|$U 2,3 w1|$U 3,3 w1|$U 5,3 w1|$U 7,3 w1"; N=16; fi
while read -r a; do i=$((i+1)); r z$i $a & [ $((i%3)) = 0 ] && wait 2>/dev/null; done <<<"$(echo "$L"|tr '|' '\n')"
wait
python3 -c "
from PIL import Image
N=$N; c=6 if N==9 else 8
o=Image.new('RGB',(240*c,324*((2*N+c-1)//c)),'grey')
for i in range(N):
    a=Image.open('z%d.png'%(i+1)); n=int(open('z%d.txt'%(i+1)).read().split('END')[1])
    for k,j in enumerate((n-2,n-1)):
        m=a.crop((j%5*380,j//5*324,j%5*380+240,j//5*324+320)); q=i*2+k; o.paste(m,(q%c*240,q//c*324))
o.save('$1')"
