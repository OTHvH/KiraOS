import re,json,os,sys
PX='../svg/pixel/'; PH='../svg/fill/'
def ic(n,s,c='currentColor',px=False):
    t=open((PX+n+'.svg') if px else (PH+n+'-fill.svg')).read()
    vb=re.search(r'viewBox="([^"]+)"',t).group(1); inner=re.sub(r'^.*?<svg[^>]*>|</svg>.*$','',t,flags=re.S)
    inner=re.sub(r'fill="(?!none)[^"]*"','',inner)
    return f'<svg width="{s}" height="{s}" viewBox="{vb}" fill="{c}" aria-hidden="true" style="display:block;flex:none"{" shape-rendering=%scrispEdges%s"%(chr(34),chr(34)) if px else ""}>{inner}</svg>'
IMG={}
def at(x,y,html,st='',w=None,h=None):
    return f'<div style="position:absolute;left:{x}px;top:{y}px;'+(f'width:{w}px;' if w else '')+(f'height:{h}px;' if h else '')+st+f'">{html}</div>'
def bg(n): return f'<img src="@@{n}@@" alt="" style="position:absolute;left:0;top:0;width:240px;height:320px;image-rendering:pixelated">'
def sig(c,off=None):
    return f'<svg width="14" height="10" viewBox="0 0 14 10" fill="{c}" aria-hidden="true" style="display:block"><rect x="0" y="7" width="2" height="3"/><rect x="4" y="5" width="2" height="5"/><rect x="8" y="2" width="2" height="8"/><rect x="12" y="0" width="2" height="10"/></svg>'
def bat(c): return f'<svg width="18" height="10" viewBox="0 0 18 10" aria-hidden="true" style="display:block"><path fill="none" stroke="{c}" d="M.5.5h15v9H.5z"/><rect x="2" y="2" width="9" height="6" fill="{c}"/><rect x="16" y="3" width="2" height="4" fill="{c}"/></svg>'
def status(c,mid='',font=''):
    return at(0,0,f'{sig(c)}<span>{mid}</span>{bat(c)}',f'box-sizing:border-box;padding:0 10px;display:flex;align-items:center;justify-content:space-between;color:{c};{font}',240,22)
def link(href,txt,st): return f'<a href="{href}.dc.html" style="text-decoration:none;{st}">{txt}</a>'
def soft(l,m,r,c,back,font,mc=None):
    a=lambda x,al,col:(link(x[0],x[1],f'color:{col}') if isinstance(x,tuple) else f'<span>{x}</span>')
    cell=lambda x,al,col:f'<div style="flex:1 1 0;text-align:{al};color:{col}">{a(x,al,col)}</div>'
    return at(0,292,cell(l,'left',c)+cell(m,'center',mc or c)+cell(r,'right',c),f'box-sizing:border-box;padding:0 12px;display:flex;align-items:center;{back};{font}',240,28)
S={}
# ---------- A Dusk
FA="font-family:Outfit,system-ui,sans-serif"; W='#FFF3EA'; M='#D9B9C6'; O='#FF8A3D'; K='#120B18'
sfA='font-size:14px;font-weight:500'
S['Main']=('Dusk: welcome',FA,K,bg('a-welcome')+status(W)+at(0,218,'Welcome back','text-align:center;font-size:19px;line-height:24px;font-weight:400;color:#FFD9B8',240)
 +at(0,238,'Kira',f'text-align:center;font-size:46px;line-height:50px;font-weight:600;color:{W}',240)+soft('','<span></span>','',W,'',sfA)+at(60,293,link('Dusk-home','Press OK',f'color:{O}'),'text-align:center;font-size:14px;line-height:22px;font-weight:600',120))
