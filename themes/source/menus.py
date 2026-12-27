"""The four drawn menus: backgrounds for every look and mode (art/<look>/MENU-*.png), and the icons and the shape of the
selected tile as white pictures (art/menu/). menu_part.py in the folder above puts them in the look files."""
import json,os,sys
from pathlib import Path
from PIL import Image
import more as m, serious as s, screens as sc
sys.path.insert(0,'..')
import build_looks as B
from menu_places import *
A='../art/'
# file: icon kind, form, and for each mode of the file (own, other) colours that differ from the look's own: ac, on, edge, line
WEIGHT={'DUSK':'fill','TOWN':'pixel','NEON':'bold','SAKURA':'fill','ZELLIGE':'fill'}
OWN={('NEON',0):dict(ac='#35105F',on='#FFFFFF',edge='#FF3DA5',line='#28E0FF'),('NEON',1):dict(ac='#FFFFFF',on='#A01064',edge='#D4127F',line='#7A35D6'),
('SAKURA',0):dict(edge='#F0A0B4'),('SAKURA',1):dict(edge='#FFD3DE'),('ZELLIGE',0):dict(edge='#9E4A2A'),('ZELLIGE',1):dict(edge='#F2B84A'),
('TOWN',0):dict(edge='#C98A2B'),('TOWN',1):dict(edge='#7E2A1A')}
# where the picture stands: stage (y), list (x, y, size), page (x, y, size)
PIC={'DUSK':(-30,(40,-20,1.1),(-40,-56,1)),'TOWN':(-40,(40,-20,1.1),(-40,-90,1)),

'NEON':(-40,(30,-10,1.1),(-44,-40,1)),'SAKURA':(-10,(20,0,1.05),(-80,0,1)),'ZELLIGE':(-10,(30,0,1.1),(-44,0,1))}
def box(x,y,w,h,st,inner=''): return f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;{st}">{inner}</div>'
def rg(h,a): return f'rgba({int(h[1:3],16)},{int(h[3:5],16)},{int(h[5:7],16)},{a})'
def cut(w,h,c,i=0): return ' '.join(f'{x},{y}' for x,y in ((c+i*.4,i),(w-c-i*.4,i),(w-i,c+i*.4),(w-i,h-c-i*.4),(w-c-i*.4,h-i),(c+i*.4,h-i),(i,h-c-i*.4),(i,c+i*.4)))
def poly(w,h,p,c,line=0): return f'<svg width="{w}" height="{h}" style="position:absolute;left:0;top:0;overflow:visible"><polygon points="{p}" '+(f'fill="none" stroke="{c}" stroke-width="{line}"' if line else f'fill="{c}"')+'/></svg>'
def step(w,h,u): return ' '.join(f'{x},{y}' for x,y in ((2*u,0),(w-2*u,0),(w-2*u,u),(w-u,u),(w-u,2*u),(w,2*u),(w,h-2*u),(w-u,h-2*u),(w-u,h-u),(w-2*u,h-u),(w-2*u,h),(2*u,h),(2*u,h-u),(u,h-u),(u,h-2*u),(0,h-2*u),(0,2*u),(u,2*u),(u,u),(2*u,u)))
def form(f,w,h,ac,edge):
    """The selected tile: two layers, the area and its ornament."""
    full=lambda st: box(0,0,w,h,st)
    if f=='NEON': return full(f'background:{ac};border-radius:16px'),full(f'border-radius:16px;border:3px solid {edge}')
    if f=='SAKURA': return full(f'background:{ac};border-radius:38px 8px 38px 8px'),box(4,4,w-8,h-8,f'border:1.5px solid {edge};border-radius:34px 6px 34px 6px')
    if f=='ZELLIGE': return poly(w,h,cut(w,h,20),ac),poly(w,h,cut(w,h,20,5),edge,2)
    if f=='TOWN': return poly(w,h,step(w,h,4),ac),box(8,h-8,w-16,4,f'background:{edge}')
    return full(f'background:{ac};border-radius:26px'),''
