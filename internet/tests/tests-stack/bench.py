"""Runs the phone's own Bluetooth code (from the link commands upward) against a pretend radio and a pretend iPhone."""
import sys,struct,collections
sys.path[:0]=['/tmp/pylib','/tmp/fw','/tmp/bt/web']
from unicorn import *; from unicorn.arm_const import *
import rf
F=rf.F; STOP=rf.STOP
class Bench(rf.RF):
    def __init__(s,verbose=1):
        u=s.u=Uc(UC_ARCH_ARM,UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_926); s.v=verbose
        fl=bytearray((F('fw.bin')+b'\xff'*0x400000)[:0x400000]); al=F('alice_raw.bin')
        u.mem_map(0x10000000,0x800000); u.mem_write(0x10000000,bytes(fl)); u.mem_write(0x10251200,al)
        u.mem_map(0xF0000000,0x400000); u.mem_write(0xF02650CC,F('zimage.bin')); u.mem_write(0xF025BCD4,F('data.bin'))
        u.mem_map(0x70000000,0x10000); u.mem_write(0x70000000,F('iram_run.bin')); u.mem_map(0xE0000000,0x11000)
        s.ticks=100000; s.brk=0; s.stubbed={}; s.log=[]; s.heap=0xF0010000
        def rd(u,off,n,_): return s.ticks if off==0x104 else 0
        u.mmio_map(0xA0180000,0x1000,rd,None,lambda *a:None,None)
        u.mmio_map(0xA0530000,0x1000,lambda *a:0,None,lambda *a:None,None)
        def inv(u,t,a,n,v,_): print('BAD access %x at pc %x lr %x'%(a,u.reg_read(UC_ARM_REG_PC),u.reg_read(UC_ARM_REG_LR))); return False
        u.hook_add(UC_HOOK_MEM_INVALID,inv)
        for a,f in {0x10393b78:s.trace,0x10395324:s.bad,0x102bbc84:lambda r:0,0x10389340:lambda r:1,0x10034ede:s.alloc,0x10263ce8:lambda r:0,0x1037e954:lambda r:0,0x102a7e34:lambda r:0,0x10387990:lambda r:r[0],0x102646c8:lambda r:0,0x103913a0:lambda r:0,0x10391ef4:lambda r:int(s.ticks/32768*1000/4.615),
            0x102cf1f2&~1:s.ostimer}.items(): s.stub(a,f)
    tps=32768/1000
    def ostimer(s,r): s.log.append('os timer %x %x'%(r[0],r[1])); return 0
    def alloc(s,r): a=s.heap; s.heap+=(r[0]+7)&~7; return a
    def trace(s,r):
        t=bytes(s.u.mem_read(r[0],90)).split(b'\0')[0].decode('latin1'); s.log.append('trace '+t)
    def cmd(s):
        """next command the phone gives its radio"""
        for l in(0xF00DD008,0xF00DD010):
            n=s.r(l)
            if n and n!=l: s.call(0x10393f69,l); return n
    def boot(s):
        s.w(0xF008B1FC,0xF0007000); s.w(0xF008BB78,0xF0007200); s.call(0x1025cc65); s.call(0x10277de1); s.call(0x10277d4d); s.call(0x10391009,0xf00db0d8); s.w(0xF01663A2,1,1); s.call(0x102a7361); s.call(0x1027970d)
        s.w(0xF00DB0D5,5,1); s.w(0xF00DD658,4,1); s.w(0xF01663A2,1,1); s.EV=0xF0008000; s.w(0xF00DB28C,1,1); s.w(0xF00DB168,0); s.call(0x10391009,0xF00DB11C); s.w(0xF00DB164,0); s.log.clear()
    def hev(s,code,data):
        if s.v>1: print('  <- event %02x %s'%(code,data.hex()))
        d=s.EV+0x100; s.u.mem_write(d,data); s.u.mem_write(s.EV+0x40,struct.pack('<BBHI',code,len(data),0,d)); s.w(s.EV+8,s.EV+0x40); s.call(0x1037e451,1,s.EV)
    def timers(s):
        s.call(0x102590d9)
    def pump(s):
        n=0
        while 1:
            c=s.cmd()
            if not c: return n
            n+=1; op=s.r(c+8,2); L=s.r(c+10,1); p=bytes(s.u.mem_read(c+11,L))
            if s.v: print('  -> command %04x %s'%(op,p.hex()))
            s.w(s.EV,0,2); s.w(s.EV+8,c); s.call(0x1037e451,4,s.EV)
            s.radio(op,p)
    def radio(s,op,p):
        cc=lambda d:s.hev(0x0e,b'\x01'+struct.pack('<H',op)+d); cs=lambda:s.hev(0x0f,b'\0\x01'+struct.pack('<H',op))
        H=struct.pack('<H',0x0b)
        if op==0x0405: cs(); s.addr=p[:6]; s.call(0x102ccbbd,0x0b,1); s.hev(3,b'\0'+H+p[:6]+b'\1\0')
        elif op==0x0411: cs(); s.hev(0x17,s.addr)
        elif op==0x040b: cc(b'\0'+p[:6]); s.hev(6,b'\0'+H)
        elif op==0x040c: cc(b'\0'+p[:6]); s.hev(0x31,p[:6])
        elif op==0x0413: cs(); s.hev(8,b'\0'+H+b'\1')
        elif op==0x041b: cs(); s.hev(0x0b,b'\0'+H+b'\xff\xff\x8f\xfe\x9b\xff\x59\x87')
        elif op==0x041c: cs(); s.hev(0x23,b'\0'+H+b'\1\1'+b'\0'*8)
        elif op==0x0419: cs(); s.hev(7,b'\0'+p[:6]+b'iPhone'.ljust(248,b'\0'))
        elif op==0x041d: cs(); s.hev(0x0c,b'\0'+H+b'\x07\x0f\0\0\0')
        elif op==0x0406: cs(); s.hev(5,b'\0'+H+b'\x16')
        elif op==0x0809: cc(b'\0'+H+b'\1')
        elif op>>10==1 or op in(0x0801,0x0803,0x0804,0x0805,0x0807,0x080b): cs()
        else: cc(b'\0'+H+b'\0'*8)
    def acl_out(s):
        """one packet for the air, or None"""
        s.w(s.EV,0x0b,2); s.w(s.EV+2,0x0b,2); s.w(s.EV+4,0); s.w(s.EV+8,0); s.call(0x1037e451,5,s.EV); p=s.r(s.EV+8)
        if not p: return None
        h=s.r(p+0x23,1); d=bytes(s.u.mem_read(p+0x32-h,h))+bytes(s.u.mem_read(s.r(p+8),s.r(p+12,2)) if s.r(p+12,2) else b'')
        if s.r(p+14,1)&4: d+=bytes(s.u.mem_read(s.r(p+0x18),s.r(p+0x1c,2)))
        s.w(s.EV,0,2); s.w(s.EV+2,0x0b,2); s.w(s.EV+8,p); s.call(0x1037e451,3,s.EV)
        return d
    def acl_in(s,cid,d):
        d=struct.pack('<HH',len(d),cid)+d; f=0x2000
        while d:
            k=d[:339]; d=d[339:]; a=s.EV+0x400; s.u.mem_write(a,k); s.u.mem_write(s.EV+0x60,struct.pack('<IIHHI I',0,0,len(k),0,a,0))
            s.w(s.EV+2,0x0b|f,2); s.w(s.EV+8,s.EV+0x60); f=0x1000; s.call(0x1037e451,2,s.EV)
if __name__=='__main__':
    b=Bench(2); b.boot(); [b.w(0xF01663B8+4*i,0xF0007400) for i in range(8)]; b.u.mem_write(0xF0009000,b'\0'*64+bytes.fromhex('665544332211'))
    b.stub(0xF0009100,lambda r:print('  link callback',[hex(x) for x in r],bytes(b.u.mem_read(r[0],24)).hex()) or 0); b.w(0xF0009008,0xF0009101); b.w(0xF000900c,0xffffffff)
    print('create link',b.call(0x10390965,0xF0009000,0xF0009040,0,0xF0009050)); 
    for i in range(8):
        b.ticks+=32768; b.timers(); b.pump(); d=b.r(0xF0009050); print(i,hex(d),'state',b.r(d+0xda,1),b.log[-4:]); b.log.clear()
