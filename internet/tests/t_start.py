import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:8099/index.html\r\nSecond = http://127.0.0.1:8099/two.html\r\nVideo = http://127.0.0.1:8099/video.html\r\nWhatsApp Web = http://127.0.0.1:8099/nk-whatsapp-extra.html\r\n')
shutil.rmtree('/tmp/bt/site2',ignore_errors=True); shutil.copytree('/tmp/bt/web/site','/tmp/bt/site2'); shutil.copy('/tmp/bt/site2/nk-whatsapp-extra.html','/tmp/bt/site2/nk-whatsapp-test.html')
web=subprocess.Popen([sys.executable,'-m','http.server','8099','-d','/tmp/bt/site2'],stderr=open('/tmp/web.log','w'),stdout=subprocess.DEVNULL)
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
typed=lambda x:lambda s:(open(R+'/results/typed.tmp','w').write(x),True)[1]
open(R+'/files to send/holiday photo.jpg','wb').write(b'x'*1234)
steps=[top('Start'),2,('snap','s1'),*tap('DOWN'),*tap('DOWN'),1,('snap','s2'),*tap('OK'),3,('snap','s3'),*tap('0'),2.5,('snap','s4'),*tap('RIGHT'),1.2,('snap','s5'),*tap('STAR'),1,('snap','s6'),*tap('2'),1.5,('snap','s7'),
 *tap('DOWN'),*tap('DOWN'),*tap('HASH'),1.5,('snap','s8'),*tap('STAR'),1,('snap','s9'),*tap('2'),3,('snap','s10'),*tap('LSOFT'),2.5,('snap','s11'),*tap('BACK'),.6,*hold('DOWN',1.5),1,('snap','s12'),*tap('RIGHT'),*tap('RIGHT'),1,('snap','s13')]
threading.Thread(target=start).start()
try:
    p=play(PORT,steps,RATE,APPF%'WEB'); print('closed itself',p.left,'stack',p.stack,T); T.clear()
    print(p.plays)
finally:
    print(open(R+'/favourites.txt').read()); print(open(R+'/recent.txt').read())
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
