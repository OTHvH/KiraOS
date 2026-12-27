# A pretend phone for bttest: OBEX file transfer over TCP. Usage: pretend_phone.py PORT
import socket,struct,sys
tree={'':({'Phone':0,'Memory card':0},{}),'Memory card':({'Photos':0,'APPS':0},{'a&b.jpg':b'x'}),'Phone':({},{}),'Memory card/APPS':({'BOOKS':0},{'HOME.APP':b'1'*50})}
L=socket.socket(); L.setsockopt(1,2,1); L.bind(('127.0.0.1',int(sys.argv[1]))); L.listen(1); c,_=L.accept()
def rd(n):
    b=b''
    while len(b)<n:
        x=c.recv(n-len(b))
        if not x: sys.exit('closed')
        b+=x
    return b
def rep(code,b=b''): c.sendall(bytes([code])+struct.pack('>H',len(b)+3)+b)
def heads(b):
    o={}
    while b:
        h=b[0]
        n=struct.unpack('>H',b[1:3])[0] if h>>6<2 else (2 if h>>6==2 else 5); o[h]=b[3 if h>>6<2 else 1:n]; b=b[n:]
    return o
nm=lambda h:h[1].decode('utf-16be').rstrip('\0') if 1 in h else None
cwd=[]; MAX=1024; put=None; get=None
while 1:
    code,n=struct.unpack('>BH',rd(3)); b=rd(n-3); assert n<=MAX or code==0x80
    if code==0x80: assert heads(b[4:])[0x46].hex().startswith('f9ec7bc4'); rep(0xa0,b'\x10\0'+struct.pack('>H',MAX)+b'\xcb\0\0\0\x07'); continue
    h=heads(b[2:] if code==0x85 else b); assert h.get(0xcb)==b'\0\0\0\x07',(hex(code),h)
    d=tree['/'.join(cwd)]
    if code==0x81: rep(0xa0); print('bye; left on card:',list(tree['Memory card/APPS'][1])); break
    if code==0x85:
        x=nm(h)
        if x=='': cwd=[]; rep(0xa0)
        elif x in d[0]: cwd.append(x); rep(0xa0); tree.setdefault('/'.join(cwd),({},{}))
        else: rep(0xc4)
    elif code in(2,0x82):
        if put is None and code==0x82 and 0x49 not in h: del d[1][nm(h)]; print('deleted',nm(h)); rep(0xa0); continue
        if put is None: put=[nm(h),b'']
        put[1]+=h.get(0x48,b'')+h.get(0x49,b'')
        if code==0x82: d[1][put[0]]=put[1]; print('stored',put[0],len(put[1])); put=None; rep(0xa0)
        else: rep(0x90)
    elif code==0x83:
        if get is None:
            get=('<?xml version="1.0"?><folder-listing><parent-folder/>'+''.join('<folder name="%s" size="0"/>'%x for x in d[0])+''.join('<file name="%s" size="%d"/>'%(x.replace('&','&amp;'),len(y)) for x,y in d[1].items())+'</folder-listing>').encode() if 0x42 in h else d[1][nm(h)]
        p,get=get[:MAX-6],get[MAX-6:]
        if get: rep(0x90,b'\x48'+struct.pack('>H',len(p)+3)+p)
        else: get=None; rep(0xa0,b'\x49'+struct.pack('>H',len(p)+3)+p)