def bar(f,*t):
    """The long bar of the list, from the left edge."""
    w,h=BAR; ac,e=t; P=lambda p,c,l=0: poly(w,h,p,c,l)
    if f=='ZELLIGE': return P(f'0,0 {w-26},0 {w},{h/2} {w-26},{h} 0,{h}',ac)+P(f'-3,5 {w-29},5 {w-7},{h/2} {w-29},{h-5} -3,{h-5}',e,2)
    if f=='TOWN': return P(f'0,0 {w-8},0 {w-8},4 {w-4},4 {w-4},8 {w},8 {w},{h-8} {w-4},{h-8} {w-4},{h-4} {w-8},{h-4} {w-8},{h} 0,{h}',ac)+box(0,h-8,w-10,4,f'background:{e}')
    if f=='NEON': return box(-20,0,w+20,h,f'background:{ac};border:3px solid {e};border-radius:16px')
    if f=='SAKURA': return box(-20,0,w+20,h,f'background:{ac};border-radius:0 38px 8px 0')+box(-20,4,w+16,h-8,f'border:1.5px solid {e};border-radius:0 34px 6px 0')
    return box(-20,0,w+20,h,f'background:{ac};border-radius:0 30px 30px 0')
CELL={'DUSK':'border-radius:18px','NEON':'border-radius:12px',
'SAKURA':'border-radius:24px 6px 24px 6px','ZELLIGE':'clip-path:polygon(14px 0,56px 0,70px 14px,70px 72px,56px 86px,14px 86px,0 72px,0 14px)',
'TOWN':'clip-path:polygon(4px 0,66px 0,66px 4px,70px 4px,70px 82px,66px 82px,66px 86px,4px 86px,4px 82px,0 82px,0 4px,4px 4px)'}
def looks():
    """Every look and mode: folder, colours, form."""
    out=[]
    for l in B.LOOKS:
        if l.get('spare'): continue
        f=l['file']; o=B.OTHER[f]
        for i,(d,col) in enumerate(((l['art'],l['colours']),(l['art']+'-'+o[0],o[1]))):
            c=['#'+x for x in col.split()]
            t=dict(bg=c[0],ink=c[1],pa=c[4],ac=c[3],on=c[5],edge=c[3],line=c[3]); t.update(OWN.get((f,i),{})); out.append((f,d,t))
    return out
def backgrounds(f,d,t,tiles=9):
    ys,pl,pp=PIC[f]; bg=t['bg']
    src=f'{A}{d}/PLAIN.png'
    pic=lambda x=0,y=0,z=1: f'<img src="{src}" style="position:absolute;left:{x}px;top:{y}px;width:{240*z}px">'
    veil=box(0,0,240,30,f'background:linear-gradient({rg(bg,.8)} 45%,{rg(bg,0)})')
    x,y,w,h=STAGE
    a=pic(0,ys)+box(0,120,240,200,f'background:linear-gradient({rg(bg,0)},{rg(bg,.96)} 38%,{bg})')+veil+box(x,y,w,h,'',''.join(form(f,w,h,t['ac'],t['edge'])))
    a+=box(LINE[0][0],LINE[0][1]+1,LINE[0][2],3,f'background:{rg(t["ink"],.25)}')
    b=pic(*pl)+box(0,0,240,320,f'background:linear-gradient(90deg,{rg(bg,.97)} 24%,{rg(bg,.7)} 58%,{rg(bg,0)} 88%)')+veil
    c=pic()+box(0,0,240,320,f'background:{rg(bg,.5)}')+veil
    for i in range(tiles): c+=box(*cell(i),70,86,f'background:{rg(t["pa"],.8)};{CELL.get(f,"")}')
    e=''
    for i,p in enumerate(PANELS):
        on=i==3; pt=','.join(f'{q}px {r}px' for q,r in p)
        e+=box(0,0,240,320,f'clip-path:polygon({pt});background:{t["ac"] if on else t["pa"]}',pic(*pp) if not i else '')+poly(240,320,' '.join(f'{q},{r}' for q,r in p),t['line'],4 if on else 2)
    for h_,(X,Y,W) in ((1,LINE[1]),(2,LINE[2]),(3,LINE[3])):
        z=box(X,Y+1,W,2,f'background:{rg(t["ink"],.25)}')
        if h_==1: b+=z
        elif h_==2: c+=z
        else: e+=z
    return [a,b,c,e]