fav=[('phone','Calls'),('chat-circle','Messages'),('camera','Camera'),('music-notes','Music')]
row=''.join(f'<div style="width:42px;height:42px;border-radius:21px;display:flex;align-items:center;justify-content:center;background:{O if i==3 else "#3A2440"};color:{K if i==3 else W}">{ic(n,24)}</div>' for i,(n,_) in enumerate(fav))
S['Dusk-home']=('Dusk: home',FA,K,bg('a-home')+status(W)+at(14,28,'19:50',f'font-size:66px;line-height:66px;font-weight:300;letter-spacing:-2px;color:{W}')
 +at(17,94,'Friday 25 December',f'font-size:16px;line-height:20px;font-weight:400;color:#F2C9CF')
 +at(0,216,'Music',f'text-align:right;padding-right:12px;box-sizing:border-box;font-size:15px;line-height:18px;font-weight:600;color:{O}',240)
 +at(12,240,row,'display:flex;justify-content:space-between',216)+soft(('Dusk-menu','Menu'),('Dusk-player','Open'),'Contacts',W,'',sfA,O))
apps=[('phone','Calls'),('chat-circle','Messages'),('address-book','Contacts'),('camera','Camera'),('video-camera','Video'),('image-square','Photos'),('music-notes','Music'),('radio','Radio'),('game-controller','Games'),('folder','Files'),('clock','Clock'),('gear','Settings')]
keys='123456789*0#'
hue=['#7A2F58','#7A2F58','#7A2F58','#5B3A78','#5B3A78','#5B3A78','#9A3F4C','#9A3F4C','#9A3F4C','#3F3A66','#3F3A66','#3F3A66']
def cellA(i):
    n,l=apps[i]; on=i==6
    return f'<div style="position:relative;height:56px;display:flex;align-items:center;justify-content:center"><div style="width:{52 if on else 44}px;height:{52 if on else 44}px;border-radius:26px;display:flex;align-items:center;justify-content:center;background:{O if on else hue[i]};color:{K if on else W}">{ic(n,30 if on else 25)}</div></div>'
S['Dusk-menu']=('Dusk: menu',FA,K,status(W,'19:50','font-size:13px;font-weight:500')+at(14,24,'Music',f'font-size:26px;line-height:32px;font-weight:600;color:{W}')
 +at(150,33,'Key 7',f'text-align:right;font-size:14px;line-height:18px;color:{M}',76)
 +at(6,62,''.join(map(cellA,range(12))),'display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:0',228)+soft(('Dusk-home','Back'),('Dusk-player','Open'),'Options',W,'',sfA,O))
import math
def ring(cx,cy,r,f):
    a=f*math.tau; x=cx+r*math.sin(a); y=cy-r*math.cos(a)
    return f'<svg width="152" height="152" viewBox="0 0 152 152" fill="none" aria-hidden="true" style="position:absolute;left:44px;top:26px"><circle cx="{cx}" cy="{cy}" r="{r}" stroke="#3A2440" stroke-width="5"/><path d="M{cx} {cy-r}A{r} {r} 0 {1 if f>.5 else 0} 1 {x:.1f} {y:.1f}" stroke="{O}" stroke-width="5" stroke-linecap="round"/><circle cx="{x:.1f}" cy="{y:.1f}" r="6" fill="{W}"/></svg>'
def ctl(px,col,mid): 
    f=lambda n:ic(n,24,col,px)
    return f'{f("skip-back" if not px else "prev")}{mid}{f("skip-forward" if not px else "next")}'
S['Dusk-player']=('Dusk: music player',FA,K,status(W,'19:50','font-size:13px;font-weight:500')+ring(76,76,69,.62)
 +f'<img src="@@a-cover@@" alt="Album cover: a setting sun" style="position:absolute;left:58px;top:40px;width:124px;height:124px;border-radius:62px">'
 +at(0,182,'Evening Drive',f'text-align:center;font-size:23px;line-height:28px;font-weight:600;color:{W}',240)+at(0,210,'Your artist',f'text-align:center;font-size:15px;line-height:19px;color:{M}',240)
 +at(14,248,'2:14',f'font-size:14px;line-height:18px;color:{M}')+at(166,248,'3:36',f'text-align:right;font-size:14px;line-height:18px;color:{M}',60)
 +at(62,237,f'{ic("skip-back",22,W)}<div style="width:40px;height:40px;border-radius:20px;background:{O};color:{K};display:flex;align-items:center;justify-content:center">{ic("pause",22)}</div>{ic("skip-forward",22,W)}','display:flex;align-items:center;justify-content:space-between',116)
 +soft(('Dusk-menu','Back'),'Pause','Playlist',W,'',sfA,O))
