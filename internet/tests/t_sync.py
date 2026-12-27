import sys,shutil,threading,subprocess,time,os,shutil,json
from sim_web import *
RATE=int(sys.argv[1]) if len(sys.argv)>1 else 60000
R='/tmp/bt/run'; shutil.rmtree(R,ignore_errors=True); shutil.copytree('/tmp/bt/web/pc',R)
open(R+'/favourites.txt','w').write('# x\r\nTest page = http://127.0.0.1:8099/sync.html\r\nSecond = http://127.0.0.1:8099/two.html\r\n')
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
SEE=[]
def watch(s,st={}):
    st.setdefault('t',s.now); im=s.img().convert('L'); SEE.append((s.now,im.getpixel((60,60)))); return s.now-st['t']>28
steps=[1,until(lambda s:'Start' in s.log),1.5,*tap('1'),watch,*tap('2'),1]
threading.Thread(target=start).start()
try:
    p=play(PORT,steps,RATE); print('app closed itself:',p.left,'stack',p.stack,'bt events',p.events)
    print(p.plays,len(p.heard)); import array
    a=array.array('h',bytes(p.heard[44:44+(len(p.heard)-44)//2*2])); t0=p.plays[0][1]; on=[]; q=False
    for i in range(0,len(a)-160,160):
        l=max(a[i:i+160])>2000
        if l and not q: on.append(round(t0+i/16000,2))
        q=l
    im=[]; q=False
    for x,v in SEE:
        if (v>128)!=q:
            q=v>128
            if q: im.append(round(x,2))
    print('beeps',on); print('flashes',im); import wave; w=wave.open('/tmp/bt/snd.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(bytes(p.heard[44:])); w.close()
finally:
    pc.terminate(); web.terminate(); subprocess.run(['pkill','-f','bt/run/browser-data'])
    print("".join(open(R+"/results/"+f,errors="replace").read() for f in sorted(os.listdir(R+"/results")) if f.endswith("txt"))[-3500:])
