import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:8099/index.html\r\nSecond = http://127.0.0.1:8099/two.html\r\nVideo = http://127.0.0.1:8099/video.html\r\nWhatsApp Web = http://127.0.0.1:8099/nk-whatsapp-extra.html\r\n')
shutil.rmtree('/tmp/bt/site2',ignore_errors=True); shutil.copytree('/tmp/bt/web/site','/tmp/bt/site2'); shutil.copy('/tmp/bt/site2/nk-call.html','/tmp/bt/site2/nk-whatsapp-test.html')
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
wa=[top('WhatsApp'),5,('snap','c1'),mark('click'),*tap('OK'),2,('snap','c2'),2.2,('snap','c3'),13,('snap','c4'),mark('hang'),*tap('OK'),1.5,('snap','c5')]
threading.Thread(target=start).start()
try:
    Phone.nofat=int(os.environ.get('NOFAT','0'))
    p=play(PORT,wa,RATE,APPF%'WHATSAPP'); print('closed itself',p.left,'stack',p.stack,T); T.clear()
    print(p.plays)
    import struct
    on=0
    for t,f,b in p.track:
        pass
    L=[(t,max(abs(x) for x in struct.unpack('<%dh'%(len(q)//2),q))) for t,q in p.chunks]
    o=''
    for t,v in L[::1]: o+=' %.1f:%d'%(t,v) if v>40 or 1 else ''
    print(o)
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
