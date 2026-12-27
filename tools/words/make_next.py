"""make_next.py LANG out.NXT word-list.txt sentences... - which word mostly comes next, for Notes.
Block 0: 'NKNX', u32 number of blocks (a power of two). The block for a context
(the last word, or the last two with a space, or '.' at the start of a sentence;
small letters without accents) is hash & (blocks - 1), hash = hash * 31 + letter, then hash ^ hash >> 15. In a
block: context 0 word 0 word 0 ... 0, one after the other, 0 at the end."""
import sys,re,struct,collections,unicodedata
from extra import EN,FR,IT
def plain(w):
    w=w.replace('œ','oe').replace('æ','ae').replace('’',"'"); return ''.join(c for c in unicodedata.normalize('NFD',w) if not unicodedata.combining(c))
def h(t):
    x=0
    for c in t.encode(): x=(x*31+c)&0xffffffff
    return x^x>>15
def parts(line):
    for s in re.split(r'[.?!,;:"()«»\n–—|]+',plain(line)):
        w=s.lower().split(); w=[x.strip("'-") if x.strip("'-") else x for x in w]
        if w: yield w
def count(lines,good,weight=1,C=None,start=True):
    C=C if C is not None else collections.defaultdict(collections.Counter)
    for l in lines:
        for w in parts(l):
            for i,x in enumerate(w):
                if x not in good: continue
                if i==0:
                    if start: C['.'][x]+=weight
                    continue
                if w[i-1] in good:
                    C[w[i-1]][x]+=weight
                    if i>1 and w[i-2] in good: C[w[i-2]+' '+w[i-1]][x]+=weight
    return C
def table(C,least=3):
    T={}
    for c,n in C.items():
        m=[(k,v) for k,v in n.most_common(10) if v>=least]
        if m: T[c]=[('I'+k[1:] if LANG=='EN' and (k=='i' or k[:2]=="i'") else k) for k,v in m]
    return T
def look(T,w):   # the two-word context first, then the one-word one
    o=[]
    for c in ((' '.join(w[-2:]),) if len(w)>1 else ())+(w[-1] if w else '.',):
        for x in T.get(c,()):
            if x not in o: o.append(x)
    return o
LANG=sys.argv[1]
if __name__=='__main__':
    out,words=sys.argv[2:4]; good=set()
    for l in open(words,encoding='utf8'):
        w=plain(l.split()[0])
        if len(w)<16 and w not in ('tom','mary','marie','john','maria') and re.fullmatch(r"[a-z'-]+",w): good.add(w)
        if len(good)>=30000: break
    L=[]
    for f in sys.argv[4:]:
        for l in open(f,encoding='utf8'):
            if f.endswith('fra.txt'): l=l.rstrip('\n').split('\t')[0 if LANG=='EN' else 1]
            elif '.conllu' in f or 'ud_' in f:
                if not l.startswith('# text = '): continue
                l=l[9:]
            L.append(l)
    test=[l for i,l in enumerate(L) if i%50==7]
    if 'fra.txt' in sys.argv[4]: s=set(l for i,l in enumerate(L) if i%50!=7); test=[l for l in test if l not in s]
    T=table(count([l for i,l in enumerate(L) if i%50!=7],good)); n=a=b=0
    for l in test[:4000]:
        for w in parts(l):
            for i in range(len(w)):
                o=[x.lower() for x in look(T,w[:i])]; n+=1; a+=w[i] in o[:1]; b+=w[i] in o[:4]
    print(LANG,'sentences',len(L),'held out: next word is the first offer %d%%, in the first four %d%%'%(100*a/n,100*b/n))
    mine=[x for x in dict(EN=EN,FR=FR,IT=IT)[LANG].split('|')]
    C=count(L,good); 
    big=max(1,len(L)//3000); count(mine,good|set(sum((sum(parts(m),[]) for m in mine),[])),big,C,False)
    T=table(C); weight={c:sum(C[c].values()) for c in T}
    size=sum(len(c)+sum(len(x)+1 for x in v)+2 for c,v in T.items()); n=256
    while n*512*.72<size: n*=2
    B=[b'']*n; lost=0
    for c in sorted(T,key=lambda c:-weight[c]):
        i=h(c)&n-1; e=c.encode()+b'\0'+b''.join(x.encode()+b'\0' for x in T[c])+b'\0'
        if len(B[i])+len(e)<512: B[i]+=e
        else: lost+=1
    open(out,'wb').write((b'NKNX'+struct.pack('<I',n)).ljust(512,b'\0')+b''.join(b.ljust(512,b'\0') for b in B)); print(out,len(T),'contexts',n>>1,'KB, no room for',lost)
    for t in ('','how','thank','see you','il','ci vediamo','buona','je','a','ti'): print('  ',t or '(start)',look(T,t.split())[:5])
