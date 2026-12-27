from full import *
p=phone(); sy={l.split()[2]:int(l.split()[0],16) for l in open('/tmp/v6/out/syms') if len(l.split())==3}
a=sy['app_area']; d=open('/tmp/v6/card/APPS/IPHONE.APP','rb').read()[2048:]
def en(q):
    m=bytes(q.mu.mem_read(a,len(d))); print('entry, is it iphone',m==d,'lr',hex(q.r(14)),flush=True)
p.hook(a,en); p.hook(sy['run_app']&~1,lambda q:print('run_app',bytes(q.mu.mem_read(q.r(0),24)),flush=True))
p.hook(sy['read_file']&~1,lambda q:print('r',end=''))
p.mu.ctl_flush_tb(); p.press('4',.6)