# Dusk with the phone's real apps
def ib(n,s,c):
    t=open(PH.replace('/fill/','/bold/')+n+'-bold.svg').read(); inner=re.sub(r'^.*?<svg[^>]*>|</svg>.*$','',t,flags=re.S); inner=re.sub(r'fill="(?!none)[^"]*"','',inner)
    return f'<svg width="{s}" height="{s}" viewBox="0 0 256 256" fill="{c}" aria-hidden="true" style="display:block;flex:none">{inner}</svg>'
def st3(mid=''): 
    return at(0,0,f'<div style="display:flex;gap:7px">{sig(W)}{sig("#A98FA6")}</div><span>{mid}</span>{bat(W)}',f'box-sizing:border-box;padding:0 10px 0 10px;display:flex;align-items:center;justify-content:space-between;color:{W};font-size:13px;font-weight:500',240,22)
SNAKE='<svg width="30" height="30" viewBox="0 0 30 30" fill="none" aria-hidden="true" style="display:block"><path d="M22 8H11a3.500 3.500 0 0 0 0 7h8a3.500 3.500 0 0 1 0 7H7" stroke="#120B18" stroke-width="4.500" stroke-linecap="round" stroke-linejoin="round"/><circle cx="22" cy="8" r="1.200" fill="#FFF3EA"/></svg>'
GR='#5CC98A';BL='#6C8CF0';CR='#FFF0DC';TE='#5FC3CF';AM='#FFC45E';PK='#F0609A';VI='#A585F0'
P1=[('phone','Calls',GR,1),('address-book','Contacts',BL,0),('handbag-simple','Store',CR,0),('SNAKE','Snake',CR,0),('camera','Camera',TE,0),('image-square','Gallery',AM,0),('play','Video',PK,1),('chat-text','Messages',GR,1),('globe','Browser',CR,1)]
P2=[('at','Email',GR,1),('clock','Clock',CR,1),('music-notes','Music',PK,1),('radio','Radio',TE,0),('gear','Settings',BL,1),('folder','Files',AM,0),('calendar-blank','Calendar',CR,0),('note','Notes',AM,0),('calculator','Calculator',TE,0)]
P3=[('microphone','Recorder',TE,1),('arrows-left-right','Unit Conv.',TE,0),('qr-code','QR code',CR,0),('newspaper','News',VI,0),('cloud-sun','Weather',BL,1),('squares-four','My apps','#FF8A3D',0)]
BOLD={'globe','at','arrows-left-right','qr-code'}
def page(items,on,pg,nxt,sel):
    cs=''
    for i,(n,l,c,rd) in enumerate(items):
        g_=SNAKE if n=='SNAKE' else (ib(n,28,K) if n in BOLD else ic(n,29,K))
        cs+=f'<div style="height:74px;display:flex;align-items:center;justify-content:center"><div style="box-sizing:border-box;width:64px;height:64px;border-radius:20px;border:3px solid {O if i==on else "transparent"};display:flex;align-items:center;justify-content:center"><div style="width:48px;height:48px;border-radius:{24 if rd else 13}px;background:{c};display:flex;align-items:center;justify-content:center">{g_}</div></div></div>'
    dots=''.join(f'<span style="display:block;width:{7 if i==pg else 5}px;height:{7 if i==pg else 5}px;border-radius:4px;background:{W if i==pg else "#8A6C86"}"></span>' for i in range(3))
    return st3('19:50')+at(0,24,items[on][1],f'text-align:center;font-size:25px;line-height:32px;font-weight:600;color:{W}',240)+at(8,62,cs,'display:grid;grid-template-columns:repeat(3,minmax(0,1fr))',210)+at(222,150,f'<a href="{nxt}.dc.html" aria-label="Next page" style="display:flex;flex-direction:column;align-items:center;gap:5px;width:14px;padding:12px 0">{dots}</a>')+soft('',sel,'',W,'',sfA,O)
