cd /tmp/b; . /tmp/env.sh; export EXTRA=${X:-/tmp/ph4}; o=$1; shift; D="down,.3 down,.3 down,.3"; S="side,.5 ok,2 $D $D"
timeout ${T:-300} python3 ce.py ${SN:-h7.snap} /tmp/$o.png $S "$@" > /tmp/$o.txt 2>&1; tail -3 /tmp/$o.txt | cut -c1-700; grep -i "crash\|Trace" /tmp/$o.txt
