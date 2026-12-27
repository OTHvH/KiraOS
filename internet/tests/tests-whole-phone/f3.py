exec(open('f1.py').read().split('try:')[0])
def call_in(): 
    def go():
        s.hev(4,Win.MAC[::-1]+b'\x0c\1\x2a\1')
    s.todo=go
# PC calls while Browser is open; the phone knows only an iPhone that is away
s.devices=[IPH,Win.MAC]; o=s.idle
def idle():
    o()
    if getattr(s,'todo',0) and not s.soon: f=s.todo; s.todo=None; f()
s.idle=idle
try:
    pc.listen=set(); p.press('3',4); call_in(); 
    for i in range(20):
        p.sec(.3)
        if s.acl: break
    p.sec(.5); pc.call(s.r(0xF0166A66,1)) if s.acl else 0; p.sec(3); p.ims.append(K.img(p)); print('hello',g.hellos); g.quit(pc); p.sec(3); print('closed',g.downs); p.press('end',2)
finally: p.out('/tmp/bt/f3.png')
