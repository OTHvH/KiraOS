"""Runs an app file's code on a simulated ARM with stand-ins for the menu's functions."""
import struct,sys
from unicorn import *; from unicorn.arm_const import *
from PIL import Image
BASE=0x50000000; NK=0x20000000; HK=0x30000000; ST=0x60002000; TOP=0x50005000
NAMES='screen box text centred number window pixel mix cover wait key wait_key held forget_keys random find read load save row ms minutes DATE skip put width LOOK tick CLIP list set_look look_read look_parts home load_at save_at phone set mic'.split()
KEY=dict(UP=0,RIGHT=1,DOWN=2,LEFT=3,OK=4,LS=5,RS=6,MENU=7,BACK=8,CALL=9,END=10,STAR=26,HASH=27,**{str(i):16+i for i in range(10)})
class Emu:
  def __init__(s,binf,mem,fs,keys,look='/tmp/KiraOS/card/APPS/LOOKS/DUSK.LKS',slots=None,version=4,count=0,fast=0):
    s.fast=fast
    s.u=u=Uc(UC_ARCH_ARM,UC_MODE_THUMB); code=open(binf,'rb').read(); assert mem<=0x5000
    u.mem_map(BASE,0x6000); u.mem_map(ST-0x2000,0x2000); u.mem_map(NK,0x2000); u.mem_map(HK,0x1000)
    u.mem_write(BASE,code+b'\0'*(mem-len(code))); s.end=BASE+mem
    u.mem_write(BASE+mem,b'\xA5'*(TOP-BASE-mem)); s.down=None; s.until=0; s.voice=[]; s.recs=0; s.on=0; s.bad=0
    s.fs=fs; s.keys=list(keys); s.slots=slots if slots is not None else {}; s.rec={}; s.t=0; s.reads=0; s.ins=0; s.im=Image.new('RGB',(240,320)); s.shots={}
    s.look=open(look,'rb').read(); cols=struct.unpack_from('<8H',s.look,20); s.fo=struct.unpack_from('<2I',s.look,36)
    u.mem_write(NK+0x400,struct.pack('<8H',*cols)); p=struct.pack('<II',version,NK+0x500)
    for i,n in enumerate(NAMES): p+=struct.pack('<I',{'DATE':NK+0x600,'LOOK':NK+0x400,'CLIP':NK+0x700}.get(n,HK+i*4+1))
    u.mem_write(NK,p); u.hook_add(UC_HOOK_CODE,s.call,begin=HK,end=HK+0xfff); s.lowsp=ST
    if count: u.hook_add(UC_HOOK_BLOCK,s.blk)
    s.log=[]
  def blk(s,u,a,sz,_): s.ins+=sz//2; s.lowsp=min(s.lowsp,u.reg_read(UC_ARM_REG_SP))
  def cs(s,a): 
    b=bytearray()
    while (c:=s.u.mem_read(a,1)[0]): b.append(c); a+=1
    return b.decode('latin1')
  def font(s,f): o=s.fo[f]*512; return s.look[o],s.look[o+4:o+99],o
  def rgb(s,c): return ((c>>11&31)*255//31,(c>>5&63)*255//63,(c&31)*255//31)
  def wid(s,f,t): return sum(s.font(f)[1][ord(c)-32] for c in t)
  def draw(s,f,x,y,t,c,b):
    key=(f,t,c,b)
    G=s.__dict__.setdefault('glyphs',{})
    if x>=0 and y>=0 and not s.fast:
      w=s.wid(f,t); h=s.font(f)[0]
      if x+w<=240 and y+h<=320 and w:
        if key not in G: G[key]=s.render(f,t,c,b)
        s.im.paste(G[key],(x,y)); return x+w
    return s.draw0(f,x,y,t,c,b)
  def render(s,f,t,c,b):
    im=s.im; s.im=Image.new('RGB',(240,320)); s.draw0(f,0,0,t,c,b); r=s.im.crop((0,0,s.wid(f,t),s.font(f)[0])); s.im=im; return r
  def draw0(s,f,x,y,t,c,b):
    if s.fast: return x+s.wid(f,t)
    h,W,o=s.font(f); C,B=s.rgb(c),s.rgb(b)
    for ch in t:
      k=ord(ch)-32; w=W[k]; g=s.look[o+512*(k+1):]; rb=(w+1)//2
      for j in range(h):
        for i in range(w):
          v=g[j*rb+i//2]; v=v&15 if i&1 else v>>4
          if x+i<240 and y+j<320: s.im.putpixel((x+i,y+j),tuple((B[q]*(15-v)+C[q]*v)//15 for q in range(3)))
          else: s.log.append('text outside %r %d %d'%(t,x+i,y+j)) if v else None
      x+=w
    return x
  stop=0
  def call(s,*a):
    try: s.call2(*a)
    except StopIteration: s.stop=1; s.u.emu_stop()
    except Exception as e: s.err=e; s.u.emu_stop(); raise
  def call2(s,u,addr,size,_):
    s.lowsp=min(s.lowsp,u.reg_read(UC_ARM_REG_SP)); R=lambda i:u.reg_read(UC_ARM_REG_R0+i); sp=u.reg_read(UC_ARM_REG_SP); A=lambda i:R(i) if i<4 else struct.unpack('<I',u.mem_read(sp+4*(i-4),4))[0]
    n=NAMES[(addr-HK)//4]; r=0; sg=lambda v:v-(1<<32) if v>>31 else v
    if n=='box': 
      x,y,w,h=[A(i) for i in range(4)]
      if x+w>240 or y+h>320: s.log.append('box outside %s'%((x,y,w,h),))
      if not s.fast: s.im.paste(s.rgb(A(5)&65535),(x,y,x+w,y+h))
    elif n=='put': r=s.draw(A(0),A(1),A(2),s.cs(A(3)),A(4)&65535,A(5)&65535)
    elif n=='width': r=s.wid(A(0),s.cs(A(1)))
    elif n=='number': s.draw(1,A(0),A(1)-2,str(A(3)).rjust(A(4)),A(6)&65535,A(7)&65535)
    elif n=='wait': s.t+=A(0)
    elif n=='ms': r=s.t
    elif n in('wait_key','phone'):
      r=s.nextkey(n=='phone')
    elif n=='key': r=-1 
    elif n=='held':
      r=1<<s.down if s.down is not None and s.t<s.until else 0
    elif n=='mic':
      w=A(0); r=0
      if w==1: s.on=1; r=0 if s.bad else 1; s.on=r
      elif w==0 and s.on:
        s.shots.setdefault('rec',s.im.copy())
        s.on=0; r=1; s.recs+=1; s.fs=[x for x in s.fs if x['name']!='VOICE']; d=s.voice.pop(0) if s.voice else b''
        s.fs.insert(0,dict(id=900+s.recs,name='VOICE',ext='WAV',size=len(d),data=d,dir='',**{'in':0}))
      elif w==2: r=s.on
    elif n=='list':
      f,fol,ext,ix=A(0),A(1),A(2),A(3); e=s.cs(ext) if ext else None; L=[x for x in s.fs if x['in']==fol and x['ext']==e]
      if sg(ix)<len(L): x=L[ix]; u.mem_write(f,struct.pack('<IIII9s',x['id'],0,x['size'],x['size'],x['name'].ljust(8).encode())); r=1
    elif n=='read':
      c,sec,left,size=struct.unpack('<IIII',u.mem_read(A(0),16)); x=[q for q in s.fs if q['id']==c][0]; d=x['data'][sec*512:sec*512+512]; s.reads+=1
      if left: u.mem_write(A(1),bytes(d).ljust(512,b'\xEE')); u.mem_write(A(0)+4,struct.pack('<II',sec+1,max(0,left-512))); r=1
    elif n=='find':
      f,d,ext,ix=A(0),A(1),A(2),A(3); d=s.cs(d) if d else ''; L=[x for x in s.fs if x.get('dir')==d and x['ext']==s.cs(ext)]
      if ix<len(L): x=L[ix]; u.mem_write(f,struct.pack('<IIII9s',x['id'],0,x['size'],x['size'],x['name'].ljust(8).encode())); r=1
    elif n=='skip':
      c,sec,left,size=struct.unpack('<IIII',u.mem_read(A(0),16)); k=A(1); u.mem_write(A(0)+4,struct.pack('<II',sec+k,max(0,left-512*k))); s.reads+=1
    elif n in('load','load_at'):
      a=1 if n=='load_at' else 0; D=s.slots if a else s.rec; k=A(0) if a else 0; s.reads+=1; d=D.get(k)
      if a and k>=256: r=0
      elif d is None and a and s.slots is not None and A(2)<=484: u.mem_write(A(1),b'\0'*A(2)); r=1
      elif d is not None and len(d)==A(1+a): u.mem_write(A(a),d); r=1
    elif n in('save','save_at'):
      a=1 if n=='save_at' else 0; D=s.slots if a else s.rec; assert A(1+a)<=484; D[A(0) if a else 0]=bytes(u.mem_read(A(a),A(1+a))); r=1
    elif n in('forget_keys','tick','window','pixel'): pass
    else: raise Exception(n)
    u.reg_write(UC_ARM_REG_R0,r&0xffffffff); u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
  def nextkey(s,once):
      while True:
        if not s.keys: raise StopIteration
        k=s.keys.pop(0)
        if k.startswith('snap:'): s.shots[k[5:]]=s.im.copy(); continue
        if k.startswith('do:'): eval(k[3:],{'s':s}); continue
        if k=='PAUSE': s.t+=1500; continue
        if k=='IDLE':
          s.t+=1000
          if once: return -1
          continue
        break
      hold=0
      if ',' in k: k,hold=k.split(','); hold=int(hold)
      s.t+=200; s.down=KEY[k]; s.until=s.t+(hold or 80); return KEY[k]
  def clip(s): return s.cs(NK+0x700)
  def run(s):
    u=s.u; u.reg_write(UC_ARM_REG_SP,ST); u.reg_write(UC_ARM_REG_R0,NK); u.reg_write(UC_ARM_REG_LR,HK+0xf01)
    u.emu_start(BASE|1,HK+0xf00)
    if s.stop: s.stop=0
    
    if s.end<TOP: assert set(u.mem_read(s.end,TOP-s.end))=={0xA5},'wrote past its memory'
    return s
