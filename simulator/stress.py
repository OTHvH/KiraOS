# stress.py seed secs snap: volume and side keys again and again while the main screen changes; says when the phone stops answering
import sys,random,time
exec(open('monkey.py').read().split("press('side',.1,4); rounds=0")[0])
press('ls',.1,4); press('ok',.1,1); n=0; opened=[1]
p.hook(sy['key_hook']&~1,lambda q:opened.__setitem__(0,1))
while time.time()-T0<lim:
    opened[0]=0
    if n%12==11: press('end',.1,.6); press('ok',.1,.4); press(R.choice(['back','down']),.1,.3); press('back',.1,.3); press('ls',.1,1.2)
    for i in range(6): press(R.choice(['vup','vdn','vdn','vup','right','left','side']),.08,R.choice((.05,.1,.2,.4)))
    n+=1
    if not opened[0]:
        press('vup',.1,4)
        if not opened[0]: print('HANG after',n,' '.join(log[-40:]),hex(p.m32(0xf010a5cc)),'LCD',p.lcdgo,p.pend,flush=True); p.save(f'st{seed}.snap'); break
print('END',seed,n)
