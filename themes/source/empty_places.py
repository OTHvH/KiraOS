"""The Picture grid without its nine tiles, for the places of the last page that have no app. Written at the end of every
look file; bytes 28 to 31 of the menu's entry in NKMN say where. Run it last:  python empty_places.py [folder with .LKS]"""
import os,struct,sys
from pathlib import Path
from PIL import Image
import menus as M, serious as s
import menu_part
from menu_places import *
def main(folder):
    os.makedirs('work',exist_ok=True); L=M.looks(); h=''
    for i,(f,d,t) in enumerate(L): h+=M.box(i*240,0,240,320,f'overflow:hidden;background:{t["bg"]}',M.backgrounds(f,d,t,0)[2])
    im=Image.open(s.shot('empty',h,240*len(L),320)).convert('RGB'); seen={}
    for i,(f,d,t) in enumerate(L):
        which=seen.get(f,0); seen[f]=which+1
        one=im.crop((i*240,0,i*240+240,320)); one.save(M.A+d+'/MENU-GRID-EMPTY.png')
        p=Path(folder)/(f+'.LKS'); b=bytearray(p.read_bytes()); head=struct.unpack_from('<I',b,52)[0]*512 if which else 0
        at=struct.unpack_from('<I',b,head+84)[0]*512; assert b[at:at+4]==b'NKMN' and len(b)%512==0
        entry=at+16+32*2; ground,_=struct.unpack_from('<II',b,entry+12); there=struct.unpack_from('<I',b,entry+28)[0]
        dots=menu_part.to565(one); new=b''.join(dots[480*y:480*y+480]+bytes(32) for y in range(320))
        off=[abs((u>>11)-(v>>11))+abs((u&31)-(v&31)) for y in range(320) for u,v in zip(struct.unpack_from('<240H',b,(ground+y)*512),struct.unpack_from('<240H',new,y*512))]
        gap=[off[y*240+x] for y in range(320) for x in range(240) if not any(a<=x<a+70 and c<=y<c+86 for a,c in map(cell,range(9)))]
        print(f,which,'outside the tiles: worst',max(gap),'dots that differ',sum(v>1 for v in gap))
        if there: b[there*512:there*512+len(new)]=new
        else: struct.pack_into('<I',b,entry+28,len(b)//512); b+=new
        p.write_bytes(b)
main(sys.argv[1] if len(sys.argv)>1 else '../looks')
