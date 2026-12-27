# sysrun.py snap out.png keys... : our system put into the running phone, then keys; $SDC = card folder
from boot import *
import keys as K
O=os.environ.get('SYSO','/tmp/v6/out')
p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); p.down.clear(); S=K.sdattach(p)
b=open(O+'/SYSTEM.BIN','rb').read()
def sec(t,wall=75):
    e=p.us+t*1e6
    def cb(p):
        if p.us>=e: raise StopIteration
    try: p.run(wall,2.0,cb=cb); print('WALL',p.state(),flush=True)
    except StopIteration: pass
def call(a):
    """runs a function of ours on the phone's task that handles screens (at the next key)"""
    done=[0]
if __name__=='__main__':
    KEEP=os.environ.get('KEEP')
    if not KEEP: p.mu.mem_write(0xf03d8000,b+b'\0'*(0x17000-len(b)))
    inst=[0]
    # install() runs once, on the phone's own task, when it looks at a key list
    def h(p):
        if not inst[0]:
            inst[0]=1; r=[p.r(i) for i in range(16)]; f=p.mu.context_save(); p.w(14,0xE0000101); p.w(15,0xf03d8001); inst.append((r,f))
    def back(p): p.mu.context_restore(inst[1][1])
    syms={l.split()[2]:int(l.split()[0],16) for l in open(O+'/syms') if len(l.split())==3}
    # do the work of install() here: key list and patch
    if not KEEP:
        lst=p.m32(0xf008e47c+106*12+4); hk=[p.m32(lst+4*i) for i in range(4)]; H=syms['hooks']
        for i,x in enumerate(hk+[syms['key_hook']|1]): p.mu.mem_write(H+4*i,struct.pack('<I',x))
        p.mu.mem_write(0xf008e47c+106*12+4,struct.pack('<I',H))
        p.mu.mem_write(0xf02a0514,struct.pack('<III',0x46c04778,0xe51ff004,syms['catch_menu']|1))
        p.mu.mem_write(0xf0261bbc,struct.pack('<III',0x46c04778,0xe51ff004,syms['catch_show']|1))
        p.mu.mem_write(syms['folder_count'],struct.pack('<I',2)); p.mu.mem_write(syms['folders'],b'\x01APPS       '); p.mu.ctl_flush_tb()
    for a in(0xf025b000,): pass
    if os.environ.get('DBG'):
        for a in [int(x,16) for x in os.environ['DBG'].split(',')]:
            p.hook(a,lambda q,a=a:print('HIT',hex(a),[hex(q.r(i)) for i in range(6)],hex(q.r(14)),[hex(q.m32(q.r(13)+4*i)) for i in range(7)],flush=True))
        p.mu.ctl_flush_tb()
    if 'list' in syms and os.environ.get('DL'):
        fa=0xf0260070
        def ff(q):
            t=bytes(q.mu.mem_read(q.r(0),80)).decode('utf-16le','replace').split('\0')[0]; lr=q.r(14)&~1
            print('FIND',repr(t),flush=True)
            q.mu.hook_add(UC_HOOK_CODE,lambda u,a,z,_:print('  ->',q.r(0) if q.r(0)<1<<31 else q.r(0)-(1<<32),flush=True),begin=lr,end=lr)
        p.hook(fa,ff); p.mu.ctl_flush_tb()
    if os.environ.get('LD'):
        od=p.draw
        def dd():
            od(); g=lambda a:p.regs.get(0xa0450000+a,0)
            print('LCD',hex(g(0x8c)),hex(g(0x80)),hex(g(0x90)),{k:v for k,v in p.lay.items() if k[0]==(0 if g(0x8c)&0xfff==0xf90 else 1)},flush=True)
        p.draw=dd
    for n in os.environ.get('FN','').split():
        def fh(q,n=n,a=syms[n]):
            lr=q.r(14)&~1; print(n,[hex(q.r(i)) for i in range(4)],flush=True)
            if (n,lr) not in seen: seen.add((n,lr)); q.mu.hook_add(UC_HOOK_CODE,lambda u,a,z,_:print('  %s ='%n,hex(q.r(0)),bytes(q.mu.mem_read(q.r(1),12)) if q.r(1)>>16==0xf03e else '',flush=True),begin=lr,end=lr)
        p.hook(syms[n],fh); p.mu.ctl_flush_tb()
    seen=set()
    if os.environ.get('LT'):
        LT=collections.deque(maxlen=int(os.environ['LT'])); xs=[0]
        def lt(u,a,z,_):
            if a!=xs[0] and a!=0x1002f4a4: LT.append((hex(a),hex(p.r(13)),hex(p.r(0))))
            xs[0]=a+z
        for lo,hi in((0xf03d8000,0xf03ef000),(0x10000000,0x10060000),(0xf0260000,0xf0266000),(0,0x1000),(0x70000000,0x70010000)): p.mu.hook_add(UC_HOOK_CODE,lt,begin=lo,end=hi); p.mu.ctl_flush_tb()
        import atexit; atexit.register(lambda:print('LAST',*LT,sep='\n'))
    def bad(q):
        if q.r(0)==0 and 'run_app' in os.environ.get('FN',''):
            f=open(os.environ['SDC']+'/SNAKE.APP','rb').read()[2048:]; m=bytes(p.mu.mem_read(syms['app_area'],len(f)))
            print('BAD',[ (hex(i),f[i:i+4].hex(),m[i:i+4].hex()) for i in range(0,len(f),4) if f[i:i+4]!=m[i:i+4]][:8])
    import re as _r, subprocess as _s
    for l in _s.run(['arm-none-eabi-objdump','-d',O+'/system.elf','--no-show-raw-insn'],capture_output=True,text=True).stdout.split('\n'):
        if '<run_app>' in l and 'bl' in l: p.hook(int(l.split(':')[0],16)+4,bad)
    p.mu.ctl_flush_tb()
    dark=[0]; inj=[0]
    # 'x103b4d71' among the keys: the phone runs this function of its own, as when a call or an alarm comes in
    def ij(q):
        if inj[0] and q.mu.mem_read(q.r(0),1)==b'\x24': a=inj[0]; inj[0]=0; q.w(0,0); q.w(15,a); print('INJ',hex(a),flush=True)
    p.hook(0x103083ac,ij)
    p.hook(0x1031d1d2,lambda q:dark.__setitem__(0,dark[0]|(q.r(0)==2))); p.mu.ctl_flush_tb()
    print('patch',p.mu.mem_read(0xf02a0514,12).hex())
    ims=[]
    for k in sys.argv[3:]:
        if k[0]=='w': sec(float(k[1:]))
        elif k[0]=='x':
            inj[0]=int(k[1:],16); p.key(K.KN['side'],True); sec(.12); p.key(K.KN['side'],False); sec(3)
        else:
            print('KEY',k,flush=True)
            k,_,t=k.partition(',')
            for again in range(3):    # with the light off, the phone uses the first key only to put it on
                dark[0]=0; p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False)
                sec(.4 if dark[0] else float(t or 1))
                if not dark[0]: break
        ims.append(K.img(p))
        if p.bad: break
    g=lambda n:p.m32(syms[n])
    print(p.bad,S and S.log,{n:hex(g(n)) for n in('in_front','inside','wake_at','ask','layer','main_picture','queued','fonts_ready')},K.sys.argv[3:])
    if os.environ.get('SAVE'): p.save(os.environ['SAVE'])
    n=len(ims); c=min(n,5); o=K.Image.new('RGB',(c*380,(n+c-1)//c*324))
    for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
    o.save(sys.argv[2])
    import numpy as np
    from PIL import Image
    def fb(a,w,h):
        m=np.frombuffer(bytes(p.mu.mem_read(a,w*h*2)),'<u2').reshape(h,w).astype(int)
        return Image.fromarray(np.stack([(m>>11)<<3,(m>>5&63)<<2,(m&31)<<3],-1).astype('uint8'))
    o=Image.new('RGB',(490,320),(80,80,80)); o.paste(fb(0x61700,240,320),(0,0)); o.paste(fb(0x33d80,240,320),(250,0)); o.save('fb.png')
    print('home_state',[hex(x) for x in struct.unpack('<10H',p.mu.mem_read(syms['home_state'],20))],'look',p.mu.mem_read(syms['look_name'],12),'running',p.mu.mem_read(syms['running'],8), 'base',hex(p.m32(0xf00ca968)))
    a=syms['app_stack']; m=bytes(p.mu.mem_read(a,0x1400)); print('stack never used:',next((i for i,x in enumerate(m) if x),len(m)))
    if os.environ.get('CMP'):
        f=open(os.environ['SDC']+'/'+os.environ['CMP'],'rb').read()[2048:]; m=bytes(p.mu.mem_read(syms['app_area'],len(f)))
        print('CMP',len(f),[ (hex(i),f[i:i+4].hex(),m[i:i+4].hex()) for i in range(0,len(f),4) if f[i:i+4]!=m[i:i+4]][:8])
