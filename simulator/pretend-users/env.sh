export EXTRA=/tmp/ph3 SDC=/tmp/us/APPS SY=/tmp/v93/out; H=/tmp/us/home3.snap; cd /tmp/b
u(){ o=$1; shift; python3 user.py $H /tmp/us/$o.png "$@" > /tmp/us/$o.log 2>&1; }
v(){ o=$1; shift; python3 user4.py $H /tmp/us/$o.png "$@" > /tmp/us/$o.log 2>&1; grep "DEL\|REN\|CRASH" /tmp/us/$o.log | uniq | head -12; }
