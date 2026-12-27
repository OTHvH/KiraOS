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
Phone.films=int(os.environ.get('FILMS','1'))
steps=[top('Start'),1.5,*tap('3'),4,('snap','f1'),mark('a'),5,('snap','f2'),mark('b'),*tap('0'),2,*tap('1'),3,('snap','f3'),*tap('8'),.7,('snap','f4'),2.5,('snap','f5')]
threading.Thread(target=start).start()
try:
    p=play(PORT,steps,RATE,APPF%'WEB'); print('closed itself',p.left,'stack',p.stack,T); T.clear()
    print(p.plays)
finally:
    print('films',p.fast,getattr(p,'fasttime',0))
    open('/tmp/front.bin','wb').write(bytes(p.b.mem_read(0xF0190000+8+2*240*320,2*240*272)))
    p.c and p.c.close()
    time.sleep(6)
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
