# simw.py: change.ps1 against a pretend phone that runs the real write.bin on a strict pretend chip
import os,tty,sys,subprocess,threading,shutil,random,glob
sys.path.insert(0,'/tmp/perm'); import wsim
W=wsim; P=0x3a0000
FW=open('/tmp/fw/fw.bin','rb').read(); orig=FW+random.Random(5).randbytes(P-len(FW))+random.Random(1).randbytes(0x60000)
A=None; B=open('/tmp/perm/o2/block-5000.bin','rb').read()
def im(a=None,b=None):
    d=bytearray(orig)
    if a: d[0x368000:0x369000]=a
    if b: d[0x5000:0x6000]=b
    return bytes(d)
class Live(list):   # wsim's queue, fed by the cable
    pass
def run(name,flash,restore,word=None,**k):
    T='/tmp/perm/w-'+name; shutil.rmtree(T,ignore_errors=True); shutil.copytree('/tmp/perm/change2',T+'/change'); os.makedirs(T+'/phone-backup')
    for i in(1,2): open(T+'/phone-backup/phone-1-copy%d.bin'%i,'wb').write(orig)
    chip=W.Chip(flash,**k); m,s=os.openpty(); tty.setraw(m); tty.setraw(s); mem={}
    def rd(n):
        b=b''
        while len(b)<n: b+=os.read(m,n-len(b))
        return b
    def wr(b):
        while b: b=b[os.write(m,b):]
    def e(n): r=rd(n); wr(r); return int.from_bytes(r,'big')
    st=lambda: wr(b'\0\0'); info={}
    def phone():
        for h in(0xa0,0x0a,0x50,0x05): x=rd(1)[0]; wr(bytes([x^0xff]))
        while 1:
            c=e(1)
            if c==0xa2: e(4); e(4); wr(b'\x62\x60')
            elif c==0xd2: e(4); e(4); st(); e(2); st()
            elif c==0xd4: e(4); e(4); st(); e(4); st()
            elif c==0xd7:
                a=e(4); n=e(4); e(4); st(); d=rd(n); mem[a]=d; x=0
                for i in range(0,n,2): x^=d[i]|d[i+1]<<8
                wr(x.to_bytes(2,'big')); st()
            elif c==0xd1:
                a=e(4); n=4*e(4); st(); d=mem.get(a) or (b'\1\0\0\0' if a==0xa0510000 else bytes(chip.d[a:a+n])); wr(b''.join(d[i:i+4][::-1] for i in range(0,n,4))); st()
            elif c==0xd5: e(4); st(); break
        W.W=mem[0x70008000]
        # one byte at a time from the cable: the program's own reading and sending
        class Q:
            def __init__(s,x): pass
            def __bool__(s): return True
            def pop(s,i): return rd(1)[0]
        class G(bytearray):
            def append(s,b): wr(bytes([b]))
        src=open('/tmp/perm/wsim.py').read().split("if __name__")[0].replace("got=bytearray()","got=G()").replace("q=list(send)","q=Q(send)")
        ns={'G':G,'Q':Q}; exec(src,ns); ns['W']=mem[0x70008000]; ns['Off']=W.Off
        try: ns['session'](chip,b'')
        except Exception as x: info['end']=repr(x)[:60]
    threading.Thread(target=phone,daemon=True).start()
    a=['/tmp/r/pw/pwsh','-NoProfile','-File',T+'/change/change.ps1','-Port',os.ttyname(s),'-WaitSeconds','15','-TestWord',word or('RESTORE' if restore else 'WRITE')]+(['-Restore'] if restore else [])
    r=subprocess.run(a,timeout=280,capture_output=True,text=True)
    log=open(glob.glob(T+'/change/results/*')[0]).read(); last=[l[13:] for l in log.split('\n') if any(w in l for w in('RESULT','Stopped','Something','DONE'))]
    print('##',name,'exit',r.returncode,'steps',chip.n,info,'\n  ','\n   '.join(last),r.stderr[-200:],flush=True); return bytes(chip.d)
w=sys.argv[1]
if w=='a': d=run('make',orig,False,word=',right,write'); print('   right:',d==im(None,B)); d=run('again',d,False); print('   right:',d==im(None,B)); d=run('back',d,True); print('   right:',d==orig)
if w=='b':
    bad=bytearray(im(None,B)); bad[0x5000:0x6000]=os.urandom(4096); x=bytes(bad); print('   right:',run('repair',x,True)==orig); print('   untouched:',run('garbage',x,False)==x)
    x=bytearray(orig); x[0x200000]^=1; x=bytes(x); print('   untouched:',run('otherphone',x,False)==x)
if w=='c':
    print('   untouched:',run('no-word',orig,False,word='STOP')==orig); print('   untouched:',run('locked',orig,False,lock=True)==orig)
    d=run('power',orig,False,cut=5,part=.5); print('   damaged',d!=orig and d!=im(None,B)); print('   right:',run('power-repair',d,True)==orig)
