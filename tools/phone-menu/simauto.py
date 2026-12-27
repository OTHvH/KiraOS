# a pretend phone in boot mode for phone-menu.ps1; the program itself is only answered for
import os,tty,sys,subprocess,threading,time,struct,shutil
D='/tmp/t/pc'; shutil.rmtree(D,ignore_errors=True); shutil.copytree('/tmp/one/pcx',D); C='/tmp/t/pccard'; shutil.rmtree(C,ignore_errors=True); os.makedirs(C+'/APPS/BOOKS'); open(C+'/APPS/BOOKS/MINE.NKB','w').write('x')
open(C+'/APPS/READER.APP','w').write('x'); os.makedirs(C+'/APPS/PHOTOS'); open(C+'/APPS/PHOTOS/MORNING.BMP','w').write('x'); open(C+'/APPS/PHOTOS/MINE.BMP','w').write('x'); old=bytearray(32768)
for i in range(64): old[512*i:512*i+8]=b'NKSV'+struct.pack('<I',i); old[512*i+20]=i+1
old[512*5]=0; open(C+'/APPS/SAVES.SAV','wb').write(old)
os.makedirs(C+'/APPS/GAMEBOY'); open(C+'/APPS/GAMEBOY/SAVES.GBS','w').write('mine'); open(C+'/APPS/GAMEBOY/MYGAME.GB','w').write('mine')
open(C+'/APPS/HOME.APP','w').write('old'); m,s=os.openpty(); tty.setraw(m); tty.setraw(s); mem={}
def rd(n):
    b=b''
    while len(b)<n: b+=os.read(m,n-len(b))
    return b
def wr(b):
    while b: b=b[os.write(m,b):]
def e(n): r=rd(n); wr(r); return int.from_bytes(r,'big')
def st(): wr(b'\0\0')
def phone():
    for h in(0xa0,0x0a,0x50,0x05): x=rd(1)[0]; assert x==h; wr(bytes([x^0xff]))
    while 1:
        c=e(1)
        if c==0xa2: a=e(4); e(4); wr(b'\x62\x60')
        elif c==0xd2: a=e(4); e(4); st(); v=e(2); st(); print('write16',hex(a),hex(v),flush=True)
        elif c==0xd7:
            a=e(4); n=e(4); e(4); st(); d=rd(n); mem[a]=d; x=0
            for i in range(0,n,2): x^=d[i]|d[i+1]<<8
            wr(x.to_bytes(2,'big')); st()
        elif c==0xd1:
            a=e(4); n=e(4); st(); d=mem[a]
            for i in range(0,4*n,4): wr(d[i:i+4][::-1])
            st()
        elif c==0xd5: a=e(4); st(); print('jump',hex(a),flush=True); break
    assert rd(1)==b'H'; wr(b'NK06'); assert rd(1)==b'G'; time.sleep(3); wr(b'K'); print('red key',flush=True)
threading.Thread(target=phone,daemon=True).start()
keys=sys.argv[1:]; K='/tmp/t/pckey'
def press():
    for k in keys:
        while os.path.exists(K): time.sleep(.1)
        time.sleep(1.2); open(K,'w').write(k)
if os.path.exists(K): os.remove(K)
threading.Thread(target=press,daemon=True).start()
r=subprocess.run(['/tmp/r/pw/pwsh','-NoProfile','-File',D+'/phone-menu.ps1','-Auto','-Port',os.ttyname(s),'-TestCard',C,'-TestKeys',K,'-WaitSeconds','15'],timeout=100); print('exit',r.returncode)
b=open(C+'/APPS/SAVES.SAV','rb').read(); print(len(b),all(b[512*i:512*i+8]==b'NKSV'+struct.pack('<I',i) for i in range(576)),all(b[512*i+20]==i+1 for i in range(64) if i!=5),os.path.exists(C+'/APPS/BOOKS/MINE.NKB'),not os.path.exists(C+'/APPS/READER.APP'))

print('photos',os.listdir(C+'/APPS/PHOTOS'),'files',sum(len(f) for _,_,f in os.walk(C)))

print('games kept',open(C+'/APPS/GAMEBOY/SAVES.GBS').read()=='mine',os.path.exists(C+'/APPS/GAMEBOY/MYGAME.GB'))
