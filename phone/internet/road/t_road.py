from sim import *
import random
M=Phone.MAC
def R(x,y,w,h,c): return struct.pack('<cHHHHBH',b'R',x,y,w,h,0xF0,c)+fill(w*h-1)
def fill(n):
    o=b''
    while n: k=min(n,2112); o+=bytes([0x80|k-1]) if k<=64 else bytes([0xF8|k-65>>8,k-65&255]); n-=k
    return o
rnd=random.Random(3)
def noise(w=240,h=272):
    d=[rnd.randrange(65536) for _ in range(w*h)]; return struct.pack('<cHHHH',b'R',0,0,w,h)+b''.join(b'\xF0'+struct.pack('<H',v) for v in d),d
def go(n,script,phone=None,devices=[PC,M],**k):
    p=phone or Phone(NOKIA,{},v=0); p.program=getattr(p,'program',None) or Program(); p.program.phone=p
    w=run(n,p,devices,script,cls=Road,**k) if 0 else None
    print('==',n); w=Road(t_pan.APP,LOOK,p,devices,script,**{x:y for x,y in k.items() if x in('near','bt')}); w.leave=k.get('leave',())
    try: w.run([])
    except BaseException as e: print('  FAILED',type(e).__name__,e,'time',w.now,w.log[-14:]); print(p.log[-10:]); w.snap('bad'); Sim.shots['bad'].save('/tmp/bt/web/shots/bad.png'); raise
    print('  closed itself',w.left,'stack',w.stack,'time %.1f s'%(w.now/1000),'calls',p.program.calls)
    for i in range(300): w.now+=100; w.step()
    print('  30 s later quiet; radio',[hex(x) for x in w.b.ops][-3:]); return w
hello=lambda s:any('Hello'==x for x in s.log[-6:])
def when(n):
    def f(s): print('  %-22s %.1f s'%(n,s.now/1000)); return True
    return f
def big(s):
    pr=s.phone.program; b,s.want=noise(); s.t0=s.now; pr.size=len(b); pr.todo=b+b'E'; return True
def feed(s):
    pr=s.phone.program
    while pr.todo and pr.sent-pr.taken<7000: pr.say(pr.todo[:1000]); pr.todo=pr.todo[1000:]
    if not s.phone.tcp or pr.todo or pr.taken!=pr.sent: return False
    print('   %d bytes in %.1f s'%(pr.size,(s.now-s.t0)/1000)); s.now+=0; assert s.fb[24*240:296*240]==s.want,'picture differs'; print('   every dot right'); return True
def key(s): s.queue.append(KEY['OK']); s.t0=s.now; s.n0=s.phone.program.answers[-1][5]; return True
def heard(s):
    a=s.phone.program.answers[-1]
    if a[5]==s.n0: return False
    print('   key there after %d ms'%(s.now-s.t0)); assert a[6+s.n0%8]==4; return True
ask=lambda s:(s.phone.program.ask(),True)[1]
def f(**k): return lambda s:(s.phone.program.__dict__.update(k),True)[1]
def text(t): return lambda s:any(t in x for x in s.log[-8:])
T=sys.argv[1:] or ['plain','shut','lossy','nohot','frozen','drop','taken','none','again','end','old']
for n in T:
    P=lambda **k:Phone(NOKIA,{},v=int(os.environ.get('V','0')),**k)
    if n=='plain': go(n,[2000,'snap:r1',hello,when('connected'),'snap:r2',big,feed,key,heard,key,heard,20000,when('20 s idle'),big,feed,'END'],P())
    if n=='shut': p=P(); p.program=Program(); p.program.open=False; go(n,[text('start Nokia'),when('told to open it'),'snap:r3',9000,f(open=True),hello,when('connected'),'END'],p)
    if n=='lossy': go(n,[hello,when('connected'),big,feed,key,heard,'END'],P(lose=.05))
    if n=='nohot': 
        p=P(psm_ok=0); go(n,[text('Calling the iPhone'),when('tries'),text('Calling the PC'),when('PC again'),lambda s:(setattr(s.phone,'psm_ok',1),True)[1],hello,when('connected'),'END'],p)
    if n=='frozen':
        fr=lambda v:lambda s:(setattr(s.phone,'frozen',v),True)[1]
        go(n,[hello,fr(1),when('stands still'),13500,new,fr(0),hello,when('again'),big,feed,'END'],P())
    if n=='drop':
        go(n,[hello,new,lambda s:(setattr(s.phone,'open',0),s.phone.tcp.clear(),s.phone.sig(6,0x55,struct.pack('<HH',s.phone.scid,0x41)),True)[-1],when('hung up'),hello,when('again'),big,feed,'END'],P())
    if n=='taken': go(n,[hello,new,Road.take_back,when('memory gone'),3000,'snap:r4',lambda s:(setattr(s,'enough',1),True)[1],hello,when('again'),big,feed,'END'],P())
    if n=='none': go(n,[60000,when('nobody'),'BACK'],P(),devices=[PC])
    if n=='end': go(n,[text('Calling the iPhone'),200,'END'],P())
    if n=='old': Road.leave=('ROAD.BIN',); go(n,[40000,'BACK'],P()); Road.leave=()
    if n=='again':
        w=go(n,[hello,when('first'),'END'],P()); w.taken=0; w.script=[hello,when('second'),big,feed,'END']; t=w.now; w.log.clear(); w.u.mem_write(AREA,b'\0'*0x5000); w.u.mem_write(AREA,open(t_pan.APP,'rb').read()[2048:]); hp=w.b.heap; w.run([]); print('  second time: closed',w.left,'after %.1f s'%((w.now-t)/1000),'new memory',w.b.heap-hp)
    if n=='phonefirst': go(n,[hello,when('connected'),big,feed,'END'],P(),devices=[M,PC])
    if n=='phonefirstshut': p=P(); p.program=Program(); p.program.open=False; go(n,[text('Calling the PC'),4000,text('Calling the PC'),when('PC tried too'),text('start Nokia'),when('told to open it'),f(open=True),hello,when('connected'),'END'],p,devices=[M,PC])
    if n=='phonefirstnohot': go(n,[30000,when('still trying'),lambda s:(setattr(s.phone,'psm_ok',1),True)[1],hello,when('connected'),'END'],P(psm_ok=0),devices=[M,PC])
    if n=='mic':
        def on(s): s.phone.program.say(b'M\1'); s.phone.program.k3=1; s.t0=s.now; return True
        def talk(s):
            pr=s.phone.program
            if s.now-getattr(s,'q',0)>60: s.q=s.now; pr.conn['out']+=b'\3\0\0'; pr.phone.push(pr.conn)
            return s.now-s.t0>4000
        p=P(); go(n,[hello,on,talk,when('4 s of sound'),lambda s:print('   sound bytes',len(s.phone.program.snd),'states',s.phone.program.states,'right',s.phone.program.snd==s.said[:len(s.phone.program.snd)],'made',len(s.said)) or True,'END'],p,devices=[M,PC])
