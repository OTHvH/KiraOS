import struct,sys,os,glob
from PIL import Image
def unpack(d,n=17760):
    o=bytearray(2048);p=0
    while len(o)<n+2048:
        c=d[p];p+=1
        for b in range(8):
            if len(o)>=n+2048:break
            if c>>b&1:o.append(d[p]);p+=1
            else:
                a,e=d[p],d[p+1];p+=2;f=(a|(e&7)<<8)+1
                for _ in range((e>>3)+3):o.append(o[-f])
    return bytes(o[2048:2048+n])
def pic(d,w,h):
    s=(w+3)//4;return Image.frombytes('L',(w,h),bytes([255,170,85,0][d[y*s+x//4]>>(6-2*(x&3))&3] for y in range(h) for x in range(w)))
def book(f,size,pages):
    d=open(f,'rb').read();n,t=struct.unpack_from('<II',d,32+8*size);r=[]
    for p in pages:
        if p<n:
            b,_=struct.unpack_from('<II',d,t*512+8*p);r.append(pic(unpack(d[b*512:b*512+20000]),240,296))
    return r
if __name__=='__main__':
    B=os.path.expanduser('~/w/home/For the card/APPS/BOOKS/')
    ps=[]
    for a in sys.argv[2:]:
        n,s,l=a.split(':');ps+=book(glob.glob(B+n+'*')[0],int(s),[int(x) for x in l.split(',')])
    W=6;im=Image.new('RGB',(W*250,(len(ps)+W-1)//W*306),(90,90,200))
    for i,p in enumerate(ps):im.paste(p,(i%W*250+5,i//W*306+5))
    im.save(sys.argv[1])
