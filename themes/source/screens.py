"""Draws the full-screen pictures and the app icons of both looks as PNG (HTML + Chrome)."""
import re,sys,os
import runpy; g=runpy.run_path('base.py')
ic,ib,snake,radio_,at,bg=[g[n] for n in ('ic','ib','snake','radio_','at','bg')]; K=g['K'];O=g['O'];W=g['W'];k=g['k'];n_=g['n_'];y=g['y'];w=g['w'];l=g['l'];GR,BL,CR,TE,AM,PK,VI=[g[x] for x in ('GR','BL','CR','TE','AM','PK','VI')]
TQ='#6FD0CF';B2=g['B_'];p=g['p'];G='#5EC496'
FA=g['FA'];FC=g['FC'];FDP=g['FDP'];FD=g['FD']
def scr(back,ff,h): return f'<div style="position:relative;width:240px;height:320px;overflow:hidden;background:{back};{ff}">{re.sub(r"@@(.+?)@@",r"img/\1.png",h)}</div>'
S={'DUSK-WELCOME':scr(K,FA,bg('a-welcome')+at(0,218,'Welcome back','text-align:center;font-size:19px;line-height:24px;color:#FFD9B8',240)+at(0,238,'Kira',f'text-align:center;font-size:46px;line-height:50px;font-weight:600;color:{W}',240)+at(0,293,'Press OK',f'text-align:center;font-size:14px;line-height:22px;font-weight:600;color:{O}',240)),
 'DUSK-HOME':scr(K,FA,bg('a-home')+at(0,292,FD,'text-align:center;line-height:28px',240)),
 'PIXEL-WELCOME':scr(k,FC,bg('c-welcome')+at(0,216,'Welcome back',f'text-align:center;font-size:24px;line-height:24px;color:{l}',240)+at(0,238,'Kira',f'text-align:center;font-size:60px;line-height:48px;color:{y}',240)+at(0,294,'Press OK',f'text-align:center;font-size:20px;line-height:20px;color:{w}',240)),
 'PIXEL-HOME':scr(k,FC,bg('c-home')+at(0,222,'','background:'+k,240,98)+at(0,222,'','background:'+g['t'],240,2)+at(0,292,FDP,'text-align:center;line-height:28px',240))}
_br=["111110111110111110","111110111110111110","111110111110111110","000000000000000000","111011111011111011","111011111011111011","111011111011111011","000000000000000000","000000000000110000","000000000000110000","000000000000000000","000000000000000000","000001111111100000","000001111111100000"]
def bricks_(s,c): return f'<svg width="{s}" height="{s}" viewBox="-3 -5 24 24" fill="{c}" shape-rendering="crispEdges" style="display:block">'+''.join(f'<rect x="{x}" y="{yy}" width="1" height="1"/>' for yy,r in enumerate(_br) for x,q in enumerate(r) if q=='1')+'</svg>'
_ba=["......######......","....##########....","...############...","..####..#######...",".####...########..",".###...#########..","####...##########.","#################.","##....#######....#","##.##.#######.##.#","##.##.#######.##.#","#################.",".#######..#######.",".######....#####..","..#############...","...###########....","....#########.....","......#####......."]
def ball_(s,c): return f'<svg width="{s}" height="{s}" viewBox="-3 -3 24 24" fill="{c}" shape-rendering="crispEdges" style="display:block">'+''.join(f'<rect x="{x}" y="{yy}" width="1" height="1"/>' for yy,r in enumerate(_ba) for x,q in enumerate(r) if q=='#')+'</svg>'
def num(f,c): return f'<div style="{f};color:{c};text-align:center;font-size:{30 if "Jersey" in f else 19}px;line-height:{21 if "Jersey" in f else 17}px;font-weight:600;letter-spacing:1px;padding-left:1px">20<br>48</div>'
A={'SNAKE':(g['SNAKE'],CR,0,snake(l),l),'BRICKS':(ic('wall',30,K),PK,0,bricks_(48,p),p),'2048':(num(FA,K),AM,0,num(FC,y),y),'MINES':(ic('bomb',30,K),VI,0,ic('bomb',48,l,True),l),
 'PIP':(ic('smiley',34,K),'#FF8A3D',1,ic('happy' if False else 'circle',48,p,True),p),'CALC':(ic('calculator',29,K),TE,0,ic('calculator',48,TQ,True),TQ),'NOTES':(ic('note',29,K),AM,0,ic('note',48,y,True),y),'READER':(ic('book-open',30,K),GR,0,ic('book-open',48,G,True),G),
 'TIMER':(ic('timer',30,K),CR,1,ic('alarm-clock',48,w,True),w),'CALENDAR':(ic('calendar-blank',29,K),CR,0,ic('calendar',48,w,True),w),'CONVERT':(ib('arrows-left-right',28,K),TE,0,ic('arrows-horizontal',48,TQ,True),TQ),'PAINT':(ic('paint-brush',29,K),PK,0,ic('brush',48,p,True),p),
 'PHOTOS':(ic('image-square',29,K),AM,0,ic('image',48,y,True),y),'SETTINGS':(ic('gear',29,K),BL,1,ic('settings-cog',48,B2,True),B2)}
