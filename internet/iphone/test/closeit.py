import sys; sys.path.insert(0,'/tmp/bt/web/road'); 
exec(open('/tmp/bt/web/road/t_road.py').read().split("T=sys.argv")[0])

def watch(w,secs=30):
    b=w.b; n0=len(b.ops); 
    if not hasattr(w,'cnt'):
        w.cnt=[]; b.u.hook_add(UC_HOOK_CODE,lambda u,*a:w.cnt.append((hex(u.reg_read(UC_ARM_REG_R0)),u.reg_read(UC_ARM_REG_R1))),begin=0x10394C1C,end=0x10394C1C)
    w.cnt.clear()
    for s in range(1,secs+1):
        for i in range(10): w.now+=100; w.step()
        new_=[hex(x) for x in list(b.ops)[n0:]]; n0=len(b.ops); c=w.cnt[:]; w.cnt.clear()
        if new_ or len(c)>2 or s in(1,9,10,11,30): print('   second %d: timers %d %s, radio orders %s, hung up: %s'%(s,len(c),sorted(set(c))[:3],new_,0x406 in b.ops))
def frozen(s): print('  app stands still'); n=s.now; watch(s,30); return True
def go2(name,script):
    print('==',name); p=Phone(NOKIA,{},v=0); p.program=Program(); p.program.phone=p; w=Road(t_pan.APP,LOOK,p,[PC,M],script)
    w.run([]); print('  app closed itself',w.left); watch(w)
go2('red key while connected to the iPhone',[hello,3000,'END'])
go2('app stands still while connected',[hello,3000,frozen,'END'])
go2('red key while calling',[text('Calling the iPhone'),200,'END'])
