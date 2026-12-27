"""Pepper&Carrot episode 6 (David Revoy, CC BY 4.0) cut into a strip that reads well on a narrow screen."""
import os,shutil
from PIL import Image,ImageDraw,ImageFont
C={0:[(170,60,820,250)],
1:[(30,60,480,790),(420,260,950,825),(40,849,440,1094),(430,849,950,1094),(40,1118,580,1361),(560,1118,950,1361)],
2:[(60,90,950,689),(40,713,490,937),(500,713,950,937),(40,962,500,1361),(500,962,950,1361)],
3:[(40,42,950,250),(40,275,950,648),(40,690,480,1361),(440,690,950,1361)],
4:[(30,36,494,616),(494,36,950,616),(40,641,500,821),(440,641,950,821),(40,838,390,1362),(372,838,585,1230),(585,838,955,1385)],
5:[(40,34,500,232),(400,40,950,232),(40,250,520,541),(500,250,950,541),(40,560,540,1090),(545,560,955,1098),(35,1100,560,1392),(540,1100,955,1392)],
6:[(30,30,382,509),(385,30,685,509),(685,30,955,509),(40,534,265,912),(280,530,700,912),(620,530,955,912),(40,937,600,1361),(600,937,950,1361)],
7:[(40,40,950,825),(40,830,950,1100),(35,1119,480,1361),(480,1119,950,1361)],
8:[(110,40,560,637),(500,270,950,637),(40,656,650,1085),(500,656,950,1085),(40,1104,560,1361),(500,1104,950,1361)],
9:[(40,30,500,309),(530,40,950,309),(40,334,950,527),(40,551,950,773),(40,790,480,1361),(470,798,955,1361)]}
D=os.path.expanduser('~/w/home/Put manhwa here/Pepper and Carrot/'); shutil.rmtree(D,ignore_errors=True)
for part,pages in(('Episode 6, part 1',range(0,5)),('Episode 6, part 2',range(5,10))):
    os.makedirs(D+part); n=0
    for p in pages:
        im=Image.open('/root/w/pc/big/%02d.png'%p).convert('RGB'); k=im.width/992
        for b in C[p]:
            c=im.crop(tuple(round(v*k) for v in b)); w=800; c=c.resize((w-32,round(c.height*(w-32)/c.width)),Image.LANCZOS)
            o=Image.new('RGB',(w,c.height+44),'white'); o.paste(c,(16,22)); n+=1; o.save(D+part+'/%02d.jpg'%n,quality=88)
    if part.endswith('2'):
        o=Image.new('RGB',(800,900),'white'); d=ImageDraw.Draw(o); F='/root/.fonts/Lavi.ttf'
        d.multiline_text((400,420),'Pepper & Carrot\nEpisode 6: The Potion Contest\n\nArt and story: David Revoy\nEnglish: Alex Gryson\nwww.peppercarrot.com\n\nCreative Commons\nAttribution 4.0\n\nPanels cut and stacked\nfor this phone',font=ImageFont.truetype(F,44),fill=(40,30,30),anchor='mm',align='center',spacing=14); o.save(D+part+'/%02d.jpg'%(n+1),quality=88)