SM='<svg width="48" height="48" viewBox="-3 -2 24 24" shape-rendering="crispEdges" style="display:block" fill="'+TQ+'"><path fill-rule="evenodd" d="M9 0h3v1h1v2h-3v2h2v1h2v1h2v2h1v6h-1v2h-2v2h-2v1H6v-1H4v-2H2v-2H1V9h1V7h2V6h2V5h3zM6 10v4h2v-4zM11 10v4h2v-4z"/></svg>'
PD='<svg width="36" height="38" viewBox="0 0 36 38" style="display:block"><path d="M18 10c0-6 4-9 11-8-1 6-5 8-11 8z" fill="#5CC98A"/><circle cx="18" cy="23" r="14" fill="#5FC3CF"/><circle cx="13" cy="21" r="4" fill="#FFF3EA"/><circle cx="23" cy="21" r="4" fill="#FFF3EA"/><circle cx="14" cy="22" r="2" fill="#120B18"/><circle cx="24" cy="22" r="2" fill="#120B18"/></svg>'
A['PIP']=(PD,'#4A2B66',1,SM,TQ)
_mg=["################","#......#.......#","#......#.......#","#......#..###..#","#......#.#####.#","#......#..###..#","#......#..#....#","#......#.......#","################","#..............#","#..#...#....##.#","#...#.#....##..#","#....#....##...#","#...#.#..##....#","#..#...###.....#","#......##......#","#..............#","################"]
MG='<svg width="48" height="48" viewBox="-4 -3 24 24" fill="'+w+'" shape-rendering="crispEdges" style="display:block">'+''.join(f'<rect x="{x}" y="{yy}" width="1" height="1"/>' for yy,r in enumerate(_mg) for x,q in enumerate(r) if q=='#')+'</svg>'
MD=f'<svg width="30" height="34" viewBox="0 0 30 34" style="display:block"><rect x="1" y="1" width="28" height="32" rx="3" fill="{K}"/><rect x="4" y="4" width="9" height="12" fill="{CR}"/><rect x="15" y="4" width="11" height="12" fill="{CR}"/><path d="M4 18h22v5L15 30H4z" fill="{CR}"/><path d="M26 25.500v4.500h-7z" fill="{CR}"/><ellipse cx="20.500" cy="9" rx="4" ry="3" fill="{K}"/><path d="M18 10l-1 4 4-2.500z" fill="{K}"/><path d="M7 27l3-4 2 2 4-5" stroke="{K}" stroke-width="2" fill="none"/></svg>'
A['BOOKS']=(ic('book-open',31,K),BL,0,ic('book-open',48,B2,True),B2)
A['MANGA']=(MD,'#FF7A66',0,MG,w)
A['VOICE']=(ic('microphone',30,K),GR,0,ic('mic',48,p,True),p)
# the phone's own apps
PG='#6FD0CF'
def own(a,pix,c,rd,col,bold=False): return ((ib if bold else ic)(a,28 if bold else 29,K),c,rd,pix if '<' in pix else ic(pix,48,col,True),col)
for n_1,v in dict(CALLS=('phone','phone',GR,1,l),CONTACTS=('address-book','contact',BL,0,B2),MESSAGES=('chat-text','message-text',GR,1,l),CAMERA=('camera','camera',TE,0,TQ),GALLERY=('images','images',AM,0,y),VIDEO=('film-strip','video',PK,1,p),MUSIC=('music-notes','music',PK,1,p),RADIO=('radio',radio_(48,TQ),TE,0,TQ),CLOCK=('clock','clock',CR,1,w),FILES=('folder','folder',AM,0,y),RECORDER=('waveform','audio-waveform',TE,1,TQ,True),QRCODE=('qr-code','qr-code',CR,0,w,True),BROWSER=('globe','globe',CR,1,w,True),EMAIL=('envelope-simple','mail',GR,1,l),STORE=('handbag-simple','shopping-bag',CR,0,w),NEWS=('newspaper','article',VI,0,l),WEATHER=('cloud-sun','cloud-sun',BL,1,B2),PHONESET=('sliders-horizontal','sliders-horizontal',BL,1,B2,True),GAMES=('game-controller','gamepad','#FF8A3D',1,p),MANHWA=('scroll','receipt',VI,0,l),GOOGLE=('google-logo','google',BL,1,B2,True),WHATSAPP=('whatsapp-logo','whatsapp',GR,1,l),IPHONE=('device-mobile','smartphone',VI,0,w),YOUTUBE=('youtube-logo','youtube',PK,1,p),GMAIL=('envelope','gmail',CR,1,w,True),INSTAGRM=('instagram-logo','instagram',VI,0,p,True),PIN=('lock-key','lock',TE,0,TQ),MYAPPS=('squares-four','grid-2x2-2','#FF8A3D',0,y)).items(): A[n_1]=own(*v)
if __name__=='__main__':
    P='../art/'
    h=''.join(f'<div style="position:absolute;left:{i*240}px;top:0">{S[n]}</div>' for i,n in enumerate(('DUSK-WELCOME','PIXEL-WELCOME')))
    for i,(n,(a,ca,r,b,cb)) in enumerate(A.items()):
        h+=f'<div style="position:absolute;left:{i*48}px;top:320px;width:48px;height:48px;background:{K}"><div style="width:48px;height:48px;border-radius:{24 if r else 13}px;background:{ca};display:flex;align-items:center;justify-content:center">{a}</div></div><div style="position:absolute;left:{i*48}px;top:368px;width:48px;height:48px;background:{n_};display:flex;align-items:center;justify-content:center">{b}</div>'
    from shot import shot
    png=shot('render','<!doctype html><meta charset=utf-8>'+g['local']+h,48*len(A),416)
    from PIL import Image
    im=Image.open(png).convert('RGB')
    for l_ in ('dusk','town'): os.makedirs(P+l_,exist_ok=True)
    for i,l_ in enumerate(('dusk','town')):
        im.crop((i*240,0,i*240+240,320)).save(P+l_+'/WELCOME.png'); Image.open('work/render-plain.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(P+l_+'/PLAIN.png'); Image.open('work/render-lock.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(P+l_+'/LOCK.png')
        for q,n in enumerate(A): im.crop((q*48,320+i*48,q*48+48,368+i*48)).save(P+l_+f'/{n}.png')

