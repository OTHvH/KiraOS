"""Draws more looks (HTML + Chrome): a welcome picture and two pictures of each icon, normal and chosen."""
import math,random,re,subprocess,os,sys
from PIL import Image
import screens as s
ic,ib=s.ic,s.ib
PXI=lambda n,z,c: s.snake(c) if n=='SNAKE' else s.bricks_(z,c) if n=='BRICKS' else s.SM.replace(s.TQ,c) if n=='PIP' else s.MG.replace(s.w,c) if n=='MANGA' else s.num("font-family:'Jersey 10'",c) if n=='2048' else ic({'MINES':'bomb','CALC':'calculator','NOTES':'note','READER':'book-open','TIMER':'alarm-clock','CALENDAR':'calendar','CONVERT':'arrows-horizontal','PAINT':'brush','PHOTOS':'image','SETTINGS':'settings-cog','BOOKS':'book-open','VOICE':'mic'}.get(n,'circle'),z,c,True)
N={'SNAKE':'SNAKE','BRICKS':'wall','2048':'2048','MINES':'bomb','PIP':'PIP','CALC':'calculator','NOTES':'note','READER':'book-open-text','TIMER':'timer','CALENDAR':'calendar-dots','CONVERT':'arrows-left-right','PAINT':'paint-brush','PHOTOS':'image-square','SETTINGS':'gear','BOOKS':'book-open','MANGA':'MANGA','VOICE':'microphone'}
# the phone's own apps
N.update({'CALLS':'phone','CONTACTS':'address-book','MESSAGES':'chat-text','CAMERA':'camera','GALLERY':'images','VIDEO':'film-strip','MUSIC':'music-notes','RADIO':'radio','CLOCK':'clock','FILES':'folder','RECORDER':'waveform','QRCODE':'qr-code','BROWSER':'globe','EMAIL':'envelope-simple','STORE':'handbag-simple','NEWS':'newspaper','WEATHER':'cloud-sun','PHONESET':'sliders-horizontal','MYAPPS':'squares-four','GAMES':'game-controller','MANHWA':'scroll','GOOGLE':'google-logo','WHATSAPP':'whatsapp-logo','IPHONE':'device-mobile','YOUTUBE':'youtube-logo','PIN':'lock-key','GMAIL':'envelope','INSTAGRM':'instagram-logo'})
ORDER=list(N)
def gl(n,z,c,bold=False,ff='Outfit'):
    if n=='SNAKE': return f'<svg width="{z}" height="{z}" viewBox="3 3 24 24" fill="none" style="display:block"><path d="M22 8H11a3.500 3.500 0 0 0 0 7h8a3.500 3.500 0 0 1 0 7H7" stroke="{c}" stroke-width="{3 if bold else 4.5}" stroke-linecap="round" stroke-linejoin="round"/></svg>'
    if n=='2048': return f'<div style="font:700 {z*.58:.0f}px/{z*.52:.0f}px {ff};color:{c};text-align:center">20<br>48</div>'
    if n=='PIP': return f'<svg width="{z}" height="{z}" viewBox="0 0 36 38" style="display:block"><path fill="{c}" fill-rule="evenodd" d="M18 9c0-6 4-8 11-7-1 6-5 7-10 7.200a14 14 0 1 1-2 0zM13 17a4 4 0 1 0 .01 0zM23 17a4 4 0 1 0 .01 0z"/></svg>'
    if n=='MANGA': return f'<svg width="{z}" height="{z}" viewBox="0 0 34 34" style="display:block"><path fill="{c}" fill-rule="evenodd" d="M5 1h24a2 2 0 0 1 2 2v28a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V3a2 2 0 0 1 2-2zM6 4v11h9V4zM18 4v11h10V4zM6 18v12h9l13-8v-4zM28 26l-7 4h7z"/><ellipse cx="23" cy="8.500" rx="3.500" ry="2.500" fill="{c}"/></svg>'
    return (ib if bold else ic)(N[n],z,c)
