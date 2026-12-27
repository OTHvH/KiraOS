src=open('lon.py').read().split("for k in sys.argv[3:]:\n    k,_")[0]
exec(src)
arm=[0]
def sw(u,ad,s,_):
    if arm[0]: v=arm[0]; arm[0]=0; print(' cover event',v); u.reg_write(UC_ARM_REG_R0,v); u.reg_write(UC_ARM_REG_PC,0x103e9288|1)
p.mu.hook_add(unicorn.UC_HOOK_CODE,sw,begin=0x1031d0dc,end=0x1031d0dc)
def key(k): p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False)
def go(n,e,k,t):
    print(n,flush=True); arm[0]=e; key(k); sec(t); print(st()[:75])
go('wake closed',0,'end',2)
go('open',8,'side',2); go('up',0,'up',1); go('shut',9,'side',2); go('open',8,'side',2)
