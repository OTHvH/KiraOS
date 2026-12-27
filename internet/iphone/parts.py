"""Puts the pieces of the iPhone program together: codec.js with its tables, and the scripts for web pages as texts in parts.ts"""
import re,json
import os; os.chdir(os.path.dirname(os.path.abspath(__file__))); PC='../pc/program/'; f=open(PC+'Film.cs').read()
arr=lambda t:'['+','.join('['+re.sub(r'\s+','',x).strip(',')+']' for x in t)+']'
zz='['+re.sub(r'\s+','',re.search(r'Zigzag = \{(.*?)\}',f,re.S).group(1))+']'
by=lambda a,b:re.findall(r'new byte\[\] \{([^}]*)\}',f[f.index(a):f.index(b)])
fine=by('Fine =','// How many'); tb=by('Tables =','static readonly int[][] Code'); assert len(fine)==2 and len(tb)==4
c=open('codec.src.js').read().replace('@ZIGZAG@',zz).replace('@FINE@',arr(fine)).replace('@TABLES@',arr(tb)); open('codec.js','w').write(c)
if __name__=='__main__':
    import os
    open('Nokia/codec.ts','w').write('// @ts-nocheck\n'+c.replace('function nokiaCodec','export function nokiaCodec',1))
    T={'CODEC':c}
    for n,p in {'PAGE':'page.js','SOUND':'sound.js','FILM':'film.js','LINK':'link.js','HLS':'vendor/hls.js','MIC':'mic.js','ENGINE':'engine.html','HOME':PC+'home.html','WHATSAPP':PC+'whatsapp.js','CLEAN':PC+'clean.js'}.items():
        if os.path.exists(p): T[n]=open(p,encoding='utf8').read()
    T['ENGINE']=T['ENGINE'].replace('/*CALM*/',open('calm.js',encoding='utf8').read())
    import base64,struct
    def number(n):
        h=2166136261
        for c in n.encode(): h=(h^c)*16777619&0xffffffff
        return h
    names={l.strip().lower() for l in open(PC+'ads.txt') if l.strip() and l[0]!='#'} if os.path.exists(PC+'ads.txt') else set()    # not in this repository, see docs/INTERNET.md
    L=sorted({number(n) for n in names}); T['ADS']=open('ads.js').read().replace('@ADS@',base64.b64encode(struct.pack('<%dI'%len(L),*L)).decode()); open('ads.made.js','w').write(T['ADS'])
    open('Nokia/parts.ts','w').write('// What runs inside web pages, as texts. Made by parts.py from the files in "source".\n'+''.join('export const %s = %s\n'%(k,json.dumps(v)) for k,v in T.items()))
