import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'+sys.argv[2]+sys.argv[3]; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:%d/index.html\r\nSecond = http://127.0.0.1:%d/two.html\r\nGit = https://github.com/about\r\n'%((8099+int(float(sys.argv[3])*100),)*2))
web=subprocess.Popen([sys.executable,'-m','http.server',str(8099+int(float(sys.argv[3])*100)),'-d','/tmp/bt/web/site'],stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
PORT=8323+int(float(sys.argv[3])*100)+int(sys.argv[2])
def start():
    time.sleep(1)
    global pc
    pc=subprocess.Popen(['/tmp/r/pw/pwsh','-NoProfile','-File',R+'/program/browser.ps1','-TestPort',str(PORT),'-TestBrowser','/usr/bin/google-chrome','-TestMore','--no-sandbox','-Rounds','2'],env={**os.environ,'DOTNET_SYSTEM_GLOBALIZATION_INVARIANT':'1'},stdin=subprocess.DEVNULL)
T=[]
def mark(n):
    def f(s): T.append((n,round(s.now,1),s.got)); return True
    return f
clear=lambda s:(s.log.clear(),True)[1]
title=lambda t:until(lambda s:any(t in x and 'Loading' not in x for x in s.log))
def hold(k,sec): return [('down',k),sec,('up',k),.2]
go=[title('Start'),2,clear]
S={
'0':[*go,*tap('1'),title('Test'),3,*tap('3'),2,('snap','0a-larger'),*tap('1'),*tap('1'),2,('snap','0b-smaller'),*tap('9'),3,('snap','0c-wide'),*hold('RIGHT',2.5),1,('snap','0d-pan'),*tap('STAR'),.3,('snap','0e-fav'),*tap('0'),3,('snap','0f-start'),*hold('DOWN',2.2),1.5,('snap','0g-help'),*tap('RSOFT'),3],
'1':[*go,*tap('1'),title('Test'),2.5,*hold('LEFT',.62),*hold('UP',.29),.3,('snap','1a-ptr'),clear,*tap('OK'),title('Second'),2,('snap','1b-link'),*tap('4'),title('Test'),2,*hold('DOWN',.3),*hold('LEFT',.35),('snap','1c-ptr'),*tap('OK'),1,('snap','1d-ask'),clear,*tap('OK'),title('YES'),1,('snap','1e-yes'),clear,*hold('RIGHT',.42),('snap','1e2'),*tap('OK'),1,('snap','1e3-list'),*hold('UP',.55),('snap','1e4'),*tap('OK'),title('chose'),1,*hold('DOWN',4),1.5,('snap','1f-scrolled'),*tap('0'),2.5,('snap','1g'),*tap('RSOFT'),3],
'2':[*go,*tap('3'),8,('snap','2a-git'),*tap('8'),3,('snap','2b'),*tap('8'),3,('snap','2c'),*tap('0'),3,*tap('RSOFT'),3]}
u=float(sys.argv[3]); S['1']=[*go,*tap('1'),title('Test'),2.5,*hold('LEFT',.62),*hold('UP',u),.3,*[z for _ in range(4) for z in (clear,*tap('OK'),title('Second'),.8,*tap('4'),title('Test'),.8)],('snap','u%s'%u),*tap('0'),2,*tap('RSOFT'),3]
steps=[1]+S[sys.argv[2]]
threading.Thread(target=start).start()
try:
    p=play(PORT,steps,RATE); print('app closed itself:',p.left,'stack',p.stack,'bt events',p.events)
    import array; time.sleep(2.5)
    m=array.array('H',open(R+'/results/mirror.bin','rb').read()); f=p.fb[24*240:296*240]; print('dots that differ from what the PC thinks:',sum(x!=y for x,y in zip(m,f))); print(T)
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f',''+R[5:]+'/browser-data'])
    print(''.join(open(R+'/results/'+f).read() for f in os.listdir(R+'/results') if f[-1]=='t'))
