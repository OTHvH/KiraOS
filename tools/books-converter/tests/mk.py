import os,random,zipfile,io
from PIL import Image,ImageDraw,ImageFont
H=os.path.expanduser('~/w/home/')
open(H+'Put books here/اختبار القراءة.txt','w').write('''Title: كتاب التجربة
Author: عمر

الفصل الأول

كان يا ما كان، في مدينة صغيرة قرب البحر، رجل يحب القراءة كثيرا. كل مساء كان يفتح كتابه (القديم) ويقرأ 25 صفحة قبل النوم.

قال له صديقه: «هل تعرف ما هو Nokia 2720؟» فأجاب: نعم، هاتف صغير، لكنه يفتح الكتب الآن! ثم ضحك الاثنان.

الفصل الثاني

وفي اليوم التالي، اشترى بطاقة ذاكرة جديدة، ووضع عليها مئة كتاب.

'''+'\n\n'.join('وهذه فقرة طويلة للتجربة رقم %d، فيها كلمات كثيرة حتى تمتلئ الصفحة ونرى كيف تنقسم الأسطر على شاشة صغيرة جدا.'%i for i in range(1,40)))
open(H+'Put books here/Prova italiana.txt','w').write('Capitolo 1\n\nPerché no? La città è già più bella: «così», disse, «c’è il caffè». — E poi?\n\nPrecipitevolissimevolmentesupercalifragilisticissimo parola lunghissima.\n\nCapitolo 2\n\nFine. 日本語の本も読めます。長い文章はどこでも改行できます、たぶん。\n')
F='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def page(ch,n,col=False,w=1100,h=1560):
    random.seed(ch*100+n); im=Image.new('RGB',(w,h),(238,236,230)); d=ImageDraw.Draw(im)
    for r in range(3):
        y0=70+r*480; cut=random.randint(400,700)
        for i,(a,b) in enumerate(((60,cut-10),(cut+10,w-60))):
            g=random.choice([255,225,190,120]); c=(g,g,g) if not col else tuple(random.randint(90,250) for _ in range(3))
            d.rectangle((a,y0,b,y0+460),fill=c,outline=(20,20,20),width=6)
            for k in range(0,460,9): d.line((a+6,y0+k,b-6,y0+min(459,k+random.randint(0,90))),fill=(60,60,60) if not col else (40,60,120),width=1)
            cx,cy=(a+b)//2,y0+150; d.ellipse((cx-140,cy-90,cx+140,cy+90),fill='white',outline='black',width=4)
            d.multiline_text((cx,cy),'PANEL %d\nREAD ME\nIN ORDER'%(r*2+2-i),font=ImageFont.truetype(F,30),fill='black',anchor='mm',align='center')
    d.text((w//2,h-25),'%d - %d'%(ch,n),font=ImageFont.truetype(F,24),fill='black',anchor='mm'); return im
S=H+'Put manga here/Test Manga/'
for c in (1,2,10):
    if c==2:
        os.makedirs(S,exist_ok=True); z=zipfile.ZipFile(S+'Chapter 2.cbz','w')
        for p in range(1,4): b=io.BytesIO(); page(c,p).save(b,'JPEG'); z.writestr('%d.jpg'%p,b.getvalue())
        z.close(); continue
    os.makedirs(S+'Chapter %d'%c,exist_ok=True)
    for p in range(1,13 if c==1 else 3): page(c,p,p==1).save(S+'Chapter %d/%d.png'%(c,p))
two=Image.new('RGB',(2200,1560)); two.paste(page(1,14),(0,0)); two.paste(page(1,13),(1100,0)); two.save(S+'Chapter 1/13-14.jpg')
z=zipfile.ZipFile(H+'Put manga here/Strip comic.cbz','w')
b=io.BytesIO(); s=Image.new('RGB',(700,5000),'white')
for i in range(3): s.paste(page(5,i,True).resize((700,1000)),(0,i*1650))
s.save(b,'PNG'); z.writestr('a/1.png',b.getvalue()); z.writestr('a/2.png',b'broken'); z.close()
open(H+'Put books here/broken.epub','wb').write(b'PK\3\4zzz')
