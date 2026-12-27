#!/bin/bash
# Picture grid, first and last page and the way back, in three looks
cd /tmp/b
P="side,4 end,1.5 ok,2 down,.5 down,.5 down,.5 9,2 down,.3 down,.3 right,.3 right,.3 right,.5 back,2 down,1.2 down,1.2 down,1.2 right,1.5 left,1.5 right,1.5 up,1.2 up,1.2 left,1.2 up,1.2 ok,2"
for k in h7 light dusk; do (timeout 110 python3 mk.py $k.snap g$k.snap $P 2>&1 | grep -v poll > g$k.txt)& done; wait
python3 strip.py q.png gh7:16,17,18,19,20,21,23 glight:16,17,18,19,20,21,23 gdusk:16,17,18,19,20,21,23 
