"""Everything together: WEB.APP + ROAD.BIN + the phone's own Bluetooth code in the ARM emulator, a pretend iPhone hotspot, and
the iPhone program itself with a real Chrome behind it."""
import sys,os,subprocess,json,signal,re
src=open('/tmp/bt/web/road/t_road.py').read().split("T=sys.argv[1:]")[0]; name=sys.argv[1]
sys.path.insert(0,'/tmp/bt/web/road'); exec(src)
class Bridge(Program):
    sock=None
    def call(p,sp): p.calls+=1; p.conn=None; return p.open
    def got(p,c,d):
        if p.conn is not c:
            if p.sock: p.sock.close()
            p.conn=c; p.sock=socket.create_connection(('127.0.0.1',1082),3); p.sock.setblocking(False)
        p.sock.sendall(d)
    def gone(p,sp): p.sock and p.sock.close(); p.sock=None
    def look(p):
        if not p.sock or not p.conn or len(p.conn['out'])>12000: return
        try: d=p.sock.recv(4000)
        except BlockingIOError: return
        except OSError: d=b''
        if d: p.conn['out']+=d; p.phone.push(p.conn)
        else: p.sock.close(); p.sock=None; p.phone.seg(p.conn,0x11)
T0=time.time(); lastt=[0]
class Live(Road):
    limit=150000
    def step(s,*a):
        d=s.now/1000-(time.time()-T1[0]); 
        if d>0: time.sleep(d)
        s.phone.program.look(); (time.time()-lastt[0]>5) and (lastt.__setitem__(0,time.time()),print('    now %.1f real %.1f'%(s.now/1000,time.time()-T1[0]),s.log[-6:],flush=True)); s.late=max(getattr(s,'late',0),-d); return super().step(*a)
T1=[0]
favs=[['Test page','http://127.0.0.1:8099/index.html'],['Second','http://127.0.0.1:8099/two.html'],['Video','http://127.0.0.1:8099/video.html']]
web=subprocess.Popen([sys.executable,'-m','http.server','8099','-d','/tmp/bt/web/site'],stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
node=subprocess.Popen(['node','/tmp/sn/test/run.mjs'],env={**os.environ,'FAVS':json.dumps(favs),'LOG':'1','NODE_NO_WARNINGS':'1'},stdout=open('/tmp/sn/log.txt','w'),stderr=subprocess.STDOUT)
time.sleep(3)
def K(k): return [lambda s:(s.queue.append(KEY[k]),setattr(s,'down',1<<KEY[k]),True)[2],120,lambda s:(setattr(s,'down',0),True)[1],200]
S={'go':[text('Start'),when('start page'),500,'snap:n0',1000,'snap:n7',500,'snap:n1',*K('1'),text('Test'),when('page'),3000,'snap:n2',*K('8'),1500,'snap:n3',*K('LSOFT'),2500,'snap:n4',*K('BACK'),*K('3'),text('Video'),4000,'snap:n5',4000,'snap:n6',*K('0'),2000,*K('RSOFT'),4000],
 'leave':[text('Start'),500,'snap:n0',1000,'snap:n4',1000,'snap:n5',*K('1'),text('Test'),2000,when('page'),lambda s:(node.send_signal(signal.SIGSTOP),True)[1],when('the app stands still'),new,20000,'snap:n1',lambda s:(node.send_signal(signal.SIGCONT),True)[1],when('the app is back'),text('Test'),when('page again'),1000,'snap:n2',3000,'snap:n3','END']}
p=Phone(NOKIA,{},v=0,lose=float(os.environ.get('LOSE','0'))); p.program=Bridge(); p.program.phone=p
w=Live(t_pan.APP,LOOK,p,[PC,M],S[name]); T1[0]=time.time()
try: w.run([]); print('closed itself',w.left,'stack',w.stack,'after %.1f s, at most %.1f s behind'%(w.now/1000,w.late))
except BaseException as e: print('FAILED',repr(e)[:300],w.now,w.log[-12:]); w.snap('bad'); 
finally:
    node.send_signal(signal.SIGCONT); node.terminate(); web.terminate()
    for k,v in Sim.shots.items(): v.save('/tmp/sn/shots/%s.png'%k)
    print(open('/tmp/sn/log.txt').read()[-300:])
