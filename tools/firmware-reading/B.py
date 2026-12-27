import sys,struct
from capstone import *
b=open('/tmp/fw/bl1.bin','rb').read(); B=0x70006600
def d(a,n,m):
    md=Cs(CS_ARCH_ARM,CS_MODE_THUMB if m=='t' else CS_MODE_ARM); md.skipdata=True; o=[]
    for i in md.disasm(b[a-B:a-B+n],a):
        x=''
        if 'pc, #' in i.op_str and i.mnemonic.startswith('ldr'):
            k=int(i.op_str.split('#')[1].rstrip(']'),0); p=((i.address+4)&~3)+k if m=='t' else i.address+8+k
            if 0<=p-B<len(b)-3: x=' ; =%08x'%struct.unpack('<I',b[p-B:p-B+4])
        o.append('%-50s'%('%08x %-6s %s%s'%(i.address,i.mnemonic,i.op_str,x)))
    for j in range(0,len(o),3): print(''.join(o[j:j+3]))
for x in sys.argv[1:]:
    q=x.split(','); print('==',q[0]); d(int(q[0],16),int(q[1]),q[2] if len(q)>2 else 't')
