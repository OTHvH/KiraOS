import os,tty,sys,subprocess,threading,time,shutil,random
T='/tmp/perm/t-'+sys.argv[1]; shutil.rmtree(T,ignore_errors=True); shutil.copytree('/tmp/perm/testrun2',T+'/rehearsal'); C=T+'/card'; os.makedirs(C+'/APPS'); open(C+'/APPS/HOME.APP','w').write('x'); os.makedirs(T+'/phone-backup')
how=sys.argv[1]; fl=bytearray(open('/tmp/fw/fw.bin','rb').read()[:0x3a0000].ljust(0x3a0000,b'\xff')); 
if True: fl[0x367344:0x368000]=bytes(0x368000-0x367344); fl[0x368000:0x36a123]=random.Random(9).randbytes(0x2123); fl[0x370000:0x371000]=bytes(4096)
if how=='mixfull': fl[0x367344:0x3a0000]=random.Random(9).randbytes(0x3a0000-0x367344)
priv=bytes(random.Random(2).randbytes(0x60000))
for i in(1,2): open(T+'/phone-backup/phone-20261225-1-copy%d.bin'%i,'wb').write(fl+priv)
fl+=bytearray(random.Random(3).randbytes(0x60000))   # its own data is newer than in the backup
whole=bytes(fl)
if how=='notempty': fl[0x368100]=0
if how=='changed': fl[0x5100]^=1
ID=bytes.fromhex({'locked':'c225361c0000'}.get(how,'c22536000000'))
m,s=os.openpty(); tty.setraw(m); tty.setraw(s); mem={}
def rd(n):
    b=b''
    while len(b)<n: b+=os.read(m,n-len(b))
    return b
def wr(b):
    while b: b=b[os.write(m,b):]
def e(n): r=rd(n); wr(r); return int.from_bytes(r,'big')
def st(): wr(b'\0\0')
reads=[0]
def phone():
    for h in(0xa0,0x0a,0x50,0x05): x=rd(1)[0]; assert x==h; wr(bytes([x^0xff]))
    while 1:
        c=e(1)
        if c==0xa2: e(4); e(4); wr(b'\x62\x60')
        elif c==0xd2: a=e(4); e(4); st(); v=e(2); st(); print('write16',hex(a),hex(v),flush=True)
        elif c==0xd4: a=e(4); e(4); st(); v=e(4); st(); print('write32',hex(a),hex(v),flush=True)
        elif c==0xd7:
            a=e(4); n=e(4); e(4); st(); d=rd(n); mem[a]=d; x=0
            for i in range(0,n,2): x^=d[i]|d[i+1]<<8
            wr(x.to_bytes(2,'big')); st()
        elif c==0xd1:
            a=e(4); n=4*e(4); st(); d=mem.get(a) or (b'\1\0\0\0' if a==0xa0510000 else bytes(fl[a:a+n])); assert len(d)==n
            if how=='shaky' and a==0x3b0000:
                reads[0]+=1
                if reads[0]==2: d=b'\1'+d[1:]
            wr(b''.join(d[i:i+4][::-1] for i in range(0,n,4))); st()
        elif c==0xd5: a=e(4); st(); print('jump',hex(a),flush=True); break
        else: raise Exception(hex(c))
    assert rd(1)==b'H'; wr(b'NK07'); assert rd(1)==b'I'; wr(ID); assert rd(1)==b'G'; time.sleep(1); wr(b'K'); time.sleep(2); open(T+'/key','w').write('1')
threading.Thread(target=phone,daemon=True).start()
r=subprocess.run(['/tmp/r/pw/pwsh','-NoProfile','-File',T+'/rehearsal/test-run.ps1','-Port',os.ttyname(s),'-TestCard',C,'-TestKeys',T+'/key','-WaitSeconds','15'],timeout=200,capture_output=True,text=True); print('exit',r.returncode,r.stderr[-300:])
import glob; print(open(glob.glob(T+'/rehearsal/results/*')[0]).read()); print('on card',os.listdir(C),open(C+'/KIRA','rb').read()==open('/tmp/perm/o2/KIRA','rb').read())

for f in sorted(os.listdir(T+'/phone-backup')): b=open(T+'/phone-backup/'+f,'rb').read(); print(f,len(b),'= the phone' if b==bytes(fl) else '= old')
