cd /tmp/b; . /tmp/env.sh; export SDC=/tmp/sdcp/APPS; o=$1; shift; D="down,.3 down,.3 down,.3"; S=""
timeout ${T:-115} python3 cp.py ${SN:-h8.snap} /tmp/$o.png $S "$@" > /tmp/$o.txt 2>&1; grep -v "poll\|LAMP\|   W\|^L " /tmp/$o.txt | tail -${N:-45}
