exec(open('rc.py').read().split("for k in sys.argv[3:]:")[0])
last={}
def io(u,acc,a,sz,v,_):
    if a==0xa0700c20 and last.get(a)!=v: last[a]=v; print('   LAMP',hex(v&0xffff),flush=True)
p.mu.hook_add(unicorn.UC_HOOK_MEM_WRITE,io,begin=0xa0700c20,end=0xa0700c23)
def rr(u,ad,s,_):
    if u.reg_read(UC_ARM_REG_R0)==0: print('  level',u.reg_read(UC_ARM_REG_R1))
p.mu.hook_add(unicorn.UC_HOOK_CODE,rr,begin=0x1003279c,end=0x1003279c)
for k in sys.argv[3:]:
    k,_,t=k.partition(','); print(k,flush=True)
    if k!='wait': p.key(K.KN[k],True); sec(.12); p.key(K.KN[k],False)
    sec(float(t or .4)); print(st()[:60])
