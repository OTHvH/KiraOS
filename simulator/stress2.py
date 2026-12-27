# stress2.py seed secs snap: the phone's video list and player, volume keys, home
import sys,random,time
exec(open('monkey.py').read().split("press('side',.1,4); rounds=0")[0])
vol=['vup','vdn'] if len(sys.argv)<5 else ['up','down']
press('side',.1,4); n=0; opened=[1]
p.hook(sy['screen_comes']&~1,lambda q:opened.__setitem__(0,1))
while time.time()-T0<lim:
    del log[:]; opened[0]=0; press('end',.1,1.2); press('ok',.1,1.2)
    press(R.choice('66647'),.1,1.2)
    for i in range(10): press(R.choice(vol*2+['ok','ls','right','back','1','left']),.08,R.choice((.1,.2,.4)))
    n+=1
    if not opened[0]:
        press('end',.1,5); press('ok',.1,2)
        if not opened[0]: print('HANG after',n,' '.join(log[-40:]),hex(p.m32(0xf010a5cc)),'LCD',p.lcdgo,p.pend,flush=True); p.save(f'sv{seed}.snap'); break
print('END',seed,n)
