"""A pretend iPhone with Personal Hotspot: L2CAP, BNEP, ARP, DHCP, DNS and a small web server."""
import struct,random
def cs(b):
    if len(b)&1: b+=b'\0'
    s=sum(struct.unpack('>%dH'%(len(b)//2),b))
    while s>>16: s=(s&0xffff)+(s>>16)
    return ~s&0xffff
class Phone:
    MAC=bytes.fromhex('112233445566'); IP=bytes([172,20,10,1]); YOU=bytes([172,20,10,5])
    def __init__(s,own,pages,psm_ok=1,setup=0,lose=0,compress=1,v=1,ios_bits=1,cut=0,dns_ok=1,mss=1400):
        s.own=own; s.pages=pages; s.q=[]; s.psm_ok=psm_ok; s.setup=setup; s.lose=lose; s.compress=compress; s.v=v; s.scid=None; s.rnd=random.Random(5); s.ident=0x20; s.tcp={}; s.log=[]; s.open=0; s.ios=ios_bits; s.dns_ok=dns_ok; s.mss=mss; s.waiting=[]; s.now=0; s.maxdata=0; s.badsum=0; s.cut=cut
    def p(s,*a):
        t=' '.join(map(str,a)); s.log.append(t)
        if s.v: print('   iPhone:',t)
    def sig(s,code,ident,d): s.q.append((1,struct.pack('<BBH',code,ident,len(d))+d))
    def recv(s,d):
        n,cid=struct.unpack_from('<HH',d); d=d[4:]; assert n==len(d),(n,len(d))
        if cid==1:
            while d:
                c,i,l=struct.unpack_from('<BBH',d); a=d[4:4+l]; d=d[4+l:]; s.signal(c,i,a)
        elif cid==0x41: s.bnep(d)
        else: s.p('data on unknown channel',hex(cid))
    def signal(s,c,i,a):
        if c==2:
            psm,sc=struct.unpack('<HH',a); s.p('asked for service',psm,'channel',hex(sc))
            if psm!=15 or not s.psm_ok: s.sig(3,i,struct.pack('<HHHH',0,sc,2,0)); return
            s.scid=sc; s.sig(3,i,struct.pack('<HHHH',0,sc,1,2)); s.sig(3,i,struct.pack('<HHHH',0x41,sc,0,0)); s.ident+=1; s.sig(4,s.ident,struct.pack('<HHBBH',sc,0,1,2,1691)); s.mine=s.theirs=0
        elif c==4:
            s.p('settings from the Nokia',a.hex()); o=a[4:]; mtu=672
            while o:
                if o[0]==1: mtu=o[2]|o[3]<<8
                o=o[2+o[1]:]
            s.mtu=mtu
            if mtu<1691: s.p('REFUSED: message size',mtu); s.sig(5,i,struct.pack('<HHHBBH',s.scid,0,1,1,2,1691)); return
            s.sig(5,i,struct.pack('<HHH',s.scid,0,0)); s.theirs=1; s.chk()
        elif c==5: s.p('my settings answered',a.hex()); s.mine=1; s.chk()
        elif c==0x0a: t=a[0]|a[1]<<8; s.sig(0x0b,i,a+(b'\0\0'+(b'\x80\x02\0\0' if t==2 else b'\x02'+b'\0'*7)))
        elif c==6: s.p('channel closed by the Nokia'); s.open=0; s.sig(7,i,a)
        else: s.p('signal',c,a.hex())
    def chk(s):
        if s.mine and s.theirs: s.open=1; s.p('channel open')
    def tx(s,d):
        if s.open: s.q.append((s.scid,d))
    def eth(s,dst,typ,pl):
        if s.compress and dst==s.own: h=b'\x02' 
        elif s.compress and dst==b'\xff'*6: h=b'\x04'+dst
        else: h=b'\0'+dst+s.MAC
        s.tx(h+struct.pack('>H',typ)+pl)
    def ip(s,dst,src,proto,pl,mac=None):
        h=struct.pack('>BBHHHBBH4s4s',0x45,0,20+len(pl),1,0x4000,64,proto,0,src,dst); h=h[:10]+struct.pack('>H',cs(h))+h[12:]; s.eth(mac or s.own,0x800,h+pl)
    def udp(s,dst,sp,dp,pl,mac=None,src=None):
        src=src or s.IP; h=struct.pack('>HHHH',sp,dp,8+len(pl),0); c=cs(src+dst+struct.pack('>HH',17,8+len(pl))+h+pl) or 0xffff; s.ip(dst,src,17,h[:6]+struct.pack('>H',c)+pl,mac)
    def bnep(s,d):
        s.maxdata=max(s.maxdata,len(d))
        if d[0]&0x7f==1:
            if d[1]==1:
                s.p('internet service asked for:',d.hex()); assert d.hex()=='01010211161115'; s.tx(b'\x01\x02'+struct.pack('>H',s.setup))
                if not s.setup: s.tx(b'\x01\x03\0\x04\x08\x00\x08\x06')
            else: s.p('control',d.hex())
            return
        assert d[0]==0; dst,src=d[1:7],d[7:13]; assert src==s.own,'wrong own address %s'%src.hex(); t,=struct.unpack_from('>H',d,13); q=d[15:]
        if s.lose and s.rnd.random()<s.lose: s.p('(lost one)'); return
        if t==0x806:
            op,=struct.unpack_from('>H',q,6)
            if op==1 and q[24:28]==s.IP: s.eth(src,0x806,q[:6]+b'\0\2'+s.MAC+s.IP+q[8:18])
            if op==2: s.p('Nokia answered: who has',list(q[14:18]))
            return
        assert t==0x800; hl=(q[0]&15)*4; tl,=struct.unpack_from('>H',q,2); assert cs(q[:hl])==0,'ip sum'; assert tl==len(q),(tl,len(q))
        srcip,dstip,proto=q[12:16],q[16:20],q[9]; u=q[hl:]
        if proto in(6,17): assert cs(srcip+dstip+struct.pack('>HH',proto,len(u))+u)==0,'sum'
        if proto==17:
            sp,dp,l,_=struct.unpack_from('>HHHH',u); b=u[8:]; assert l==len(u)
            if dp==67: s.dhcp(b)
            elif dp==53: s.dnsq(b,srcip,sp,dstip)
        elif proto==6: assert dst==s.MAC; s.tcpin(srcip,dstip,u)
        elif proto==1: s.p('ping answer ok' if cs(u)==0 else 'ping BAD')
    def dhcp(s,b):
        o=b[240:]; op={}
        while o and o[0]!=255:
            if o[0]==0: o=o[1:]; continue
            op[o[0]]=o[2:2+o[1]]; o=o[2+o[1]:]
        k=op[53][0]; s.p('address asked, kind',k); a=b'\x35\x01'+(b'\x02' if k==1 else b'\x05')+b'\x36\x04'+s.IP+b'\x01\x04\xff\xff\xff\xf0\x03\x04'+s.IP+b'\x06\x04'+s.IP+b'\x33\x04\0\1\x51\x80\xff'
        if k==3: assert op[50]==s.YOU and op[54]==s.IP
        r=b'\x02\x01\x06\0'+b[4:8]+b'\0'*8+s.YOU+s.IP+b'\0'*4+b[28:44]+b'\0'*192+b'\x63\x82\x53\x63'+a
        s.udp(s.YOU,67,68,r.ljust(300,b'\0'))
        if k==3: s.eth(b'\xff'*6,0x806,bytes.fromhex('0001080006040001')+s.MAC+s.IP+b'\0'*6+s.YOU)
    def dnsq(s,b,src,sp,dst):
        i=12; n=[]
        while b[i]: n.append(b[i+1:i+1+b[i]].decode()); i+=1+b[i]
        n='.'.join(n); q=b[12:i+5]; s.p('name asked:',n)
        if not s.dns_ok or n not in s.pages: s.udp(src,53,sp,b[:2]+b'\x81\x83\0\1\0\0\0\0\0\0'+q); return
        a=b'\xc0\x0c\0\5\0\1\0\0\0\x20\0\4\1x\xc0\x0c'+b'\xc0\x0c\0\1\0\1\0\0\0\x20\0\4'+bytes([93,184,216,34])
        s.udp(src,53,sp,b[:2]+b'\x81\x80\0\1\0\2\0\0\0\0'+q+a)
        s.ip(src,s.IP,1,(lambda h:h[:2]+struct.pack('>H',cs(h))+h[4:])(b'\x08\0\0\0\0\1\0\1pingpingpingping!'))
    def seg(s,c,fl,pl=b'',seq=None):
        h=struct.pack('>HHIIBBHHH',c.get('dp',80),c['p'],(c['seq'] if seq is None else seq)&0xffffffff,c['ack'],0x50,fl,65535,0,0); src=c['ip']; k=cs(src+s.YOU+struct.pack('>HH',6,20+len(pl))+h+pl); d=h[:16]+struct.pack('>H',k)+h[18:]+pl
        if s.lose and s.rnd.random()<s.lose: s.p('(lost one to the Nokia)'); return
        s.ip(s.YOU,src,6,d)
    def tcpin(s,src,dst,u):
        sp,dp,seq,ack,off,fl,win,_,_=struct.unpack_from('>HHIIBBHHH',u); hl=off>>4<<2; pl=u[hl:]; assert dp==80 or dp==1082 and dst==s.IP,(dp,dst)
        if dp==1082 and fl&2 and not getattr(s,'share',1):
            s.p('sharing is off'); s.seg(dict(p=sp,ip=dst,dp=dp,seq=0,ack=seq+1&0xffffffff),0x14); return
        if fl&2 and dp==1082 and getattr(s,'program',None) and not s.program.call(sp): s.p('the program is not open'); s.seg(dict(p=sp,ip=dst,dp=dp,seq=0,ack=seq+1&0xffffffff),0x14); return
        if fl&2:
            assert u[20:22]==b'\2\4'; m,=struct.unpack_from('>H',u,22); s.p('call to the site, pieces of at most',m); c=s.tcp[sp]=dict(p=sp,dp=dp,ip=dst,seq=0xfffffff0,ack=seq+1&0xffffffff,req=b'',out=b'',una=None,mss=min(m,s.mss),win=win,t=0,fin=0); s.seg(c,0x12); c['seq']+=1; c['una']=c['seq']; return
        c=s.tcp.get(sp)
        if not c: return
        if fl&4: s.p('reset'); s.tcp.pop(sp,None); getattr(s,'program',None) and s.program.gone(sp); return
        c['win']=win
        if c['dp']==1082 and getattr(s,'program',None):
            if fl&1: c['fin']=1
            if pl and seq==c['ack']: c['ack']=seq+len(pl)&0xffffffff; s.program.got(c,pl)
            elif pl: s.seg(c,0x10); 
            a=(ack-c['una'])&0xffffffff
            if fl&16 and 0<a<=len(c['out']): c['una']=c['una']+a&0xffffffff; c['out']=c['out'][a:]; c['t']=s.now; c['sent']=max(0,c.get('sent',0)-a)
            if pl: s.seg(c,0x10,seq=c['una']+c.get('sent',0))
            s.push(c); return
        if pl and seq==c['ack']:
            c['ack']=seq+len(pl)&0xffffffff; c['req']+=pl
            if c['req'].endswith(b'\r\n\r\n'):
                r=c['req'].decode(); s.p('page asked:',r.split('\r\n')[0]); s.reqtext=r; assert r.startswith('GET http://')==(c['dp']==1082),r; host=[l[6:] for l in r.split('\r\n') if l.startswith('Host: ')][0]; c['out']=s.pages[host]; c['t']=s.now
        elif pl: s.seg(c,0x10)
        a=(ack-c['una'])&0xffffffff
        if fl&16 and 0<a<=len(c['out'])+1: c['una']=c['una']+a&0xffffffff; c['out']=c['out'][a:]; c['t']=s.now; c['sent']=max(0,c.get('sent',0)-a)
        if fl&1 and seq+len(pl)&0xffffffff==c['ack']: c['ack']+=1; s.seg(c,0x10,seq=c['una']); s.p('site closed; all sent:',not c['out']); del s.tcp[sp]; return
        s.push(c)
    def push(s,c):
        if s.cut and len(c['req']) : return
        if getattr(s,'frozen',0): return
        while c['out'] and c.get('sent',0)<len(c['out']) and c.get('sent',0)+min(c['mss'],len(c['out'])-c.get('sent',0))<=c['win']:
            k=c.get('sent',0); d=c['out'][k:k+c['mss']]; last=k+len(d)==len(c['out']) and not(c['dp']==1082 and getattr(s,'program',None)); s.seg(c,0x18|last,d,c['una']+k); c['sent']=k+len(d)
    def tick(s,now):
        s.now=now
        for c in list(s.tcp.values()):
            if (c['req'] or c['dp']==1082 and c['out'] and c.get('sent')) and now-c['t']>1000: c['sent']=0; c['t']=now; s.push(c)
    def hang(s): s.open=0; s.sig(6,0x55,struct.pack('<HH',s.scid,0x41))
