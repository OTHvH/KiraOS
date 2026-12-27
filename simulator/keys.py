# load a snapshot, press keys at moments, save pictures: keys.py snap out "t:key[,hold]" ... 
from boot import *
from PIL import Image
KN=dict(ls=46,rs=44,up=8,down=4,left=2,right=6,ok=0,menu=22,back=33,call=11,end=80,vup=48,vdn=50,side=52,star=19,hash=41)
for i,b in enumerate((30,13,24,35,15,26,37,17,28,39)): KN[str(i)]=b
def sdattach(p):
    if not os.environ.get('SDC'): return
    import sd; S=sd.SD(p,os.environ['SDC'],total=2200000,frag=False); S.st='tran'; return S
def img(p):
    im=Image.new('RGB',(240+136,320),'grey')
    for k,(W,H,x) in enumerate(((240,320,0),(128,160,244))):
        v=np.frombuffer(bytes(p.scr[k]),np.uint16).reshape(H,W).astype(np.uint16)
        im.paste(Image.fromarray(np.stack([(v>>11)<<3,(v>>5&63)<<2,(v&31)<<3],-1).astype(np.uint8)),(x,0))
    return im
if __name__=='__main__':
    p=Phone(); fatal_hooks(p); p.dsp(); p.load(sys.argv[1]); SDA=sdattach(p); p.down.clear(); t0=p.us; ims=[]
    ev=[(.3,KN['side'],True),(.45,KN['side'],False)]; t=1.5
    for a in sys.argv[3:]:
        if a.startswith('w'): t+=float(a[1:]); ev.append((t,'shot')); continue
        k,_,h=a.partition(','); h=float(h or .15); ev+=[(t,KN[k],True),(t+h,KN[k],False)]; t+=h+2.2; ev.append((t,'shot'))
    i=0
    def cb(p):
        global i
        while i<len(ev) and (p.us-t0)/1e6>=ev[i][0]:
            e=ev[i]; i+=1
            if e[1]=='shot': ims.append(img(p))
            else: p.key(e[1],e[2])
        if i>=len(ev): raise StopIteration
    try: p.run(80,cb=cb); print('TIME OUT',p.us-t0,p.state()[:60],p.cur,p.ticks,[(hex(a),n) for a,n in p.rlog.most_common(3)])
    except StopIteration: pass
    except UcError as e: print(e,p.state())
    print(p.bad,p.nirq,p.nd,len(ims),p.ng,p.lay); p.save(sys.argv[2]+'.snap')
    if SDA: print(SDA.log)
    n=len(ims); c=min(n,5) or 1; o=Image.new('RGB',(c*380,(n+c-1)//c*324))
    for j,m in enumerate(ims): o.paste(m,(j%c*380,j//c*324))
    o.save(sys.argv[2])
