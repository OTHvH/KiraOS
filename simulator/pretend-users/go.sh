cd /tmp/h2; gcc -m32 -g -O2 -fshort-wchar -w host.c -o host || exit
for x in a b c d e; do for s in 0 1 2; do ./host $x.jpg $s; cp out.jpg $x-$s.jpg; cp s0.ppm $x-$s.ppm; done; done
python3 - <<'P'
from PIL import Image
o=Image.new('RGB',(4*320+4*10,5*250),'white')
for r,x in enumerate('abcde'):
    for c,n in enumerate((x+'.jpg',x+'-0.jpg',x+'-1.jpg',x+'-2.jpg')):
        i=Image.open(n).convert('RGB'); o.paste(i.resize((320,240),Image.BOX if i.width>640 else Image.LANCZOS),(c*330,r*250))
o.save('cmp.png')
P
