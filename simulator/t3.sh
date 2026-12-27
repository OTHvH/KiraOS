cd /tmp/b; export SDC=/tmp/v6/card/APPS
G="side,1 ok,2 down,.4 down,.4 down,.4"
(timeout 100 python3 mk.py h7.snap n1.snap $G 1,3 ok,2 2,.4 2,.4 right,1 Hside,1.5 end,2 side,2 ok,2 2>&1| grep -v poll >n1.txt)&
(timeout 100 python3 mk.py h7.snap n2.snap $G 4,3 ok,3 down,1 side,3 back,1 right,.5 ok,3 ok,3 2>&1| grep -v poll >n2.txt)&
(timeout 100 python3 mk.py h7.snap n3.snap $G down,.4 down,.4 down,.4 3,3 ok,3 Hdown,2 3,2 back,2 back,2 2>&1| grep -v poll >n3.txt)& wait
python3 strip.py q.png n1:5,6,8,9,10,11,12,13 n2:5,6,7,8,9,11,12 n3:8,9,10,11,12,13
