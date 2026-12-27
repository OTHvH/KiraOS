. /tmp/us/env.sh;  D="down down down"
SAVES=/tmp/us/new.sav python3 user10.py $H /tmp/us/ra.png ok w1 7 w4 w3 ok w2 right w3 right w4 right w5 end w2 > /tmp/us/ra.log 2>&1 &
python3 user10.py $H /tmp/us/rb.png ok w1 $D 8 w2 down w1 ok w2 ok w2 ok w3 > /tmp/us/rb.log 2>&1 &
python3 user10.py $H /tmp/us/rc.png ok w1 7 w4 w3 ok w3 end w3 ok w1 $D 8 w2 down w1 ok w2 down down down w1 ok w4 back w2 down w1 ok w4 > /tmp/us/rc.log 2>&1 & wait
for i in ra rb rc; do echo == $i; grep "start\|PLAYS\|CRASH\|record\|SC" /tmp/us/$i.log | cut -c1-110; done
