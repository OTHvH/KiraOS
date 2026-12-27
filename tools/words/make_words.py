"""make_words.py list.txt NAME count out.DIC - word file for typing with suggestions.
A tree over the number keys. Block 0: 'NKWD', name. Then records of 128 bytes: 8 x u32
number of the record after key 2..9 (0 = none), then 6 words of 16 bytes, best first:
words of exactly these keys, then longer ones.Common longer words come before rare words of exactly these keys (weight W), but the
words of exactly these keys keep a place, except odd ones of two letters."""
import sys,struct,unicodedata
src,name,count,out=sys.argv[1:]; K={c:str(d) for d,l in zip(range(2,10),'abc def ghi jkl mno pqrs tuv wxyz'.split()) for c in l}
best={}; n=0
for line in open(src,encoding='utf8'):
    w,f=line.split()[:2]; w=w.replace('œ','oe').replace('æ','ae'); w=''.join(c for c in unicodedata.normalize('NFD',w) if not unicodedata.combining(c))
    keys=''.join(K.get(c,'' if c=="'" else '?') for c in w)
    if '?' in keys or not keys or w[0]=="'" or len(w)>15 or (len(w)==1 and w not in ('i','a','e','o','y')): continue
    if w in best: continue
    best[w]=(keys,int(f)); n+=1
    if n==int(count): break
if name=='English':     # the list writes these without a capital
    for w in ('i',"i'm","i'll","i've","i'd"):
        if w in best: best['I'+w[1:]]=best.pop(w)
W=8   # how much more a finished word counts than one that needs more keys
node={'':[]}
for w,(k,f) in best.items():
    for i in range(1,len(k)+1): node.setdefault(k[:i],[]).append((i!=len(k),-f,w))
def best6(v):
    a=[x for *_,x in sorted((f*(1 if longer else W),longer,w) for longer,f,w in v)]
    e=[(f,w) for longer,f,w in sorted(v) if not longer][:6]; top=a[:6]      # (f is negative)
    exact=[w for i,(f,w) in enumerate(e) if i<2 or len(w)>2 or f*50<=e[0][0]]     # not 'hm', 'cj'
    for w in exact:                  # a finished word pushes out the last longer one
        if w not in top: top.remove([x for x in top if x not in exact][-1]); top.append(w)
    return top
order=sorted(node,key=lambda k:(len(k),k)); ix={k:i for i,k in enumerate(order)}
b=bytearray(b'NKWD'+name.encode().ljust(12,b'\0')).ljust(512,b'\0')
for k in order:
    b+=struct.pack('<8I',*[ix.get(k+d,0) for d in '23456789'])
    c=[w.encode() for w in best6(node[k])]; b+=b''.join(w.ljust(16,b'\0') for w in c).ljust(96,b'\0')
open(out,'wb').write(b); print(name,n,'words',len(order),'records',len(b)>>10,'KB')
# presses needed compared with normal letter tapping, weighted by use
tap=pred=tot=0; pos={c:l.index(c)+1 for l in 'abc def ghi jkl mno pqrs tuv wxyz'.split() for c in l}
for w,(k,f) in best.items():
    tap+=f*(sum(pos.get(c,3) for c in w.lower())+1); p=99
    for i in range(1,len(k)+1):
        c=best6(node[k[:i]])
        if w in c: p=min(p,i+c.index(w)+1)
    pred+=f*(p if p<99 else sum(pos.get(c,3) for c in w.lower())+3); tot+=f
print('  presses per word: tapping %.1f, with suggestions %.1f'%(tap/tot,pred/tot))
