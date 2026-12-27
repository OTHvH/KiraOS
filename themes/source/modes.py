"""The other mode (dark or light) of every look: same drawings, other colours. Writes art/<look>-dark or art/<look>-light."""
import os,re,subprocess
import numpy as np
from PIL import Image
import more as m, serious as s, screens as sc
A='../art/'
def mp(t,*prs):
    """All replacements at once, so that a new colour is not replaced again."""
    d={a.lower():b for a,b in prs}; miss=[a for a in d if a not in t.lower()]; assert not miss,miss
    return re.sub('|'.join(map(re.escape,sorted(d,key=len,reverse=True))),lambda x:d[x.group().lower()],t,flags=re.I)
MODE={'neon':'light','sakura':'dark','zellige':'light','dusk':'light','town':'light'}
# --- our own drawings
W_N=mp(m.W_n,('<stop stop-color="#0B0620"/>','<stop stop-color="#FFE3F1"/>'),('#3A1168','#B9A0F2'),('#1A0B3B','#E6CBF6'),('#2A0F55','#CDB0EE'),('#12062E','#9C7DDA'),('#28E0FF','#FFFFFF'),('fill="#0B0620"','fill="#FBEFFC"'),('#8DF0FF','#5A2BA8'),("Audiowide;color:#fff;text-shadow:0 0 5px #FF3DA5,0 0 12px #FF3DA5","Audiowide;color:#C2157A;text-shadow:0 0 6px #FFB3DA"),('letter-spacing:1px;color:#fff;text-shadow:0 0 4px #0B0620,0 0 4px #0B0620,0 0 4px #0B0620','letter-spacing:1px;color:#2A0F55;text-shadow:0 0 4px #FBEFFC,0 0 4px #FBEFFC,0 0 4px #FBEFFC'))
W_S=mp(m.W_s,('#FDE3E4','#171B38'),('#E5474B','#FFF1DC'),('#F9C9CC','#2C325A'),('<g fill="#FFF3F4">','<g fill="#3A4274">'),('#33508C','#3A4A86'),('#FFF3F4','#8FA0D8'),('background:#FFF3F4','background:#FFD3DE'),('#5B3A3A','#80606A'))
W_Z=mp(m.W_z,('#14264F','#3E9CC0'),('#6A3E74','#A8D8DC'),('#E98A4A','#FBE3B0'),('#7A3F5E','#DDAE7A'),('#0C2F33','#9E4A2A'),('#F2B84A','#FFE2A0'))
def neon(n,o): return re.sub('#FF3DA5|#28E0FF|#B57BFF|#FFD23D|#3DFFB0|#0B0620|#FFFFFF',lambda x:{'#FF3DA5':'#D4127F','#28E0FF':'#0A86A8','#B57BFF':'#7A35D6','#FFD23D':'#B07000','#3DFFB0':'#0B8A5B','#0B0620':'#FBEFFC','#FFFFFF':'#2A0F55'}[x.group()],m.neon(n,o)).replace('drop-shadow(0 0 3px','drop-shadow(0 0 1px').replace('0 0 3px #D4127Fa0,inset 0 0 6px #D4127Fa0','inset 0 0 6px #D4127F60')
def sakura(n,o): return re.sub('#FFF3F4|#FBD0DA|#C2305A|#33508C|#C93A65|#FFFFFF',lambda x:{'#FFF3F4':'#171B38','#FBD0DA':'#2C325A','#C2305A':'#FF9DB8','#33508C':'#A9BBF5','#C93A65':'#F48CAA','#FFFFFF':'#171B38'}[x.group()],m.sakura(n,o))
def zell(n,o):
    t=m.zell(n,o).replace('background:#0C2F33','background:#FBF3E0'); return t.replace('fill="#F7E7C1"','fill="#0C2F33"',1) if o else t