cen='display:flex;align-items:center;justify-content:center;'
H8=['#F2577A','#FF9A3D','#E0A100','#3BA850','#1FA7D8','#7B6BE8']
def hue(n,pal): return pal[[0,1,2,3,4,1,2,3,5,0,4,0,2,5,4,5,3, 3,4,3,0,2,5,0,4,1,2,1,5,4,2,1,5,4,5,1, 0,4, 1,2,5, 0,3, 1,4][ORDER.index(n)]%len(pal)]
def cell(back,inner): return f'<div style="position:relative;width:64px;height:64px;overflow:hidden;background:{back};{cen}">{inner}</div>'
def T(y,t,st): return f'<div style="position:absolute;left:0;top:{y}px;width:240px;text-align:center;{st}">{t}</div>'
def svg(b): return f'<svg width="240" height="320" viewBox="0 0 240 320" style="position:absolute;left:0;top:0">{b}</svg>'
# 3 ---- Neon
NE=['#FF3DA5','#28E0FF','#B57BFF','#FFD23D','#3DFFB0']
def neon(n,on):
    c=hue(n,NE); g_=f'filter:drop-shadow(0 0 3px {c})'
    if on: return cell('#0B0620',f'<div style="width:50px;height:50px;border-radius:13px;border:2.500px solid #FF3DA5;box-sizing:border-box;box-shadow:0 0 3px #FF3DA5a0,inset 0 0 6px #FF3DA5a0;{cen}">{gl(n,36,"#FFFFFF",True,"Rajdhani")}</div>')
    return cell('#0B0620',f'<div style="{g_}">{gl(n,38 if n=="NOTES" else 42,c,True,"Rajdhani")}</div>')
gr=''.join(f'<path d="M{120+x*8} 196L{120+x*64} 320"/>' for x in range(-14,15))+''.join(f'<path d="M0 {196+124*(i/9)**2:.1f}h240"/>' for i in range(10))
sun=''.join(f'<rect x="40" y="{y}" width="160" height="{h}" fill="#1A0B3B"/>' for y,h in ((128,2),(141,3),(154,4),(167,5),(181,7)))
random.seed(8); st=''.join(f'<circle cx="{random.randrange(240)}" cy="{random.randrange(110)}" r="{random.choice([.6,.8,1.200])}" fill="#fff"/>' for _ in range(44))
W_n=svg(f'<defs><linearGradient id="a" x1="0" x2="0" y1="0" y2="1"><stop stop-color="#0B0620"/><stop offset=".62" stop-color="#3A1168"/></linearGradient><linearGradient id="b" x1="0" x2="0" y1="0" y2="1"><stop stop-color="#FFE14D"/><stop offset=".55" stop-color="#FF6A6A"/><stop offset="1" stop-color="#FF2E9A"/></linearGradient></defs><clipPath id="sc"><circle cx="120" cy="130" r="67"/></clipPath><rect width="240" height="320" fill="url(#a)"/>{st}<circle cx="120" cy="130" r="66" fill="url(#b)"/><g clip-path="url(#sc)">{sun}</g><path d="M0 196v-34l18 8 20-24 24 26 30-12 22 16 26-20 24 14 22-28 28 22 26-12v44z" fill="#2A0F55"/><path d="M0 196v-22l26-20 22 16 20-26 34 34 14-9 20 27 16-12 18-22 24 20 20-18 26 24v8z" fill="#12062E" stroke="#28E0FF" stroke-width="1.500"/><rect y="196" width="240" height="124" fill="#0B0620"/><g stroke="#FF3DA5" stroke-width="1.200" opacity=".6">{gr}</g><g fill="#FF7A8A" opacity=".55"><rect x="78" y="199" width="84" height="2"/><rect x="88" y="204" width="64" height="2"/><rect x="98" y="210" width="44" height="2"/></g><rect y="216" width="240" height="70" fill="#0B0620" opacity=".72"/><path d="M0 196h240" stroke="#fff" stroke-width="1.500"/>')+T(222,'WELCOME BACK','font:700 17px/20px Rajdhani;letter-spacing:4px;color:#8DF0FF')+T(238,'Kira','font:42px/46px Audiowide;color:#fff;text-shadow:0 0 5px #FF3DA5,0 0 12px #FF3DA5')+T(292,'Press OK','font:700 17px/22px Rajdhani;letter-spacing:1px;color:#fff;text-shadow:0 0 4px #0B0620,0 0 4px #0B0620,0 0 4px #0B0620')
# 5 ---- Sakura
def petal(cx,cy,r,c,rot=0,mid=None):
    o=''.join(f'<path transform="translate({cx} {cy}) rotate({rot+i*72}) scale({r/10})" d="M0 0C-6-3-6-9-2-10L0-8.500 2-10C6-9 6-3 0 0z" fill="{c}"/>' for i in range(5))
    return o+(f'<circle cx="{cx}" cy="{cy}" r="{r*.16}" fill="{mid}"/>' if mid else '')
SK=['#D9486E','#33508C','#D9486E','#33508C']
def sakura(n,on):
    c='#C2305A' if ORDER.index(n)%2==0 else '#33508C'
    if on: return cell('#FFF3F4',f'<svg width="64" height="64" viewBox="0 0 64 64" style="position:absolute;left:0;top:0">{petal(32,33,31,"#C93A65")}<circle cx="32" cy="33" r="17" fill="#C93A65"/></svg><div style="position:relative;top:2px">{gl(n,30,"#FFFFFF",ff="Philosopher")}</div>')
    return cell('#FFF3F4',f'<div style="width:51px;height:51px;border-radius:50%;background:#FBD0DA;{cen}">{gl(n,32,c,ff="Philosopher")}</div>')
