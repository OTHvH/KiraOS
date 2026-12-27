# cvs.sh name in.snap steps...: runs cv.py and shows a short log
. /tmp/env.sh; cd /tmp/b; n=$1; s=$2; shift 2; timeout 118 python3 -u cv.py $s $n.png "$@" > $n.log 2>&1
echo "== $n"; grep -v "poll\|BACK\|chosen\|key 0x\| W 0x" $n.log | cut -c1-100
