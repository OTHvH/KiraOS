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
C=tap('OK')
wa=[until(lambda s:'Start' in s.log),1.5,typed('http://127.0.0.1:8099/play.html'),top('Play'),2,*C,9.5,*C,6,('snap','r1'),
 typed('http://127.0.0.1:8099/frame.html'),top('Stream'),2,('snap','r2'),*tap('HASH'),3,('snap','r3'),*C,4,('snap','r4'),*tap('UP'),3.5,('snap','r5'),*tap('STAR'),3,('snap','r6'),*C,2.5,('snap','r7'),*tap('BACK'),2.5,('snap','r8'),
 typed('http://127.0.0.1:8099/two.html'),top('Second'),1,*tap('HASH'),2.5,*hold('RIGHT',.5),('snap','r9'),*tap('STAR'),2,('snap','r10'),*tap('HASH'),2,('snap','r11')]
threading.Thread(target=start).start()
try:
    p=play(PORT,wa,RATE,APPF%'WEB'); print('closed itself',p.left,'stack',p.stack,T); T.clear()
    import wave; w=wave.open('/tmp/bt/side.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(bytes(p.heard[44:44+(len(p.heard)-44)//2*2])); w.close(); print(p.plays,len(p.heard))
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
