import sys
from PIL import Image
r=[]
for f in sys.argv[2:]:
    f,_,s=f.partition(':'); a=Image.open('/tmp/b/%s.png'%f)
    for j in eval('['+s+']'): r.append(a.crop((j%5*380,j//5*324,j%5*380+376,j//5*324+320)) if j>=0 else None)
c=5; o=Image.new('RGB',(c*380,(len(r)+c-1)//c*324))
for i,m in enumerate(r): o.paste(m,(i%c*380,i//c*324))
o.save(sys.argv[1])
