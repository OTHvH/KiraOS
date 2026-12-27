src=open('/tmp/bt/win/g1.py').read(); exec(src.split("p=phone();")[0])
snap,way=sys.argv[1:3]
sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
def raws(x,y,w,h,c): return b'R'+struct.pack('<4H',x,y,w,h)+b''.join(b'\xf0'+struct.pack('<H',c+i//w) for i in range(w*h))
def cmd(x):
    for i in range(0,len(x),900): d=x[i:i+900]; g.sent+=len(d); pc.send(b'\1'+struct.pack('<H',len(d))+d); p.sec(.15)
p=phone(snap); g=P2(); pc=Win(g,listen=(23,),v=0); s=Full(p,pc,[Win.MAC]); p.mu.ctl_flush_tb()
B=p.m32(0xf008b1fc); p.mu.mem_write(B+0x18,b'\1'); p.mu.mem_write(0xf00db0d8,struct.pack('<II',0xf00db0d8,0xf00db0d8))
arm=[0]
def inj(u,ad,z,_):
    r=u.reg_read(UC_ARM_REG_R0)
    if arm[0] and u.mem_read(r,1)==b'\x24' and u.mem_read(r+9,1)[0]==1:
        v=arm[0]; arm[0]=0; print('cover',v,flush=True); u.mem_write(0x700065f0,bytes([1,0,8,0,v,0,0,0])); u.reg_write(UC_ARM_REG_R0,0x700065f0); u.reg_write(UC_ARM_REG_PC,0x103056dd)
p.mu.hook_add(UC_HOOK_CODE,inj,begin=0x1031d0dc,end=0x1031d0dc)
p.mu.hook_add(UC_HOOK_CODE,lambda u,a,z,_:u.reg_write(UC_ARM_REG_PC,0x1001548f),begin=0x1001548a,end=0x1001548a)
p.mu.hook_add(UC_HOOK_CODE,lambda u,a,z,_:u.reg_read(UC_ARM_REG_R0)!=0x700065f0 and u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR)),begin=0x103056dc,end=0x103056dc); p.mu.ctl_flush_tb()
def big():
    a=p.m32(0xF00D8F6C); n=0; tot=[]
    while a and p.m32(a)==0xCACACACA and n<50: tot.append(p.m32(a+8)); a=p.m32(a+4); n+=1
    return tot
st=lambda:(p.mu.mem_read(sy['holds'],1)[0],p.m32(sy['in_front']),hex(p.m32(0xf010a5cc)),big())
print('before',st())
try:
    if len(sys.argv)<4: p.mu.mem_write(sy['home_state']+2*58,b'\2\0')   # a PIN is set
    p.press('3',7); print('hellos',g.hellos,st())
    for i in range(30):
        g.more(pc); p.sec(.1)
        if not g.todo: break
    cmd(b'F\1'); 
    for y in range(0,320,80): cmd(raws(0,y,240,1,0x001f+y*20))
    cmd(raws(20,100,60,60,0xf800)+b'E'); p.sec(1); p.ims.append(K.img(p)); print('sideways',st())
    p.mu.mem_write(sy['used_at'],struct.pack('<i',struct.unpack('<i',p.mu.mem_read(sy['used_at'],4))[0]-45)); p.press('up',1.5); print('45 minutes later, a key:',st())
    p.press('volup' if 'volup' in K.KN else 'vup',1)
    if way=='red': p.press('end',5); print('red key',st(),'closed',g.downs); p.press('ok',2); print(st())
    if way=='lock':
        p.press('end',5); p.press('end',1); p.key(K.KN['end'],True); p.sec(1.5); p.key(K.KN['end'],False); p.sec(1.5); p.press('ok',2); print('lock',st()); p.press('ok',2); print(st())
    if way=='flip':
        arm[0]=9; p.press('9',5); print('closed',st(),'link closed',g.downs); arm[0]=8; p.press('side',2); print('open',st()); p.press('ok',3); print(st(),'cover',p.mu.mem_read(0xf0149fa8,1),'dark',p.mu.mem_read(0xf010ee48,1)); p.press('ok',4); print(st(),'hellos',g.hellos); p.press('side',2); p.press('ok',4); print(st())
    if way=='pc': g.quit(pc); p.sec(3); print('PC ends it',st(),g.downs); p.press('3',7); print('again',g.hellos,st())
finally: p.out('/tmp/bt/side90%s%s.png'%(way,sys.argv[3] if len(sys.argv)>3 else ''))
