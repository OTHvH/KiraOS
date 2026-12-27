import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:8099/index.html\r\nSecond = http://127.0.0.1:8099/two.html\r\n')
web=subprocess.Popen([sys.executable,'-m','http.server','8099','-d','/tmp/bt/web/site'],stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
PORT=8123
def start():
    time.sleep(1)
    global pc
    pc=subprocess.Popen(['/tmp/r/pw/pwsh','-NoProfile','-File',R+'/program/browser.ps1','-TestPort',str(PORT),'-TestBrowser','/usr/bin/google-chrome','-TestMore','--no-sandbox','-Rounds','2'],env={**os.environ,'DOTNET_SYSTEM_GLOBALIZATION_INVARIANT':'1'},stdin=subprocess.DEVNULL)
T=[]
def mark(n):
    def f(s): T.append((n,round(s.now,1),s.got)); return True
    return f
top=lambda t:until(lambda s:any(t in x for x in s.log[-12:]))
clear=lambda s:(s.log.clear(),True)[1]
def hold(k,sec): return [('down',k),sec,('up',k),.2]
steps=[1,('snap','a-wait'),until(lambda s:'Start' in s.log),mark('start'),2.5,('snap','b-start'),mark('b'),clear,*tap('1'),until(lambda s:any('Test' in x and 'Loading' not in x for x in s.log)),mark('page title'),2.5,('snap','c-page'),mark('page drawn'),
 *hold('UP',.35),*hold('LEFT',.2),('snap','d'),*hold('UP',.05),
]
def finish():
    s=steps
    s+= [*tap('8'),1.5,('snap','e-down'),mark('scrolled'),*tap('8'),1.5,('snap','f-down2'),*tap('2'),*tap('2'),1.5,('snap','g-top'),
      # the field is at about y=70..90
      *hold('UP',1.2),*hold('DOWN',.62),.3,('snap','h-ptr'),*tap('OK'),1.2,('snap','i-typing'),*tap('4',.1),*tap('4',1.2),*tap('3',.1),*tap('3',1.2),*tap('HASH'),*tap('5',1.2),*tap('HASH'),*tap('7',.5),.8,('snap','j-typed'),*tap('OK'),1.5,('snap','k-enter'),clear,
      *tap('LSOFT'),2.5,('snap','l-address'),*tap('HASH'),*tap('2',1.2),*tap('RSOFT',.5),*tap('BACK'),.5,*tap('2'),2.5,('snap','m-second'),*tap('4'),2,('snap','n-back'),*tap('3'),1.5,('snap','o-larger'),*tap('9'),2.5,('snap','p-wide'),*tap('STAR'),.3,('snap','q-fav'),*tap('0'),2.5,('snap','r-start2'),mark('end'),clear,*tap('RSOFT'),3]
    return s
finish()
threading.Thread(target=start).start()
try:
    p=play(PORT,steps,RATE); print('app closed itself:',p.left,'stack',p.stack,'bt events',p.events)
    print(T); p2=play(PORT,[until(lambda s:'Start' in s.log),1,('snap','z-again')],RATE); print('second time ok',p2.own)
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
