cd /tmp/b; export SDC=/tmp/v6/card/APPS
(timeout 60 python3 mk.py $1 e1.snap ok,2 3,2 ok,2 2,2 6,2 3,2 2>&1 | grep -v poll > e1.txt)&
(timeout 60 python3 mk.py $1 e2.snap ok,2 2,2 down,1 down,1 ok,2 ok,2 2,2 5,2 ok,2 5,2 5,1 2>&1| grep -v poll > e2.txt)& wait
python3 strip.py ${2:-q.png} e1:3,4,5,6 e2:6,7,8,9,10,11
