import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:8099/index.html\r\nSecond = http://127.0.0.1:8099/two.html\r\nVideo = http://127.0.0.1:8099/video.html\r\nWhatsApp Web = http://127.0.0.1:8099/nk-whatsapp-test.html\r\n')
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
APPF='/tmp/bt/web/out/%s.APP'
wa=[until(lambda s:'Start' in s.log[-6:]),2,('snap','w1-list'),mark('list'),*hold('DOWN',.4),.3,('snap','w2-ptr'),*tap('OK'),1.5,('snap','w3-chat'),mark('chat'),*tap('2'),.8,('snap','w3b-up'),*tap('LSOFT'),.8,*tap('4',.1),*tap('4',1.2),*tap('6',1.2),*tap('OK'),1.2,('snap','w4-sent'),*tap('BACK'),.5,*tap('BACK'),1.5,('snap','w5-list'),mark('back'),*hold('DOWN',2.2),1,('snap','w6-scrolled'),lambda s:(open(R+'/results/typed.tmp','w').write('127.0.0.1:8099/two.html') if 0 else open(R+'/results/typed.tmp','w').write('http://127.0.0.1:8099/two.html'),True)[1],top('Second'),1,('snap','w7-typed'),*tap('0'),1,*tap('RSOFT'),2]
vid=[until(lambda s:'Start' in s.log),1.5,*tap('3'),top('Video'),1,('snap','v0')]+sum([[.35,('snap','v%d'%i)] for i in range(1,8)],[])+[*hold('LEFT',.6),('snap','v8'),mark('v'),*tap('0'),1.5,*tap('4'),top('WhatsApp'),1.5,('snap','x1-from-start'),*tap('BACK'),2,('snap','x2-start'),*tap('RSOFT'),2]
threading.Thread(target=start).start()
try:
    p=play(PORT,wa,RATE,APPF%'WHATSAPP'); print('closed itself',p.left,'stack',p.stack,T); T.clear()
    p=play(PORT,vid,RATE,APPF%'WEB'); print('closed itself',p.left,'stack',p.stack,T)
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
