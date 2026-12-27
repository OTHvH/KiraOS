"""Shared parts: thin line icons (line) and the page that Chrome draws (shot)."""
import subprocess,sys,os,re
from PIL import Image
import more as m
P='../svg/'
def ph(n,z,c,w='light'):
    t=open(f'{P}{w}/{n}{"" if w=="regular" else "-"+w}.svg').read()
    return re.sub(r'<svg ',f'<svg width="{z}" height="{z}" style="display:block" ',t,count=1).replace('currentColor',c).replace('<svg ',f'<svg fill="{c}" ',1)
N={**m.N,'READER':'book-open-text','PIP':'PIP'}
def line(n,z,c,ff,w):
    b={'bold':3.4,'regular':2.2}.get(w,1.8)
    if n=='SNAKE': return f'<svg width="{z}" height="{z}" viewBox="3 3 24 24" fill="none" style="display:block"><path d="M22 8H11a3.500 3.500 0 0 0 0 7h8a3.500 3.500 0 0 1 0 7H7" stroke="{c}" stroke-width="{b*.8:.1f}" stroke-linecap="round"/></svg>'
    if n=='2048': return f'<div style="font:{ff};color:{c};text-align:center">20<br>48</div>'
    if n=='PIP': return f'<svg width="{z}" height="{z}" viewBox="0 0 36 38" style="display:block"><path fill="none" stroke="{c}" stroke-width="{b*1.1:.1f}" d="M18 9.500c0-6 4-7 9-6.500-1 5-4 6-9 6.500zm0 0a13 13 0 1 0 .01 0z"/><circle cx="13" cy="21" r="2" fill="{c}"/><circle cx="23" cy="21" r="2" fill="{c}"/></svg>'
    if n=='MANGA': return f'<svg width="{z}" height="{z}" viewBox="0 0 34 34" fill="none" stroke="{c}" stroke-width="{b}" style="display:block"><path d="M5 3h24v28H5zM5 16h24M16 3v13M12 31l17-9"/></svg>'
    return ph(N[n],z,c,w)
cen=m.cen; cell=m.cell
FONTS=(('EB Garamond','EBGaramond','400 800','normal'),('Anton','Anton-Regular','400','normal'),('Barlow Condensed','BarlowCondensed-Bold','700','normal'))
CSS=''.join(f'@font-face{{font-family:"{n}";src:url(../fonts/{f}.ttf);font-weight:{w};font-style:{s}}}' for n,f,w,s in FONTS)
def shot(name,h,w,hh):
    import shot as chrome
    return chrome.shot(name,f'<!doctype html><meta charset=utf-8><style>{CSS}*{{box-sizing:border-box}}body{{margin:0;background:transparent}}</style>{h}',w,hh)