def main():
    os.makedirs(A+'menu',exist_ok=True); os.makedirs('work',exist_ok=True); L=looks(); h=''
    for i,(f,d,t) in enumerate(L):
        for j,x in enumerate(backgrounds(f,d,t)): h+=box(i*240,j*320,240,320,f'overflow:hidden;background:{t["bg"]}',x)
    im=Image.open(s.shot('menus',h,240*len(L),1280)).convert('RGB')
    for i,(f,d,t) in enumerate(L):
        for j,n in enumerate(MENUS): im.crop((i*240,j*320,i*240+240,j*320+320)).save(A+d+f'/MENU-{n[0]}.png')
    kept={}
    for f,d,t in L: kept.setdefault(f,[]).append(t)
    Path(A+'menu/colours.json').write_text(json.dumps({k:[{a:b.lstrip('#') for a,b in t.items()} for t in v] for k,v in kept.items()},indent=1))
    # white on black: the selected tile of the grid
    names=[l['file'] for l in B.LOOKS if not l.get('spare')]; h=box(0,0,3000,400,'background:#000')
    for i,f in enumerate(names):
        for j,x in enumerate(form(f,POP[0],POP[1],'#fff','#fff')): h+=box(i*100,j*110,POP[0],POP[1],'',x)
        for j in (0,1): h+=box(i*220,230+j*70,216,58,'overflow:hidden;background:#000',bar(f,*(('#fff','#000') if not j else ('#000','#fff'))))
    im=Image.open(s.shot('forms',h,220*len(names),400)).convert('L')
    for i,f in enumerate(names):
        for j in (0,1): im.crop((i*100,j*110,i*100+POP[0],j*110+POP[1])).save(A+f'menu/{f}-{"tile" if not j else "ornament"}.png')
    for i,f in enumerate(names):
        for j in (0,1): im.crop((i*220,230+j*70,i*220+216,288+j*70)).save(A+f'menu/{f}-bar{"" if not j else "-ornament"}.png')
    # white on black: the icons
    apps=[n for n,_ in B.ICONS+B.PHONE]; h=box(0,0,60*len(apps),1000,'background:#000'); y=0; at=[]
    for w in ('fill','bold','regular'):
        for z in SIZES:
            for q,n in enumerate(apps):
                g=m.gl(n,z,'#fff') if w=='fill' else s.line(n,z,'#fff',f"700 {round(z*.5)}px/{round(z*.45)}px 'Barlow Condensed'",w)
                h+=box(q*60,y,z,z,m.cen+'overflow:hidden',g)
            at.append((w,z,y)); y+=60
    for q,n in enumerate(apps): h+=box(q*60,y,48,48,m.cen,sc.A[n][3])
    s.CSS+='@font-face{font-family:Outfit;src:url(../fonts/Outfit.ttf);font-weight:100 900}'
    im=Image.open(s.shot('menuicons',sc.g['local']+h,60*len(apps),y+60)).convert('L')
    for w,z,v in at:
        o=Image.new('L',(z*len(apps),z)); [o.paste(im.crop((q*60,v,q*60+z,v+z)),(q*z,0)) for q in range(len(apps))]; o.save(A+f'menu/icons-{w}-{z}.png')
    for z in (24,48):
        o=Image.new('L',(z*len(apps),z))
        for q in range(len(apps)): o.paste(im.crop((q*60,y,q*60+48,y+48)).point(lambda v:255 if v>60 else 0).resize((z,z),Image.NEAREST),(q*z,0))
        o.save(A+f'menu/icons-pixel-{z}.png')
if __name__=='__main__': main()