wv=''
for r in range(6):
    for q in range(-1,9):
        x=q*32+(16 if r%2 else 0); y=250+r*13
        wv+=''.join(f'<circle cx="{x}" cy="{y+16}" r="{z}" fill="{f}"/>' for z,f in ((17,'#FFF3F4'),(15,'#33508C'),(11,'#FFF3F4'),(9.5,'#33508C'),(5.5,'#FFF3F4'),(4,'#33508C')))
random.seed(6)
fl=''.join(petal(x,y,r,c,a,'#F6C445') for x,y,r,c,a in ((34,28,17,'#F48CA6',10),(66,20,14,'#FBB6C6',40),(14,58,13,'#FBB6C6',0),(98,34,12,'#F48CA6',20),(56,52,11,'#F48CA6',55),(126,18,9,'#FBB6C6',5)))
fall=''.join(f'<ellipse cx="{x}" cy="{y}" rx="4" ry="2.200" fill="#F48CA6" transform="rotate({a} {x} {y})"/>' for x,y,a in ((150,58,30),(188,40,-20),(206,96,50),(28,120,15),(92,86,-40),(218,150,10),(16,168,-30)))
W_s=svg(f'<rect width="240" height="320" fill="#FDE3E4"/><circle cx="164" cy="96" r="54" fill="#F9C9CC"/><circle cx="164" cy="96" r="46" fill="#E5474B"/><g fill="#FFF3F4"><rect x="126" y="112" width="92" height="7" rx="3.500"/><rect x="178" y="123" width="54" height="6" rx="3"/><rect x="0" y="176" width="46" height="7" rx="3.500"/><rect x="14" y="187" width="42" height="6" rx="3"/></g><path d="M0 262L84 146q10-10 20-2l14-6q8-2 12 6L240 252v68H0z" fill="#33508C"/><path d="M84 146q10-10 20-2l14-6q8-2 12 6l26 26-14-4-8 9-14-9-10 11-12-10-14 9-10-7-12 4z" fill="#fff"/>{wv}<path d="M-4 8C30 34 70 26 140 14M30 24C44 40 50 46 60 54M12 18L14 60" stroke="#5B3A3A" stroke-width="4" stroke-linecap="round" fill="none"/>{fl}{fall}')+T(186,'Welcome back','font:18px/22px Philosopher;color:#fff')+T(202,'Kira','font:50px/50px Philosopher;color:#fff')+'<div style="position:absolute;left:72px;top:288px;width:96px;height:24px;border-radius:12px;background:#FFF3F4;text-align:center;font:16px/24px Philosopher;color:#B02A50">Press OK</div>'
# 6 ---- Zellige
ZE=['#167F73','#2B63C0','#B4761A','#B8432F']
def star(cx,cy,r,f,extra=''): return f'<g transform="translate({cx} {cy})"><path fill="{f}" {extra} d="'+''.join(f'{"M" if i==0 else "L"}{(r if i%2==0 else r*.765)*math.sin(i*math.pi/8):.2f} {-(r if i%2==0 else r*.765)*math.cos(i*math.pi/8):.2f}' for i in range(16))+'z"/></g>'
def zell(n,on):
    i=ORDER.index(n)%9; c=ZE[(i%3+i//3*2)%4]
    a=star(32,32,31,'#F7E7C1')+star(32,32,28,'#E2A32B') if on else star(32,32,28,c)+star(32,32,24.5,'none','stroke="#F7E7C1" stroke-width="1.200"')
    return cell('#0C2F33',f'<svg width="64" height="64" viewBox="0 0 64 64" style="position:absolute;left:0;top:0">{a}</svg><div style="position:relative">{gl(n,30,"#0C2F33" if on else "#FFF6DF",ff="Reem Kufi")}</div>')
tl=''
for r in range(-1,9):
    for q in range(-1,7):
        x,y=q*40,r*40; tl+=star(x,y,20,'#1E9A8A' if (q+r)%2 else '#2F6FCF')+star(x,y,12,'#F7E7C1')+star(x,y,8,'#C9503A' if (q+r)%2 else '#E2A32B')
        x+=20;y+=20; tl+=f'<path d="M{x} {y-9}L{x+9} {y}L{x} {y+9}L{x-9} {y}z" fill="#E2A32B"/>'
arch='M44 320V170C22 128 40 62 120 26C200 62 218 128 196 170V320z'
random.seed(4); zs=''.join(f'<circle cx="{random.randrange(60,180)}" cy="{random.randrange(60,150)}" r="1" fill="#FFF6DF"/>' for _ in range(22))
W_z=svg(f'<defs><linearGradient id="n" x1="0" x2="0" y1="0" y2="1"><stop stop-color="#14264F"/><stop offset=".5" stop-color="#6A3E74"/><stop offset=".72" stop-color="#E98A4A"/></linearGradient><clipPath id="c"><path d="{arch}"/></clipPath></defs><rect width="240" height="320" fill="#F7E7C1"/>{tl}<path d="{arch}" fill="none" stroke="#F7E7C1" stroke-width="18"/><path d="{arch}" fill="url(#n)" stroke="#E2A32B" stroke-width="5"/><g clip-path="url(#c)">{zs}<path d="M30 206c24-12 50-16 80-12s70-8 100 4v40H30z" fill="#7A3F5E"/><path d="M30 212h26v-22h4v-4h4v4h4v-4h4v4h4v22h14v-12h30v12h34v-30h4v-4h4v4h4v-4h4v4h4v30h40v110H30z" fill="#0C2F33"/><g stroke="#0C2F33" stroke-width="2.500" fill="none" stroke-linecap="round"><path d="M102 212c0-14 1-22 3-30M105 182c-6-6-12-4-15 1M105 182c-3-8-9-9-13-8M105 182c6-6 12-4 15 1M105 182c3-8 9-9 13-8M105 182c-5 0-9 5-9 9M105 182c5 0 9 5 9 9"/></g><g fill="#FFD98A"><rect x="62" y="198" width="4" height="6"/><rect x="104" y="205" width="3" height="5"/><rect x="164" y="190" width="4" height="6"/></g><path d="M120 20v44" stroke="#E2A32B" stroke-width="1.500"/><path d="M112 64h16l6 12-8 24h-12l-8-24z" fill="#E2A32B"/><path d="M114 77h12l-3 17h-6z" fill="#FFF0B8"/><path d="M117 100h6l-3 7z" fill="#E2A32B"/><circle cx="120" cy="84" r="34" fill="#FFD98A" opacity=".12"/><circle cx="120" cy="84" r="22" fill="#FFD98A" opacity=".2"/></g>')+T(218,'Welcome back','font:500 18px/22px Reem Kufi;color:#F7E7C1')+T(236,'Kira','font:700 48px/48px Reem Kufi;color:#FFF6DF')+T(290,'Press OK','font:600 16px/22px Reem Kufi;color:#F2B84A')

L={'neon':(W_n,neon),'sakura':(W_s,sakura),'zellige':(W_z,zell)}
if __name__=='__main__':
    ff=''.join(f'@font-face{{font-family:"{n}";src:url(../fonts/{f}.ttf);font-weight:{w}}}' for n,f,w in (('Nunito','Nunito','200 1000'),('Bangers','Bangers-Regular','400'),('Audiowide','Audiowide-Regular','400'),('Rajdhani','Rajdhani-Bold','700'),('Press Start 2P','PressStart2P-Regular','400'),('Philosopher','Philosopher-Bold','400 700'),('Reem Kufi','ReemKufi','400 700'),('Silkscreen','Silkscreen-Regular','400'),('Barlow Condensed','BarlowCondensed-Bold','700'),('Reggae One','ReggaeOne-Regular','400'),('Grenze Gotisch','GrenzeGotisch','100 900')))
    h=''
    for i,(k,(w,f)) in enumerate(L.items()):
        h+=f'<div style="position:absolute;left:{i*240}px;top:0;width:240px;height:320px;overflow:hidden">{w}</div>'
        for q,n in enumerate(ORDER):
            for o in (0,1): h+=f'<div style="position:absolute;left:{q*64}px;top:{320+i*128+o*64}px">{f(n,o)}</div>'
    from shot import shot
    png=shot('more',f'<!doctype html><meta charset=utf-8>{s.g["local"]}<style>{ff}</style>{h}',max(1680,64*len(ORDER)),1216)
    im=Image.open(png).convert('RGB'); A='../art/'
    for i,k in enumerate(L):
        os.makedirs(A+k,exist_ok=True); im.crop((i*240,0,i*240+240,320)).save(A+k+'/WELCOME.png'); Image.open('work/more-plain.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(A+k+'/PLAIN.png'); Image.open('work/more-lock.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(A+k+'/LOCK.png')
        for q,n in enumerate(ORDER):
            for o,e in ((0,''),(1,'-chosen')): im.crop((q*64,320+i*128+o*64,q*64+64,384+i*128+o*64)).save(A+k+f'/{n}{e}.png')
