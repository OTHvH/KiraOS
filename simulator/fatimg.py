# Sparse FAT32 card: sectors made from a folder. read(lba)->512 bytes
import os,struct
class Card:
    def __init__(s,src,start=2048,spc=32,total=61440000,fs='FAT32',noapps=False,corrupt=None,frag=True,extra=None):
        s.sec={}; s.full=int(os.environ.get('FULL','999999999')); s.savesec=[]; s.mark=False; s.start=start; s.spc=spc; rsv=38; fsz=(total//spc*4+511)//512; s.fat=start+rsv; s.data=s.fat+2*fsz
        mbr=bytearray(512); mbr[446+4]=0x0c if fs=='FAT32' else 7; struct.pack_into('<II',mbr,446+8,start,total); mbr[510:]=b'\x55\xaa'
        b=bytearray(512); b[0:3]=b'\xeb\x58\x90'; b[3:11]=b'MSDOS5.0'; struct.pack_into('<HBHB',b,11,512,spc,rsv,2); struct.pack_into('<I',b,32,total); struct.pack_into('<I',b,36,fsz); struct.pack_into('<I',b,44,2)
        b[71:82]=b'NOKIA      '; b[82:90]=b'FAT32   ' if fs=='FAT32' else b'\0'*8; b[510:]=b'\x55\xaa'
        if start: s.sec[0]=bytes(mbr)
        s.sec[start]=bytes(b); s.F={0:0x0ffffff8,1:0x0fffffff}; s.next=[100000 if frag else 5]
        root=s.ent(b'NOKIA      ',8,0,0)+s.lfn('System Volume Information')+s.ent(b'SYSTEM~1   ',0x16,s.tree([]),0)
        root+=b'\xe5'+s.ent(b'APPS       ',0x10,77,0)[1:]+s.ent(b'APPS    TXT',0x20,s.put(b'x'),1)
        for i in range(int(os.environ.get('SONGS','8'))): root+=s.lfn('Some long song name %d.mp3'%i)+s.ent(b'SONG%04dMP3'%i,0x20,0,0)
        if not noapps:
            ents=[]
            for n in sorted(os.listdir(src)):
                p=src+'/'+n
                if os.path.isdir(p): ents.append((n,s.folder(p),0,0x10))
                else:
                    d=bytearray(open(p,'rb').read())
                    if corrupt==n: d[3000]^=1
                    s.mark=n=='SAVES.SAV'; ents.append((n,s.put(bytes(d)),len(d),0x20)); s.mark=False
            for n,d in (extra or []): ents.append((n,s.put(d),len(d),0x20))
            ents.insert(2,('readme.txt',s.put(b'hi'),2,0x20))
            root+=s.ent(b'APPS       ',0x10,s.tree(ents),0)
            a=os.path.dirname(src.rstrip('/'))+'/AUDIO'
            if os.path.isdir(a): root+=s.ent(b'AUDIO      ',0x10,s.folder(a),0)
        x=os.environ.get('ROOTF')
        if x: d=open(x,'rb').read(); root+=s.ent(b'KIRA       ',0x20,s.put(d),len(d))
        x=os.environ.get('EXTRA')
        if x:
            for q in sorted(os.listdir(x)): root+=s.ent((q.upper()+' '*11)[:11].encode(),0x10,s.folder(x+'/'+q),0)
        s.F[2]=0x0fffffff; s.chain(root,first=2)
    def folder(s,p):
        return s.tree([(q,s.folder(p+'/'+q),0,0x10) if os.path.isdir(p+'/'+q) else (q,s.put(open(p+'/'+q,'rb').read()),os.path.getsize(p+'/'+q),0x20) for q in sorted(os.listdir(p))])
    def ent(s,n,a,c,z): e=bytearray(32); e[:11]=n; e[11]=a; struct.pack_into('<H',e,20,c>>16); struct.pack_into('<H',e,26,c&0xffff); struct.pack_into('<I',e,28,z); return bytes(e)
    def lfn(s,n):
        u=(n+'\0').encode('utf-16le'); u+=b'\xff'*((26-len(u)%26)%26); k=len(u)//26; r=b''
        for i in range(k,0,-1):
            c=u[(i-1)*26:i*26]; r+=bytes([i|(0x40 if i==k else 0)])+c[:10]+b'\x0f\0\x11'+c[10:22]+b'\0\0'+c[22:]
        return r
    def alloc(s):
        c=s.next[0]; s.next[0]+=3; return c        # never two in a row
    def chain(s,d,first=None):
        z=s.spc*512; cs=[]
        for i in range(0,max(1,len(d)),z):
            c=first if first and not cs else s.alloc(); cs.append(c); ch=d[i:i+z].ljust(z,b'\0')
            if s.mark: s.savesec+=[s.data+(c-2)*s.spc+j for j in range(s.spc) if i//512+j<64]
            for j in range(s.spc): s.sec[s.data+(c-2)*s.spc+j]=ch[j*512:j*512+512]
        for a,b in zip(cs,cs[1:]+[0x0fffffff]): s.F[a]=b
        return cs[0]
    def put(s,d): return s.chain(d)
    def tree(s,l):
        d=s.ent(b'.          ',0x10,0,0)+s.ent(b'..         ',0x10,0,0)
        for n,c,z,a in l:
            b,_,x=n.upper().partition('.'); 
            if n!=n.upper(): d+=s.lfn(n)
            d+=s.ent((b.ljust(8)+x.ljust(3)).encode(),a,c,z)
        return s.chain(d)
    def read(s,l):
        if s.fat<=l<s.data and l not in s.sec:
            k=(l-s.fat)*128; return struct.pack('<128I',*[s.F.get(k+i,0 if k+i<s.full else 0x0ffffff7) for i in range(128)])
        return s.sec.get(l,b'\0'*512)
