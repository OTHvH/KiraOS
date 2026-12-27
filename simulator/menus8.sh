#!/bin/bash
# the four drawn menus, chosen in Settings: menus.sh
cd /tmp/b; export SDC=${SDC:-/tmp/v6/card/APPS}; P="side,4 end,1.5 ok,2 down,.5 down,.5 down,.5 9,2 down,.3 down,.3"
t(){ timeout 60 python3 mk.py ${S:-h7.snap} m$1.snap $P ${@:2} 2>&1 | grep -v poll > m$1.txt; }
(t 1 right,.5 back,2 right,.5 right,.5 right,.6 right,1 right,1)& (t 2 right,.3 right,.5 back,2 down,.5 down,.5 down,.6 down,1 down,1)& (t 3 right,.3 right,.3 right,.5 back,2 right,.6 right,.6 down,.6 right,1 right,1)& wait
t 4 right,.3 right,.3 right,.3 right,.5 back,2 right,.5 right,.5 right,.6 right,1 right,1
python3 - <<'P'
from PIL import Image
o=Image.new('RGB',(4*244,3*324+0),'grey')
for m in range(1,5):
    a=Image.open(f'm{m}.png'); n=int(open(f'm{m}.txt').read().split('END')[1])
    for k,j in enumerate(range(n-3,n)): o.paste(a.crop((j%5*380,j//5*324,j%5*380+240,j//5*324+320)),((m-1)*244,k*324))
o.save('qm.png')
P
