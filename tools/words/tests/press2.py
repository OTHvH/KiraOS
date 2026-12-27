import sys,struct; sys.argv=['x',sys.argv[1]]
from make_next import *
L={'EN':0,'FR':1,'IT':2}[LANG]; K={c:d for d,l in zip('23456789','abc def ghi jkl mno pqrs tuv wxyz'.split()) for c in l}
D=open('/root/w/app/new/%s.DIC'%LANG,'rb').read(); good=set()
for l in open('/root/w/%s50k.txt'%LANG.lower(),encoding='utf8'):
    w=plain(l.split()[0])
    if len(w)<16 and re.fullmatch(r"[a-z'-]+",w): good.add(w)
src=[l.rstrip('\n').split('\t')[L] for l in open('fr/fra-eng/fra.txt',encoding='utf8')] if L<2 else list(open('cv_sentence-collector.txt'))+list(open('it_wiki.it.txt'))[::12]
tr=[l for i,l in enumerate(src) if i%50!=7]; s=set(tr); te=[l for i,l in enumerate(src) if i%50==7 and l not in s][:250]
T=table(count(tr,good)); old=new=n=0; tap=0
def rec(r): return struct.unpack_from('<8I',D,512+r*128),[D[512+r*128+32+i*16:][:16].split(b'\0')[0].decode().lower() for i in range(6)]
pos={c:l.index(c)+1 for l in 'abc def ghi jkl mno pqrs tuv wxyz'.split() for c in l}
for l in te:
    for w in parts(l):
        for i,x in enumerate(w):
            k=''.join(K.get(c,'') for c in x); P=[y.lower() for y in look(T,w[:i])][:8]
            best=[P.index(x)+1 if x in P and i else 99,99]; r=0
            for j,d in enumerate(k):
                r=rec(r)[0][int(d)-2]
                if not r: break
                o=[y for y in rec(r)[1] if y]; best[1]=min(best[1],j+2+o.index(x)) if x in o else best[1]
                q=[y for y in P if ''.join(K.get(c,'') for c in y).startswith(k[:j+1])][:3]; q+=[y for y in o if y not in q]; q=q[:6]
                if x in q: best[0]=min(best[0],j+2+q.index(x))
            if best[1]>90: continue
            n+=1; old+=best[1]; new+=min(best); tap+=sum(pos.get(c,3) for c in x)+1
print(LANG,n,'words, presses per word: tapping %.1f, version 7 %.1f, now %.1f'%(tap/n,old/n,new/n))
