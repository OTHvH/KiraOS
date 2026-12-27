# smooth scrolling must leave the same picture as drawing the whole screen, and that picture must be the file
import sys,random,glob; sys.path.insert(0,'test'); from appsim import *
C='home/For the card/APPS'; L='/tmp/KiraOS/card/APPS/LOOKS/DUSK.LKS'; u=struct.unpack_from
R=random.Random(int(sys.argv[1])); n=0
for t in range(int(sys.argv[2])):
    k=['OK']+R.choices(['DOWN','UP','OK','VOLUP','STAR','3','1','LEFT','RIGHT','HOLD:DOWN:40','HOLD:UP:20'],[9,5,5,2,1,2,1,1,2,2,1],k=R.randrange(1,30))
    a=Sim('out/MANHWA.APP',C,L); a.version=5; a.run(k)
    b=Sim('out/MANHWA.APP',C,L); b.version=4
    b.u.mem_write(NK+4*b.f.index('version'),struct.pack('<I',4)); b.run(k)
    assert a.fb==b.fb,k; n+=1
for part in(0,1):                      # rows of the file against the screen, whole-width size
    d=open(glob.glob(C+'/MANHWA/PEPP*/C000000%d.NKW'%part)[0],'rb').read()
    w,h,bl=u('<3I',d,8); per=512+w*64; per=(per+511)//512*512; m=0; y=0
    a=Sim('out/MANHWA.APP',C,L)
    for steps in(0,3,10):
        a=Sim('out/MANHWA.APP',C,L); a.run(['OK']+['RIGHT']*part+['OK']*steps); y=min(280*steps,h-320)
        for r in range(320):
            q=y+r; o=bl*512+q//64*per; pal=u('<256H',d,o); row=d[o+512+q%64*w:][:w]
            assert [pal[c] for c in row[2:238]]==a.fb[r*240:r*240+236],(part,steps,r)
print('ok',n)
