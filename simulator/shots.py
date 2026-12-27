import sys
from PIL import Image,ImageDraw
R=[int(x) for x in sys.argv[2].split('-')]; o=[]
for n in range(R[0],R[1]+1):
    try: im=Image.open('all/%d.png'%n)
    except OSError: continue
    c=min(n+3,5)
    def cell(i): return im.crop((i%c*380,i//c*324,i%c*380+240,i//c*324+320))
    r=Image.new('RGB',(484,340)); r.paste(cell(n+1),(0,18)); r.paste(cell(n+2),(242,18)); ImageDraw.Draw(r).text((2,2),str(n),fill='yellow'); o.append(r)
C=5; s=Image.new('RGB',(C*490,(len(o)+C-1)//C*345),(90,90,90))
for i,r in enumerate(o): s.paste(r,(i%C*490,i//C*345))
s.resize((s.width*7//10,s.height*7//10)).save(sys.argv[1])
