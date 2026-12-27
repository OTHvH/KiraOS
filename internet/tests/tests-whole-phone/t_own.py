exec(open('t_in.py').read().split('own=[]')[0])
pc=PC(App()); ask=[]
b.stub(0x102d30dc,lambda r:ask.append(r[1]) or print('ask user') or 0)
exec('def run'+open('t_in.py').read().split('def run')[1].split('# Windows')[0])
S=lambda t:print('**',t,'pointer',hex(b.r(0xF0166A70)),'state',b.r(0xF0021000+0x69,1),'cb',hex(b.r(0xF0021008)),'+10',b.r(0xF0021010))
def con():
    b.addr=PC.MAC[::-1]; b.hev(4,b.addr+b'\x0c\1\x2a'+b'\1'); b.pump(); b.call(0x102ccbbd,0x0b,1); b.hev(3,b'\0\x0b\0'+b.addr+b'\1\0'); run(3); pc.call(num); run()
S('start'); con(); S('asked')
if len(sys.argv)>2: b.call(0x1037fab5,ask[0]); S('accept called'); run(); S('accepted')
pc.hang(); run(); S('pc hung up'); b.hev(5,b'\0\x0b\0\x13'); run(); S('link gone')
pc.gone(); pc.q.clear(); con(); S('second')
