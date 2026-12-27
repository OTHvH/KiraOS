s=open('/tmp/b/sysrun.py').read()
s=s.replace("    print('patch'","""    od=p.draw; LG=collections.deque(maxlen=26); owr=p.wr; oag=[]
    def wr(a,sz,v):
        if a in(0xa0450f80,0xa0450f90): LG.append((hex(a)[-2:],hex(v),hex(p.r(15)),hex(p.r(14)),round(p.us/1e6,3)))
        return owr(a,sz,v)
    p.wr=wr
    owr1=p.wr1
    def wr1(a,sz,v):
        if a in(0xa0450f80,0xa0450f90) and p.again: LG.append(('AGAIN',p.again,hex(a),hex(v),hex(p.r(15))))
        return owr1(a,sz,v)
    p.wr1=wr1
    def dd():
        g=lambda a:p.regs.get(0xa0450000+a,0)
        if g(0x8c)&0xfff==0xf90:
            c=p.lc[0]; od(); y=[v[6] for k,v in p.lay.items() if k==(0,0)][0]
            if -y!=c[1]: print('BADY',c[:7],y); print(*LG,sep='\\n'); LG.clear()
        else: od()
    p.draw=dd
    print('patch'""",1)
exec(compile(s,'s','exec'))
