from T import *
from callers import scan
import collections
opens=[a for a,t,k in scan([0x10036034]) if k!='word']; closes={a for a,t,k in scan([0x1003603e]) if k!='word'}
print(len(opens),len(closes))
C=collections.Counter(); ex=collections.defaultdict(list)
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB); md.skipdata=True
for o in opens:
    seen=set()
    for i in md.disasm(rd(o+4,260),o+4):
        if i.address in closes: break
        if i.mnemonic in('bl','blx') and i.op_str[0]=='#':
            t=int(i.op_str[1:],0); v=ven(t); t=v or t
            if t not in seen: seen.add(t); C[t]+=1; ex[t].append(i.address)
for t,n in C.most_common(22): print('%x'%t,n,['%x'%x for x in ex[t][:4]])
