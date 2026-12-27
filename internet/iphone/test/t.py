"""The iPhone program with a real Chrome, and the Browser of the Nokia in the ARM emulator. Usage: t.py NAME"""
import sys,os,subprocess,threading,json
sys.path[:0]=['/tmp/bt/web']; name=sys.argv[1]; sys.argv=['t']
import sim_web; from sim_web import *
sim_web.LINKMEM=LINKMEM
class P2(Phone):
    def __init__(s,*a,**k):
        super().__init__(*a,**k); L,n=s.lent; s.lent=(L,n+int(os.environ.get('MORE','0'),16))
SHOTS='/tmp/sn/shots/'; os.makedirs(SHOTS,exist_ok=True)
class Snap(P2):
    marks={}
    def snap(s,n): super().snap(n); s.marks[n]=time.time()-s.t0
top=lambda t,sec=25:until(lambda s:any(t in x for x in s.log[-12:]),sec)
clear=lambda s:(s.log.clear(),True)[1]
def hold(k,sec): return [('down',k),sec,('up',k),.2]
def letters(t):
    L=[" 0", ".,?!'@-/:1", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9"]; o=[]
    for c in t:
        for i,l in enumerate(L):
            if c in l: o+=tap(str(i),.12)*(l.index(c)+1)+[1.0]
    return o
SND=[['Tube','http://127.0.0.1:8099/m/tube.html'],['Late','http://127.0.0.1:8099/m/late.html']]
P=os.environ.get('PAGE')
favs=([['Film',P]] if P else [])+(SND if sys.argv[0]=='t' and name in('tube','late') else [])+[['Test page','http://127.0.0.1:8099/index.html'],['Second','http://127.0.0.1:8099/two.html'],['Video','http://127.0.0.1:8099/video.html'],['Work','http://127.0.0.1:8099/work.html']]
T={
 'mic':[top('(1) What',40),4,('snap','m1'),*tap('OK'),4.5,('snap','m2'),*tap('OK'),2,('snap','m3'),*tap('RSOFT'),2],
 'call':[top('(1) What',40),4,*tap('OK'),2,('snap','m1'),2.2,('snap','m2'),13,('snap','m3'),*tap('OK'),1.5,('snap','m4')],
 'tube':[top('Start'),1.5,clear,*tap('1'),top('Tube'),7.0,('snap','q1'),1.0,('snap','q2'),1,('snap','q3'),*tap('HASH'),5,('snap','q4'),*tap('HASH'),2,*tap('BACK'),3,('snap','q5'),*tap('RSOFT'),2],
 'film':[top('Start'),1.5,clear,*tap('1'),top('Film'),9,('snap','q1'),.5,('snap','q2'),1.5,('snap','q3'),*tap('HASH'),7,('snap','q4'),*tap('HASH'),2,*tap('RSOFT'),2,*tap('RSOFT'),2],
 'late':[top('Start'),1.5,clear,*tap('2'),top('Late'),9.0,('snap','q1'),1.0,('snap','q2'),1,('snap','q3'),*tap('HASH'),6,('snap','q4'),*tap('HASH'),2,*tap('BACK'),3,('snap','q5'),*tap('RSOFT'),2],
 'keys':[top('Start'),1.5,clear,*tap('OK'),6,('snap','g1'),*hold('UP',.5),.5,('snap','g2'),*tap('8'),1.5,('snap','g3'),*tap('3'),2,('snap','g4'),*tap('0'),.4,('snap','g5'),4,('snap','g6'),*tap('2'),6,('snap','g7'),*tap('4'),6,('snap','g8')],
 'st':[top('Start'),.3,('snap','s1'),.7,('snap','s2'),1,('snap','s3'),1.5,('snap','s4'),*tap('DOWN'),1,('snap','s5')],
 'wa':[top('(1) What',40),2,('snap','w1'),*hold('DOWN',.4),.3,('snap','w2'),*tap('OK'),1.8,('snap','w3'),*tap('2'),1,('snap','w4'),*tap('LSOFT'),1,*tap('4',.1),*tap('4',1.2),*tap('6',1.2),*tap('OK'),1.5,('snap','w5'),*tap('BACK'),.5,*tap('BACK'),1.5,('snap','w6'),*hold('DOWN',2.2),1,('snap','w7'),*tap('LSOFT'),2,('snap','w8'),*tap('2'),3,('snap','w9'),*tap('0'),2,*tap('RSOFT'),2],
 'wk':[top('Start'),1,clear,*tap('1'),top('Test'),2,*tap('LSOFT'),3,('snap','e1'),*tap('BACK'),1,('snap','e2'),*tap('2'),3,('snap','e3'),*tap('2'),3,('snap','e4')],
 'more':[top('Start'),1,clear,*tap('1'),top('Test'),2,*tap('8'),1,('snap','c1'),*hold('DOWN',2.5),.6,('snap','c2'),*tap('HASH'),2,('snap','c3'),*hold('DOWN',1),.5,('snap','c4'),*tap('STAR'),2,('snap','c5'),*tap('HASH'),2,*tap('3'),1.5,('snap','c6'),*tap('9'),3,('snap','c7'),*hold('RIGHT',2.5),.8,('snap','c8'),*tap('9'),2.5,*tap('0'),2,*tap('3'),3,('snap','c9'),*tap('HASH'),2.5,('snap','d1'),*tap('RIGHT'),1,('snap','d2'),*tap('HASH'),2,*tap('4'),2,*tap('RIGHT'),.8,('snap','d3'),*tap('RSOFT'),2],
 'scroll':[top('Start'),.7,('snap','c0'),1,('snap','c1'),clear,*tap('1'),top('Test'),3,*tap('8'),.3,('snap','c2'),.5,('snap','c3'),1,('snap','c4'),2,('snap','c5'),*tap('8'),2,('snap','c6'),*tap('2'),2,('snap','c7'),*tap('HASH'),3,('snap','c8'),*tap('HASH'),2,('snap','c9')],
 'short':[top('Start'),2,clear,*tap('1'),top('Test'),4,('snap','a2'),],
 'first':[top('Start'),2,('snap','a1'),clear,*tap('1'),top('Test'),3,('snap','a2'),*tap('8'),1.5,('snap','a3'),*tap('2'),1.5,('snap','a4'),*hold('UP',1.2),*hold('DOWN',.62),.3,('snap','a5'),*tap('OK'),1.2,('snap','a6'),*letters('hi'),.5,('snap','a7'),*tap('OK'),2,('snap','a8'),*tap('LSOFT'),2.5,('snap','a9'),*tap('BACK'),.5,*tap('2'),top('Second'),2.5,('snap','b1'),*tap('4'),2.5,('snap','b2'),*tap('9'),3,('snap','b3'),*tap('9'),2.5,*tap('STAR'),.4,('snap','b4'),*tap('0'),2.5,('snap','b5'),*tap('RSOFT'),2],
}
def tones(p):
    import struct
    if not p.chunks: return
    def hz(q):
        v=struct.unpack('<%dh'%(len(q)//2),q); z=[i for i in range(1,len(v)) if v[i-1]<0<=v[i]]; return 16000*(len(z)-1)/(z[-1]-z[0]) if len(z)>2 else 0
    L=[(t,hz(b)) for t,b in p.chunks]; gaps=[round(t,1) for t,h in L if not h]
    print('marks',{n:round(t,1) for n,t in p.marks.items()},[(round(t,1),round((h-300)/50,1)) for t,h in L if t>p.marks.get('q3',0)][::6]); print('sound: film time heard minus clock',[round((h-300)/50-t,2) for t,h in L if h>250][::12],'silent parts at',gaps[:60])
    for n,t in p.marks.items():
        c=[h for a,h in L if a<=t<a+.07]; print(n,'heard then: film second %.2f'%((c[0]-300)/50) if c and c[0] else n+' silent')
web=subprocess.Popen([sys.executable,'/tmp/sn/test/slow.py',os.environ.get('SLOW','0')],stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
node=subprocess.Popen(['node','/tmp/sn/test/run.mjs'],env={**os.environ,'ASK':'40','FAVS':json.dumps(favs),'LOG':'1','WEBKIT':os.environ.get('WEBKIT',''),'NODE_NO_WARNINGS':'1'},stdout=open('/tmp/sn/log.txt','w'),stderr=subprocess.STDOUT)
time.sleep(6 if os.environ.get('WEBKIT') else 2.5)
sim_web.shotdir=SHOTS
try:
    p=Snap(os.environ.get('APPF','/tmp/bt/web/out/WEB.APP'),LOOKFILE,1082,iter(T[name]),int(os.environ.get('RATE','60000'))); p.run(''); print('plays',p.plays) if p.plays else 0; tones(p); print('closed itself',p.left,'stack',p.stack,'films',p.fast,'bytes',p.got)
except BaseException as e: print('ERR',repr(e)[:300],'films',p.fast,'got',p.got,'credits',p.credits,'open',p.open,'conn',p.c,'shut',p.shutdown,'mem',p.b.mem_read(0xF0190000+8+512+4*240*320+0x18000+0x2000+0x840,48).hex(),'log',p.log[-8:])
finally:
    node.terminate(); web.terminate(); print(open('/tmp/sn/log.txt').read()[-1500:])
