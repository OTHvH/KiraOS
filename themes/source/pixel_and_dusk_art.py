import math,random
from PIL import Image,ImageDraw,ImageFilter
B=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
def to565(im):
    p=im.load()
    for y in range(im.height):
        for x in range(im.width):
            t=(B[y%4][x%4]+.5)/16-.5; r,g,b=p[x,y]
            r=min(31,max(0,round(r*31/255+t*.9)));g=min(63,max(0,round(g*63/255+t*.9)));b=min(31,max(0,round(b*31/255+t*.9)))
            p[x,y]=(r*255//31,g*255//63,b*255//31)
    return im
def lerp(st,t):
    for (a,ca),(b,cb) in zip(st,st[1:]):
        if t<=b:
            k=(t-a)/(b-a); return tuple(round(ca[i]+(cb[i]-ca[i])*k) for i in range(3))
    return st[-1][1]
S=3
def dusk(seed,stops,horizon,sun,hills,name,stars=0,clear=False):
    random.seed(seed); W,H=240*S,320*S
    im=Image.new('RGB',(W,H)); d=ImageDraw.Draw(im)
    for y in range(H): d.line([(0,y),(W,y)],fill=lerp(stops,min(1,y/(horizon*S))))
    for _ in range(stars):
        x,y=random.randrange(W),random.randrange(int(horizon*S*.62)); r=random.choice([1,1,2])
        if clear and y>26*S and y<118*S and x<200*S: continue
        d.ellipse([x-r,y-r,x+r,y+r],fill=(235,205,225))
    if sun:
        x,y,r,c=sun
        d.ellipse([(x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S],fill=c)
    for base,amp,col,ph in hills:
        pts=[(0,H)]
        for x in range(0,W+1,3):
            u=x/W*math.tau
            yy=base+amp*(.6*math.sin(u*.9+ph)+.28*math.sin(u*2.3+ph*2.1)+.12*math.sin(u*5.1+ph*.7))
            pts.append((x,yy*S))
        d.polygon(pts+[(W,H)],fill=col)
    im=im.resize((240,320),Image.LANCZOS); to565(im).save(f'img/{name}.png')
dusk(4,[(0,(28,16,44)),(.45,(98,36,86)),(.78,(214,78,74)),(1,(255,158,82))],196,(120,150,62,(255,214,138)),
 [(182,16,(150,48,78),.4),(200,14,(94,30,68),2.2),(216,12,(50,20,48),4.0),(240,10,(22,12,28),1.0)],'a-welcome',26)
dusk(9,[(0,(16,12,30)),(.5,(44,24,66)),(.85,(142,50,88)),(1,(238,110,78))],206,(176,176,15,(255,214,138)),
 [(192,13,(116,40,80),1.2),(208,15,(68,26,62),3.0),(228,12,(36,17,42),5.1),(256,8,(18,11,24),.4)],'a-home',90,True)
im=Image.open('img/a-welcome.png').crop((50,78,190,218)).resize((128,128),Image.LANCZOS); im.save('img/a-cover.png')
# --- pixel art, 16 colours
P=dict(k=(9,20,34),n=(15,36,58),m=(24,62,82),t=(38,110,112),g=(94,196,150),l=(196,240,178),y=(255,214,92),p=(255,112,140),w=(250,247,214),d=(140,54,92),b=(30,62,94))
def city(moon,name,cat=False,base=120):
    random.seed(12); im=Image.new('RGB',(120,160),P['k']); d=ImageDraw.Draw(im)
    bands=[(0,'k'),(38,'n'),(78,'m'),(104,'t')]
    for (y,c),nx in zip(bands,[b[0] for b in bands[1:]]+[160]):
        d.rectangle([0,y,119,nx],fill=P[c])
    for (y,c) in bands[1:]:
        for yy in range(y-6,y):
            for x in range(120):
                if (x+yy)%2==0 and yy>=y-3 or (x%4==0 and yy%2==0): im.putpixel((x,yy),P[c])
    for _ in range(44):
        x,y=random.randrange(120),random.randrange(74); c=random.choice('wlg')
        if cat or not(12<y<56 and x<82): im.putpixel((x,y),P[c])
    if moon:
        mx,my,r=moon
        for y in range(-r,r+1):
            for x in range(-r,r+1):
                if x*x+y*y<=r*r+1: im.putpixel((mx+x,my+y),P['l' if (x-r*.35)**2+(y-r*.3)**2>(r*.95)**2 else 'w'])
        for cx,cy,cr in [(-r*.4,-r*.3,r*.2),(r*.25,r*.35,r*.26),(r*.3,-r*.45,r*.12)]:
            d.ellipse([mx+cx-cr,my+cy-cr,mx+cx+cr,my+cy+cr],fill=P['l'])
    x=0
    while x<120:
        w=random.randint(9,17); h=random.randint(16,44)//(3 if cat else 1); d.rectangle([x,base-h,x+w-1,160],fill=P['b']); 
        for yy in range(base-h+3,base,4):
            for xx in range(x+2,x+w-2,3):
                if random.random()<.25 and xx<120: im.putpixel((xx,yy),P['g'])
        x+=w
    x=-4
    while x<120:
        w=random.randint(14,26); h=random.randint(2,26); top=base+8-h; d.rectangle([x,top,x+w-1,160],fill=P['n'])
        d.line([(x,top),(x+w-1,top)],fill=P['t'])
        for yy in range(top+4,158,6):
            for xx in range(x+3,x+w-4,5):
                if random.random()<.42: d.rectangle([xx,yy,xx+1,yy+2],fill=P[random.choice('yyyp')])
        if random.random()<.5: d.line([(x+w//2,top-7),(x+w//2,top)],fill=P['t'])
        x+=w+random.choice([0,0,1])
    if cat:
        L=104
        d.rectangle([0,L,119,160],fill=P['k']); d.rectangle([0,L,119,L+1],fill=P['t'])
        for y in range(L+7,160,7):
            for x in range(-(y%2)*6,120,14):
                if random.random()<.3: d.line([(x,y),(x+6,y)],fill=P['n'])
        spr=["..#.....#...........","..##...##...........","..#######...........","..#######...........","..#y###y#...........","..#######...........","...#####............","...######...........","...########.........","...#########........","...##########.......","...###########......","...###########......","...############...#.","...############...##","...############...##","...############..##.","...###########.###..","..#####.########...."]
        for j,r in enumerate(spr):
            for i,c in enumerate(r):
                if c!='.':
                    q=P['k'] if c=='#' else P['y']
                    d.rectangle([42+i*2,L-38+j*2,43+i*2,L-37+j*2],fill=q)
    im.quantize(16,dither=0).convert('RGB').resize((240,320),0).save(f'img/{name}.png'); 
city((60,72,34),'c-welcome',True,104); city((92,20,9),'c-home',False,112)
# cassette 88x56 at 2x
im=Image.new('RGBA',(88,56),(0,0,0,0)); d=ImageDraw.Draw(im)
d.rounded_rectangle([0,0,87,55],3,fill=P['p']); d.rectangle([2,52,85,53],fill=P['d']); d.rounded_rectangle([6,5,81,41],2,fill=P['w'])
d.rectangle([6,9,81,11],fill=P['g']); d.rectangle([6,13,81,14],fill=P['y'])
d.rounded_rectangle([18,19,69,35],3,fill=P['n']); d.rectangle([36,22,51,32],fill=P['m'])
for cx in (27,60):
    d.ellipse([cx-6,21,cx+6,33],fill=P['w']); d.ellipse([cx-3,24,cx+3,30],fill=P['n'])
    for dx,dy in ((0,-4),(0,4),(-4,0),(4,0)): d.point((cx+dx,27+dy),fill=P['n'])
d.polygon([(18,55),(22,45),(65,45),(69,55)],fill=P['d'])
for x in (28,43,58): d.rectangle([x,49,x+1,50],fill=P['k'])
for x,y in ((3,3),(84,3),(3,50),(84,50)): d.point((x,y),fill=P['d'])
im.resize((176,112),0).save('img/c-tape.png')
