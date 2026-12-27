import sys
src=open('/tmp/us/idle.py').read().split("sec(.5)\ndef cl",1)[0]; exec(src)
q=p.m32(0xf008d50c)
def look2(t): print(t,'level',p.mu.mem_read(q+5,1)[0],'mA',list(p.mu.mem_read(0xf00d5aa0,4)),lamps()[:4],flush=True)
press('side',.1,1); look2('lit'); sec(12); look2('dark'); due[0]=9; press('9',.1,1); due[0]=0; sec(8); look2('closed'); due[0]=8; press('side',.1,1); due[0]=0; press('ok',.1,3); look2('opened'); press('end',.1,2); press('down',.1,2); look2('panel'); K.img(p).save('/tmp/us/lv.png')
for i in range(4): press('left',.1,1); look2('left'); 
print(p.bad)
