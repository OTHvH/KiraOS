"""Runs the phone's own RFCOMM code on its own: the layer below (L2CAP) and timers are stand-ins."""
import sys,struct,collections
sys.path[:0]=['/tmp/pylib','/tmp/fw']
from unicorn import *; from unicorn.arm_const import *
R0=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
F=lambda n:open('/tmp/fw/'+n,'rb').read()
STOP=0xE0000100; STK=0xE0010000
class RF:
    def __init__(s):
        u=s.u=Uc(UC_ARCH_ARM,UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_926)
        fl=bytearray((F('fw.bin')+b'\xff'*0x400000)[:0x400000]); al=F('alice_raw.bin')
        u.mem_map(0x10000000,0x800000); u.mem_write(0x10000000,bytes(fl)); u.mem_write(0x10251200,al)
        u.mem_map(0xF0000000,0x400000); u.mem_write(0xF02650CC,F('zimage.bin')); u.mem_write(0xF025BCD4,F('data.bin'))
        u.mem_map(0x70000000,0x10000); u.mem_write(0x70000000,F('iram_run.bin')); u.mem_map(0xE0000000,0x11000)
        def inv(u,t,a,n,v,_): print('BAD access %x at pc %x lr %x'%(a,u.reg_read(UC_ARM_REG_PC),u.reg_read(UC_ARM_REG_LR))); return False
        u.hook_add(UC_HOOK_MEM_INVALID,inv)
        s.out=[]; s.log=[]; s.pend=collections.deque(); s.heap=0xF0010000; s.t=1000
        for a,f in {0x10355f2c:lambda r:0,0x103535dc:lambda r:2,0x10360ad4:s.disc,0x1036721c:lambda r:672,0x10394c1c:lambda r:0,0x10392088:lambda r:0,
                    0x103891e0:s.sec,0x1037606c:lambda r:0,0x10393b78:s.trace,0x10395324:s.bad,0x103786ac:lambda r:s.log.append('orig: link release') or 0}.items(): s.stub(a,f)
    def stub(s,a,f):
        def h(u,ad,n,_):
            r=[u.reg_read(x) for x in R0]; v=f(r); lr=u.reg_read(UC_ARM_REG_LR); u.reg_write(UC_ARM_REG_R0,(v or 0)&0xffffffff); u.reg_write(UC_ARM_REG_PC,lr)
        s.u.hook_add(UC_HOOK_CODE,h,begin=a,end=a)
    def bad(s,r): raise RuntimeError('phone assert, called from %x'%s.u.reg_read(UC_ARM_REG_LR))
    def disc(s,r): s.log.append('L2CAP disconnect'); return 2
    def sec(s,r): s.log.append('security check'); return 0
    def trace(s,r):
        t=bytes(s.u.mem_read(r[0],90)).split(b'\0')[0].decode('latin1'); s.log.append(t%tuple(r[1:1+t.count('%')]) if t.count('%')<=3 and '%s' not in t else t)
    def r(s,a,n=4): return int.from_bytes(s.u.mem_read(a,n),'little')
    def w(s,a,v,n=4): s.u.mem_write(a,(v&(1<<8*n)-1).to_bytes(n,'little'))
    def call(s,a,*args,limit=3000000):
        u=s.u; u.reg_write(UC_ARM_REG_SP,STK)
        for i,x in enumerate(args): u.reg_write(R0[i],x)
        u.reg_write(UC_ARM_REG_LR,STOP); u.reg_write(UC_ARM_REG_CPSR,0xD3|(0x20 if a&1 else 0))
        u.emu_start(a,STOP,count=limit)
        if u.reg_read(UC_ARM_REG_PC)!=STOP: raise RuntimeError('did not come back, pc %x'%u.reg_read(UC_ARM_REG_PC))
        return u.reg_read(UC_ARM_REG_R0)