S['Dusk-menu']=('Dusk: menu page 1',FA,K,page(P1,4,0,'Dusk-menu-2','Select'))
S['Dusk-menu-2']=('Dusk: menu page 2',FA,K,page(P2,2,1,'Dusk-menu-3',('Dusk-player','Select')))
S['Dusk-menu-3']=('Dusk: menu page 3',FA,K,page(P3,5,2,'Dusk-menu','Select'))
fav=['phone','chat-text','music-notes','radio']
row=''.join(f'<div style="width:44px;height:44px;border-radius:22px;display:flex;align-items:center;justify-content:center;background:{c};color:{K}">{ic(n,26)}</div>' for n,c in zip(fav,(GR,GR,PK,TE)))
FD='<svg width="18" height="18" viewBox="0 0 18 18" fill="#FF8A3D" role="img" aria-label="Menu" style="display:inline-block;vertical-align:middle"><circle cx="4" cy="4" r="3"/><circle cx="14" cy="4" r="3"/><circle cx="4" cy="14" r="3"/><circle cx="14" cy="14" r="3"/></svg>'
S['Dusk-home']=('Dusk: home',FA,K,bg('a-home')+st3()+at(14,28,'19:50',f'font-size:66px;line-height:66px;font-weight:300;letter-spacing:-2px;color:{W}')
 +at(17,94,'Friday 25 December','font-size:16px;line-height:20px;font-weight:400;color:#F2C9CF')
 +at(12,236,row,'display:flex;justify-content:space-between',216)+soft('Notices',('Dusk-menu',FD),'Camera',W,'',sfA,O))
S['Dusk-player']=S['Dusk-player'][:3]+(S['Dusk-player'][3].replace('Dusk-menu.dc.html','Dusk-menu-2.dc.html').replace(status(W,'19:50','font-size:13px;font-weight:500'),st3('19:50')),)
S['Main']=S['Main'][:3]+(S['Main'][3].replace(status(W),st3()),)
# ---------- B Signal
FB="font-family:'Barlow Condensed','Arial Narrow',sans-serif"; I='#10141F'; G='#EDF1F6'; C='#1B3DF5'; Y='#FFD60A'
sfB='font-size:17px;font-weight:700'
def st2(c,mid=''): return status(c,mid,'font-size:16px;font-weight:700')
S['Signal-welcome']=('Signal: welcome',FB,C,'<svg width="240" height="320" viewBox="0 0 240 320" aria-hidden="true" style="position:absolute;left:0;top:0"><path fill="#FFD60A" d="M0 176 240 96v224H0z"/><path fill="#10141F" d="M0 288l240-40v72H0z"/></svg>'
 +st2('#FFFFFF')+at(14,34,'Welcome<br>back','font-size:46px;line-height:42px;font-weight:700;color:#FFFFFF')+at(12,146,'Kira',f'font-size:128px;line-height:110px;font-weight:700;letter-spacing:-2px;color:{I}')
 +at(0,290,link('Signal-home','Press OK',f'color:{Y}'),'text-align:right;box-sizing:border-box;padding-right:14px;font-size:18px;line-height:24px;font-weight:700',240))
def dkey(x,y,dirn,l,al):
    return ''