# Dusk and Pixel town: same generators, day colours
def day():
    src=open('pixel_and_dusk_art.py').read(); g={}; exec(src[:src.index('dusk(4,')],g)
    g['dusk'](4,[(0,(126,186,214)),(.45,(190,214,214)),(.78,(255,216,176)),(1,(255,186,138))],196,(120,150,62,(255,247,218)),[(182,16,(236,146,112),.4),(200,14,(243,176,142),2.2),(216,12,(249,208,182),4.0),(240,10,(255,240,228),1.0)],'a-day')
    c=src[src.index('P=dict('):src.index("city((60,72,34)")]; exec(c,g)
    g['P'].update(k=(247,244,216),n=(206,232,226),m=(166,214,218),t=(58,132,138),g=(255,255,240),l=(255,166,84),y=(24,62,82),p=(200,60,90),w=(255,212,92),b=(112,172,186))
    g['city']((60,72,34),'c-day',True,104)
    S=sc.S
    a=mp(S['DUSK-WELCOME'],('a-welcome','a-day'),('#FFD9B8','#7A3050'),('font-weight:600;color:'+sc.W,'font-weight:600;color:#3A1836'),('font-weight:600;color:'+sc.O,'font-weight:600;color:#A83C10'))
    b=S['PIXEL-WELCOME'].replace('c-welcome','c-day').replace(f'color:{sc.l}"','color:#1F6A5A"').replace(f'color:{sc.y}"','color:#C2462E"').replace(f'color:{sc.w}"','color:#0F243A"')
    ink={sc.l:'#2E7D3C',sc.p:'#C22F5A',sc.y:'#8F5D00',sc.TQ:'#16797A',sc.G:'#1F7F55',sc.w:'#0F243A',sc.B2:'#2F55B5'}
    ic=[]
    for n,(ga,ca,r,gb,cb) in sc.A.items():
        ga=ga.replace(sc.CR,'#F3B58C'); ca={sc.CR:'#F3B58C','#4A2B66':'#F6D3BC'}.get(ca,ca)
        for x,z in ink.items(): gb=gb.replace(x,z)
        ic.append((n,f'<div style="width:48px;height:48px;background:#FFF0E4"><div style="width:48px;height:48px;border-radius:{24 if r else 13}px;background:{ca};{m.cen}">{ga}</div></div>',f'<div style="width:48px;height:48px;background:#E1EBCF;{m.cen}">{gb}</div>'))
    return a,b,ic
def main():
    os.makedirs('work',exist_ok=True)
    a,b,small=day(); W=[]
    W+=[('neon',W_N),('sakura',W_S),('zellige',W_Z),('dusk',a),('town',b)]
    f={'neon':neon,'sakura':sakura,'zellige':zell}
    h=sc.g['local']; X=max(2640,64*len(m.ORDER))
    for i,(k,w) in enumerate(W):
        h+=f'<div style="position:absolute;left:{i*240}px;top:0;width:240px;height:320px;overflow:hidden">{w}</div>'
        if k in f:
            for q,n in enumerate(m.ORDER):
                for o in (0,1): h+=f'<div style="position:absolute;left:{q*64}px;top:{320+i*128+o*64}px">{f[k](n,o)}</div>'
    for q,(n,x,y) in enumerate(small): h+=f'<div style="position:absolute;left:{X+q*48}px;top:320px">{x}</div><div style="position:absolute;left:{X+q*48}px;top:368px">{y}</div>'
    s.CSS+=''.join(f'@font-face{{font-family:"{n}";src:url(../fonts/{x}.ttf);font-weight:{w}}}' for n,x,w in (('Audiowide','Audiowide-Regular','400'),('Rajdhani','Rajdhani-Bold','700'),('Philosopher','Philosopher-Bold','400 700'),('Reem Kufi','ReemKufi','400 700')))
    im=Image.open(s.shot('modes',h,X+48*len(small),1472)).convert('RGB')
    for i,(k,_) in enumerate(W):
        D=A+k+'-'+MODE[k]; os.makedirs(D,exist_ok=True); im.crop((i*240,0,i*240+240,320)).save(D+'/WELCOME.png'); Image.open('work/modes-plain.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(D+'/PLAIN.png'); Image.open('work/modes-lock.png').convert('RGB').crop((i*240,0,i*240+240,320)).save(D+'/LOCK.png')
        if k in f:
            for q,n in enumerate(m.ORDER):
                for o,e in ((0,''),(1,'-chosen')): im.crop((q*64,320+i*128+o*64,q*64+64,384+i*128+o*64)).save(D+f'/{n}{e}.png')
        else:
            for q,(n,_,_) in enumerate(small): im.crop((X+q*48,320+(k=='town')*48,X+48+q*48,368+(k=='town')*48)).save(D+f'/{n}.png')
def marks():
    """The two small signs for the back screen, white on black, 16x16."""
    names=('phone-x','envelope-simple','bell-slash'); os.makedirs(A+'marks',exist_ok=True)
    h=''.join(f'<div style="position:absolute;left:{i*16}px;top:0;width:16px;height:16px;background:#000">{s.ph(n,16,"#fff","fill")}</div>' for i,n in enumerate(names))
    im=Image.open(s.shot('marks',h,600,200)).convert('RGB')
    for i,n in enumerate(names): im.crop((i*16,0,i*16+16,16)).save(A+f'marks/{n}.png')
    names=('speaker-high','speaker-slash')            # 32x32, for the volume display
    h=''.join(f'<div style="position:absolute;left:{i*32}px;top:0;width:32px;height:32px;background:#000">{s.ph(n,32,"#fff","fill")}</div>' for i,n in enumerate(names))
    im=Image.open(s.shot('marks',h,600,200)).convert('RGB')
    for i,n in enumerate(names): im.crop((i*32,0,i*32+32,32)).save(A+f'marks/{n}.png')
if __name__=='__main__': main(); marks()
