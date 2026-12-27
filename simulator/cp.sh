cd /tmp/b; . /tmp/env.sh; o=$1; shift; D="down,.3 down,.3 down,.3"; S="side,.5 ok,2 $D $D 8,1.5 ok,1 1 2 3 4,.6 1 2 3 4,1.2 end,1.5"
timeout ${T:-115} python3 cp.py ${SN:-h7.snap} /tmp/$o.png $S "$@" > /tmp/$o.txt 2>&1; grep -v "poll\|LAMP\|   W\|^L " /tmp/$o.txt | tail -${N:-45}