arrow={'l':'M9 1 2 7l7 6z','r':'M3 1l7 6-7 6z','u':'M1 9l5-7 5 7z','d':'M1 4l5 7 5-7z'}
def ar(k,c): return f'<svg width="12" height="14" viewBox="0 0 12 14" fill="{c}" aria-hidden="true" style="display:block;flex:none"><path d="{arrow[k]}"/></svg>'
quick=[('u','Music'),('d','Camera'),('l','Messages'),('r','Contacts')]
S['Signal-home']=('Signal: home',FB,G,st2(I)+at(9,20,'19',f'font-size:138px;line-height:104px;font-weight:700;letter-spacing:-3px;color:{I}')+at(9,122,'50',f'font-size:138px;line-height:104px;font-weight:700;letter-spacing:-3px;color:{C}')
 +at(158,36,'Friday',f'font-size:21px;line-height:22px;font-weight:700;color:{I}')+at(156,54,'25',f'font-size:62px;line-height:58px;font-weight:700;color:{I}')+at(158,112,'December',f'font-size:21px;line-height:22px;font-weight:500;color:{I}')
 +at(0,238,''.join(f'<div style="display:flex;align-items:center;gap:8px">{ar(k,C)}<span>{l}</span></div>' for k,l in quick),f'box-sizing:border-box;padding:0 14px;display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:2px 8px;font-size:18px;line-height:23px;font-weight:700;color:{I}',240)
 +soft('Notices',('Signal-menu','Menu'),'Radio','#FFFFFF',f'background:{I}',sfB,Y))
desc='Songs on the memory card'
def cellB(i):
    n,l=apps[i]; on=i==6
    return f'<div style="position:relative;height:57px;box-sizing:border-box;padding:6px 0 0 9px;background:{C if on else "#FFFFFF"};color:{"#FFFFFF" if on else I}">{ic(n,26,Y if on else C)}<div style="margin-top:2px;font-size:17px;line-height:19px;font-weight:700">{l}</div><div style="position:absolute;right:7px;top:4px;font-size:17px;line-height:18px;font-weight:700;color:{"#FFFFFF" if on else "#5B6579"}">{keys[i]}</div></div>'
S['Signal-menu']=('Signal: menu',FB,G,st2(I,'19:50')+at(0,23,''.join(map(cellB,range(12))),'display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:2px',240)
 +at(10,262,desc,f'font-size:18px;line-height:28px;font-weight:700;color:{I}')+soft(('Signal-home','Back'),('Signal-player','Open'),'Options','#FFFFFF',f'background:{I}',sfB,Y))
import random; random.seed(5)
hs=[round(10+34*abs(math.sin(i*.55)*math.cos(i*.21+.6))+random.random()*8) for i in range(36)]
bars=''.join(f'<rect x="{i*6}" y="{52-h}" width="4" height="{h}" fill="{Y if i<22 else "#7F92FF"}"/>' for i,h in enumerate(hs))
nxt=[('8','City Lights'),('9','Slow Train')]
S['Signal-player']=('Signal: music player',FB,C,st2('#FFFFFF','19:50')+at(12,28,'Evening<br>Drive','font-size:54px;line-height:46px;font-weight:700;color:#FFFFFF')
 +at(14,124,'Your artist','font-size:20px;line-height:24px;font-weight:500;color:#FFFFFF')
 +at(12,156,f'<svg width="216" height="52" viewBox="0 0 216 52" aria-hidden="true" style="display:block">{bars}</svg>')
 +at(12,210,f'<span style="color:{Y}">2:14</span><span style="color:#FFFFFF">3:36</span>','display:flex;justify-content:space-between;font-size:18px;line-height:22px;font-weight:700',216)
 +at(0,236,''.join(f'<div style="display:flex;gap:12px"><span style="color:#5B6579;width:10px">{a}</span><span>{b}</span></div>' for a,b in nxt),f'box-sizing:border-box;padding:4px 14px;background:#FFFFFF;color:{I};font-size:18px;line-height:24px;font-weight:700',240,56)
 +soft(('Signal-menu','Back'),'Pause','Playlist','#FFFFFF',f'background:{I}',sfB,Y))
