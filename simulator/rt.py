import sys; sys.path.insert(0,'/tmp/b')
s=open('/tmp/t/tim.py').read().replace("p.hook(0x100176c8,al)","p.hook(0x1030efc4,lambda q:print('  alarms again'))\nprint('stamp',bytes(p.mu.mem_read(SY['pc_clock'],20)))").replace("def stk(q):","SY={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}\ndef stk(q):",1)
exec(compile(s,'x','exec'))
