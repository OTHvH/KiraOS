from boot import *
import keys as K,collections
p=Phone(); p.dsp(); p.load('/tmp/us/closed.snap'); p.down.clear(); K.sdattach(p)
c=collections.Counter(); why=collections.Counter()
for a in(0x700082a6,0x7000906a,0x700090f6,0x700090be,0x7000832e,0x700082ec,0x70008340,0x700090f2): p.hook(a,lambda q,a=a:c.update([hex(a)]))
def cb(q):
    if q.r(15)&~1==0x700083e8: q.w(15,0x700083e5); why[(hex(q.m32(0x7000a418)),hex(q.m32(0x7000a510)),hex(q.m32(0x7000a518)))]+=1
p.mu.ctl_flush_tb()
def show(t): print(t,'counter',p.m32(0x7000a408),dict(c),why.most_common(3),p.bad); c.clear(); why.clear()
p.rh[0xa01f0020]=lambda a:50
p.run(3,cb=cb); show('as it is')
p.hook(0x10015494,lambda q:q.ret(0)); p.mu.ctl_flush_tb(); p.mu.mem_write(0x7000a418,b'\0'*8); p.mu.mem_write(0x7000a424,struct.pack('<I',793)); p.run(3,cb=cb); show('nothing keeps it awake')