# ---------- C Pixel Town
FC="font-family:'Jersey 10','Courier New',monospace"; k='#091422';n='#0F243A';m='#183E52';t='#266E70';g='#5EC496';l='#C4F0B2';y='#FFD65C';p='#FF708C';w='#FAF7D6'
sfC='font-size:20px'
S['Pixel-welcome']=('Pixel town: welcome',FC,k,bg('c-welcome')+status(w)+at(0,216,'Welcome back',f'text-align:center;font-size:24px;line-height:24px;color:{l}',240)+at(0,238,'Kira',f'text-align:center;font-size:60px;line-height:48px;color:{y}',240)
 +at(60,294,link('Pixel-home','Press OK',f'color:{w}'),'text-align:center;font-size:20px;line-height:20px',120))
hot=[('phone','1'),('message-text','2'),('camera','3'),('music','4'),('gamepad','5')]
hb=''.join(f'<div style="position:relative;box-sizing:border-box;width:42px;height:42px;border:2px solid {y if i==3 else t};background:{m if i==3 else k};color:{y if i==3 else w};display:flex;align-items:center;justify-content:center">{ic(a,24,px=True)}</div>' for i,(a,b) in enumerate(hot))
S['Pixel-home']=('Pixel town: home',FC,k,bg('c-home')+status(w)+at(14,26,'19:50',f'font-size:80px;line-height:58px;color:{w}')+at(16,84,'Fri 25 December',f'font-size:20px;line-height:22px;color:{l}')
 +at(0,222,'','background:'+k,240,98)+at(0,222,'','background:'+t,240,2)+at(9,240,hb,'display:flex;justify-content:space-between',222)+soft(('Pixel-menu','Menu'),('Pixel-player','Open'),'Contacts',w,'',sfC,y))
ap2=[('radio','Radio','8'),('gamepad','Games','9'),('folder','Files','*')]
def rowC(yy,ico,lab,key): return at(12,yy,f'{ic(ico,24,g,True)}<span style="flex:1">{lab}</span><span style="color:{g}">{key}</span>',f'box-sizing:border-box;padding:0 12px;display:flex;align-items:center;gap:12px;font-size:24px;color:{w}',206,34)
S['Pixel-menu']=('Pixel town: menu',FC,k,status(w,'19:50','font-size:20px')+rowC(24,'video','Video','5')+rowC(58,'image','Photos','6')
 +at(12,96,f'<div style="width:72px;height:72px;background:{k};display:flex;align-items:center;justify-content:center;flex:none">{ic("music",48,k and p,True)}</div><div style="flex:1"><div style="font-size:36px;line-height:30px;color:{k}">Music</div><div style="font-size:20px;line-height:20px;color:{k}">Key 7</div></div>',f'box-sizing:border-box;padding:10px;display:flex;align-items:center;gap:12px;background:{y};border-bottom:4px solid #C98A2E',206,96)
 +rowC(198,'radio','Radio','8')+rowC(232,'gamepad','Games','9')+at(228,28,'',f'background:{n}',4,238)+at(228,146,'',f'background:{y}',4,20)
 +soft(('Pixel-home','Back'),('Pixel-player','Open'),'Options',w,f'background:{n}',sfC,y))
