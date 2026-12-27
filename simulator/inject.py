# inject.py in.snap out.snap: the newly built SYSTEM.BIN in place of the one in a snapshot (old names in in.syms)
import sys,os
from boot import *
if __name__=='__main__':
    p=Phone(); p.load(sys.argv[1])
    rd=lambda f:{l.split()[2]:int(l.split()[0],16) for l in open(f) if len(l.split())==3}
    old=rd(sys.argv[1][:-5]+'.syms'); new=rd('/tmp/v6/out/syms'); w=lambda a,*v:p.mu.mem_write(a,struct.pack('<%dI'%len(v),*v))
    L=old['hooks']; keep=[p.m32(L+4*i) for i in range(8)]; keep=[x for x in keep if x and (x&~1)!=(old['key_hook']&~1)]
    b=open('/tmp/v6/out/SYSTEM.BIN','rb').read(); p.mu.mem_write(0xf03d8000,b+b'\0'*(0x17000-len(b)))
    spare=0xf03eef00; w(spare,*keep,0); w(0xf008e47c+106*12+4,spare)          # the phone's own key functions
    w(0xf02a0514,0x0006b5ff,*struct.unpack('<2I',open('/tmp/fw/zimage.bin','rb').read()[0xf02a0518-0xf02650cc:][:8]))
    w(0xf0261bbc,0x46c04778,0xe51ff004,new['catch_show']|1)
    w(new['folder_count'],2); p.mu.mem_write(new['folders'],b'\x01APPS       '); p.save(sys.argv[2])
    print(len(b),hex(new['__end']),[hex(x) for x in keep])
