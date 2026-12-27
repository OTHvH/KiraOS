import struct,sys
from capstone import *
A=open('/tmp/fw/alice_raw.bin','rb').read(); F=open('/tmp/fw/fw.bin','rb').read(); Z=open('/tmp/fw/zimage.bin','rb').read(); D=open('/tmp/fw/data.bin','rb').read(); I=open('/tmp/fw/iram_run.bin','rb').read()
def rd(a,n):
    for b,B in((A,0x10251200),(F,0x10000000),(Z,0xf02650cc),(D,0xf025bcd4),(I,0x70000000)):
        if B<=a<B+len(b): return b[a-B:a-B+n]
    return b''
def u32(a):
    d=rd(a,4); return struct.unpack('<I',d)[0] if len(d)==4 else 0
def ven(a): # arm veneer
    d=rd(a,8)
    if len(d)==8 and d[:4]==b'\x04\xf0\x1f\xe5': return u32(a+4)
def dis(a,n,m='t'):
    a&=~1; end=a+n; md=Cs(CS_ARCH_ARM,CS_MODE_THUMB if m=='t' else CS_MODE_ARM); md.skipdata=True
    for i in md.disasm(rd(a,n),a):
        x=''
        if i.mnemonic.startswith('ldr') and 'pc, #' in i.op_str:
            o=int(i.op_str.split('#')[1].rstrip(']'),0); x=' ; =%08x'%u32(((i.address+4)&~3)+o if m=='t' else i.address+8+o)
        if i.mnemonic in('bl','blx','b','b.w','beq') and '#' in i.op_str:
            v=ven(int(i.op_str.strip('#'),0)); 
            if v: x=' ; ->%08x'%v
        print('%08x %-6s %s%s'%(i.address,i.mnemonic,i.op_str,x))
if __name__=='__main__':
    for s in sys.argv[1:]:
        s=s.split(','); print('==',s[0]); dis(int(s[0],16),int(s[1],0) if len(s)>1 else 0x60,s[2] if len(s)>2 else 't')