seg=''.join(f'<div style="flex:1;height:10px;background:{y if i<12 else m}"></div>' for i in range(20))
S['Pixel-player']=('Pixel town: music player',FC,n,status(w,'19:50','font-size:20px')+f'<img src="@@c-tape@@" alt="Pixel cassette tape" style="position:absolute;left:32px;top:32px;width:176px;height:112px;image-rendering:pixelated">'
 +at(0,154,'Evening Drive',f'text-align:center;font-size:32px;line-height:28px;color:{w}',240)+at(0,182,'Your artist',f'text-align:center;font-size:20px;line-height:20px;color:{l}',240)
 +at(14,210,seg,'display:flex;gap:2px',212)+at(14,224,f'<span>2:14</span><span>3:36</span>',f'display:flex;justify-content:space-between;font-size:20px;line-height:20px;color:{l}',212)
 +at(60,254,f'<svg width="24" height="24" viewBox="0 0 12 12" fill="{w}" shape-rendering="crispEdges" aria-hidden="true"><path d="M1 2h2v8H1zM9 2h2v8H9V9H7V8H6V7H5V5h1V4h1V3h2z"/></svg><svg width="24" height="24" viewBox="0 0 12 12" fill="{y}" shape-rendering="crispEdges" aria-hidden="true"><path d="M2 1h3v10H2zM7 1h3v10H7z"/></svg><svg width="24" height="24" viewBox="0 0 12 12" fill="{w}" shape-rendering="crispEdges" aria-hidden="true"><path d="M9 2h2v8H9zM1 2h2v1h2v1h1v1h1v2H6v1H5v1H3v1H1z"/></svg>','display:flex;justify-content:space-between',120)
 +soft(('Pixel-menu','Back'),'Pause','Playlist',w,f'background:{k}',sfC,y))
# Pixel town with the phone's real apps
B_='#5C94D6'
_sn=["..........######..",".........########.",".........##.#####.",".........########.","...##############.","..##############..",".#####............",".####.............",".#####............","..#############...","...#############..","............#####.",".............####.","............#####.","..##############..",".##############...",".#############....",""]
def snake(c): return f'<svg width="48" height="48" viewBox="-3 -3 24 24" fill="{c}" shape-rendering="crispEdges" aria-hidden="true" style="display:block">'+''.join(f'<rect x="{x}" y="{y}" width="1" height="1"/>' for y,r in enumerate(_sn) for x,q in enumerate(r) if q=='#')+'</svg>'
Q1=[('phone','Calls',g),('contact','Contacts',B_),('shopping-bag','Store',w),('SNAKE','Snake',l),('camera','Camera','#6FD0CF'),('image','Gallery',y),('video','Video',p),('message-text','Messages',g),('globe','Browser',w)]
Q2=[('at-sign','Email',g),('clock','Clock',w),('music','Music',p),('radio','Radio','#6FD0CF'),('settings-cog','Settings',B_),('folder','Files',y),('calendar','Calendar',w),('note','Notes',y),('calculator','Calculator','#6FD0CF')]
Q3=[('mic','Recorder','#6FD0CF'),('arrows-horizontal','Unit Conv.','#6FD0CF'),('qr-code','QR code',w),('article','News',l),('cloud-sun','Weather',B_),('gamepad','My apps',y)]
_rd=["............##....","..........##......","........##........","......##..........",".################.","##..............##","##..............##","##.######..####.##","##........##..####","##.######.##..####","##........##..####","##.######..####.##","##..............##","##..............##",".################."]
def radio_(s,c): return f'<svg width="{s}" height="{s}" viewBox="-3 -4 24 24" fill="{c}" shape-rendering="crispEdges" aria-hidden="true" style="display:block">'+''.join(f'<rect x="{x}" y="{yy}" width="1" height="1"/>' for yy,r in enumerate(_rd) for x,q in enumerate(r) if q=='#')+'</svg>'
def pagep(items,on,pg,nxt,sel):
    cs=''
    for i,(n,lb,c) in enumerate(items):
        col=k if i==on else c
        cs+=f'<div style="height:74px;display:flex;align-items:center;justify-content:center"><div style="box-sizing:border-box;width:64px;height:64px;{f"background:{y};border-bottom:4px solid #C98A2E" if i==on else f"background:{n_}"};display:flex;align-items:center;justify-content:center">{snake(col) if n=="SNAKE" else radio_(48,col) if n=="radio" else ic(n,48,col,True)}</div></div>'
    dots=''.join(f'<span style="display:block;width:6px;height:6px;background:{y if i==pg else t}"></span>' for i in range(3))
    return stp('19:50')+at(0,24,items[on][1],f'text-align:center;font-size:36px;line-height:34px;color:{w}',240)+at(8,62,cs,'display:grid;grid-template-columns:repeat(3,minmax(0,1fr))',210)+at(222,146,f'<a href="{nxt}.dc.html" aria-label="Next page" style="display:flex;flex-direction:column;align-items:center;gap:6px;width:14px;padding:12px 0">{dots}</a>')+soft('',sel,'',w,'',sfC,y)
