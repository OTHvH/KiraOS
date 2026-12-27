#!/bin/bash
# snapshots of h7 in a light, a dark and the Dusk look; menu at its first page
cd /tmp/b; export SDC=/tmp/v6/card/APPS
D="down,.4 down,.4 down,.4"; S="side,1 end,1.5 ok,2 $D 9,2"; B="end,2.5"
(timeout 50 python3 mk.py h7.snap light.snap $S down,.5 right,1 right,1 $B 2>&1 | grep END)&
(timeout 50 python3 mk.py h7.snap kiral.snap $S left,1.2 left,1.2 left,1.2 left,1.2 left,1.2 $B 2>&1 | grep END)&
(timeout 50 python3 mk.py h7.snap dusk.snap $S right,1.2 $B 2>&1 | grep END)& wait 2>/dev/null
python3 - <<'E2'
import sys; sys.path.insert(0,'/tmp/b')
from boot import *
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
for n in ('light','kiral','dusk'):
    p=Phone(); p.load('/tmp/b/%s.snap'%n); p.mu.mem_write(sy['home_state']+6,b'\0\0'); p.save('/tmp/b/%s.snap'%n)
E2
