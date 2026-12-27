. /tmp/us/env.sh; D="down down down"
r(){ o=$1; shift; python3 user10.py $H /tmp/us/$o.png "$@" > /tmp/us/$o.log 2>&1; }
(r q1 ok w1 2 w2 back w2 ok w1 2 w2 back w2 ok w1 3 w2 back w2 ok w1 3 w2 end w2 ok w1 1 w2 end w1
 r q2 ok w1 7 w4 ok w2 close w2 side w2 side w1 side w2 vup w1 open w3 ok w1 $D 4 w3 ok w3 down w2 end w2 ok w1 7 w3) &
(r q3 ok w1 $D 1 w2 ok w1 2 2 3 w1 back w2 2 w2 back w1 3 w2 1 2 back w1 $D 1 w3 ok w3 ls w1 down down down w1 ok w2 rs w1 back w1 end w2
 r q4 ok w1 $D $D 1 w3 right w1 ok w3 ls w1 ok w9 right w3 right w3 ok w9 w5 back w1 end w2) &
(r q5 ok w1 $D 5 w3 ok w3 down w2 back w1 back w1 6 w3 ok w3 down w2 end w2 ok w1 $D 7 w2 ok w3 back w1 end w1
 r q6 ok w1 $D 8 w2 down ok w2 up up ok w2 ok w3 back w2 back w1 back w1 end w2 ok w1 8 w3 back w1 9 w2 back w1 end w1 side w2 side,1 w2 end w1) & wait
for i in q1 q2 q3 q4 q5 q6; do echo "== $i $(grep -c '^[0-9]' /tmp/us/$i.log) $(grep 'CRASH\|OUT OF\|Error' /tmp/us/$i.log | head -3)"; done; grep "PLAYS" /tmp/us/q?.log