n_=n; sfC='font-size:20px'
def stp(mid=''): return at(0,0,f'<div style="display:flex;gap:7px">{sig(w)}{sig("#4F8F90")}</div><span>{mid}</span>{bat(w)}',f'box-sizing:border-box;padding:0 10px;display:flex;align-items:center;justify-content:space-between;color:{w};font-size:20px',240,22)
S['Pixel-menu']=('Pixel town: menu page 1',FC,k,pagep(Q1,4,0,'Pixel-menu-2','Select'))
S['Pixel-menu-2']=('Pixel town: menu page 2',FC,k,pagep(Q2,2,1,'Pixel-menu-3',('Pixel-player','Select')))
S['Pixel-menu-3']=('Pixel town: menu page 3',FC,k,pagep(Q3,5,2,'Pixel-menu','Select'))
hb=''.join(f'<div style="box-sizing:border-box;width:52px;height:52px;background:{n_};color:{c};display:flex;align-items:center;justify-content:center">{radio_(48,c) if a_=='radio' else ic(a_,48,px=True)}</div>' for a_,c in (('phone',g),('message-text',g),('music',p),('radio','#6FD0CF')))
FDP=f'<svg width="18" height="18" viewBox="0 0 9 9" fill="{y}" shape-rendering="crispEdges" role="img" aria-label="Menu" style="display:inline-block;vertical-align:middle"><path d="M1 1h3v3H1zM5 1h3v3H5zM1 5h3v3H1zM5 5h3v3H5z"/></svg>'
S['Pixel-home']=('Pixel town: home',FC,k,bg('c-home')+stp()+at(14,26,'19:50',f'font-size:80px;line-height:58px;color:{w}')+at(16,84,'Fri 25 December',f'font-size:20px;line-height:22px;color:{l}')
 +at(0,222,'','background:'+k,240,98)+at(0,222,'','background:'+t,240,2)+at(12,234,hb,'display:flex;justify-content:space-between',216)+soft('Notices',('Pixel-menu',FDP),'Camera',w,'',sfC,y))
S['Pixel-player']=S['Pixel-player'][:3]+(S['Pixel-player'][3].replace('Pixel-menu.dc.html','Pixel-menu-2.dc.html').replace(status(w,'19:50','font-size:20px'),stp('19:50')),)
S['Pixel-welcome']=S['Pixel-welcome'][:3]+(S['Pixel-welcome'][3].replace(status(w),stp()),)
FONT={'O':'Outfit:wght@300;400;500;600','B':'Barlow+Condensed:wght@500;700','P':'Jersey+10'}
rows=[['Main','Dusk-home','Dusk-menu','Dusk-menu-2','Dusk-menu-3','Dusk-player'],['Signal-welcome','Signal-home','Signal-menu','Signal-player'],['Pixel-welcome','Pixel-home','Pixel-menu','Pixel-menu-2','Pixel-menu-3','Pixel-player']]
local='<style>@font-face{font-family:Outfit;src:url(../fonts/Outfit.ttf);font-weight:100 900}@font-face{font-family:"Barlow Condensed";src:url(../fonts/BarlowCondensed-Medium.ttf);font-weight:500}@font-face{font-family:"Barlow Condensed";src:url(../fonts/BarlowCondensed-Bold.ttf);font-weight:700}@font-face{font-family:"Jersey 10";src:url(../fonts/Jersey10.ttf)}body{margin:0;background:#fff}</style>'
