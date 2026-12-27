import sys
src=open('/tmp/us/idle.py').read().split("sec(.5)\ndef cl",1)[0]; exec(src)
D='down down down '.split()
def go(): 
    press('ok',.1,1.5)
    for k in D*3: press(k,.1,.5)
    press('7',.1,2.5)
im=[]
go(); im.append(K.img(p)); press('ok',.1,1.5); press('end',.1,2)
# time goes on by 3 h 12 min, with 5000 sleeps, and one bar less
f=sy['minutes']&~1 if 'minutes' in sy else 0
p.mu.mem_write(0x7000a408,struct.pack('<I',5000)); p.t32+=int(11520*32768)
r=p.regs; print('clock',[(hex(a),p.rd(a,2)) for a in(0xa0710018,0xa071001c)])
h=p.rd(0xa071001c,2)&31; o=p.rd
p.rh[0xa071001c]=lambda a:(h+2)&31
go(); im.append(K.img(p)); press('back',.1,2)
p.mu.mem_write(0x7000a408,struct.pack('<I',3)); go(); im.append(K.img(p))
from PIL import Image
o=Image.new('RGB',(720,320))
for i,m in enumerate(im): o.paste(m.crop((0,0,240,320)),(i*240,0))
o.save('/tmp/us/cnt.png'); print(p.bad)
