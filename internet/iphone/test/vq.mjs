// How good is a film on the Nokia? frames.rgb: clean 240x135, src.rgb: what comes out of a web film. node vq.mjs clean src mode bytes-per-picture
import fs from 'fs'; import {createRequire} from 'module'
const [,,cf,sf,mode,budget]=process.argv, w=240,h=135,F=w*h*3
const codec=new Function(fs.readFileSync('/tmp/sn/codec.js','utf8')+';return nokiaCodec()')(); codec.begin(272,true)
const calm=mode!='old'?new Function(fs.readFileSync('/tmp/sn/calm.js','utf8')+';return nkCalm()')():null
const C=fs.readFileSync(cf),S=fs.readFileSync(sf),n=Math.min(C.length,S.length)/F|0; let e=0,bytes=0,k=0,flick=0,prev=null,tiles=0
for(let f=0;f<n;f++){ const d=new Uint8ClampedArray(240*272*4); for(let y=0;y<h;y++)for(let x=0;x<w;x++){const a=(y*w+x)*3+f*F,b=((y+48)*240+x)*4;d[b]=S[a];d[b+1]=S[a+1];d[b+2]=S[a+2]}
 if(calm) calm(d,240,272,0,48,240,135,f)
 codec.use(codec.thin(d,240,272)); const r=codec.paint(0,0,0,+budget,1000+f*100); bytes+=r.bytes.length; tiles+=r.tiles
 const N=codec.mirror().now; let s=0,fl=0; if(f>5){ for(let i=0;i<w*h;i++){const p=N[i+48*240],a=i*3+f*F,R=(p>>11)*255/31,G=(p>>5&63)*255/63,B=(p&31)*255/31; s+=(R-C[a])**2+(G-C[a+1])**2+(B-C[a+2])**2; if(prev){const q=prev[i+48*240],G2=(q>>5&63)*255/63; const cd=C[a+1]-C[a+1-F]; if(Math.abs(cd)<2)fl+=(G-G2)**2}} e+=s/F;flick+=fl/(w*h);k++}
 prev=N.slice() }
console.log(mode,budget,'PSNR',(10*Math.log10(65025/(e/k))).toFixed(2),'flicker',(flick/k).toFixed(2),'bytes',Math.round(bytes/n),'tiles',Math.round(tiles/n))
