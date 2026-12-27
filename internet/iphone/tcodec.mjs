// unpack what the codec makes, like the Nokia, and compare with its own idea of what the Nokia has
import fs from 'fs'; (0,eval)(fs.readFileSync('codec.js','utf8')+';globalThis.nokiaCodec=nokiaCodec')
const c=nokiaCodec(), W=240; let bad=0
function noise(k){const d=new Uint8Array(240*272*4);for(let y=0;y<272;y++)for(let x=0;x<240;x++){const o=(y*240+x)*4,p=Math.sin((x+k)/9)*60+Math.cos(y/13)*60+128;const t=(x>>4^y+k>>4)&1;d[o]=t?p:250;d[o+1]=t?255-p:250;d[o+2]=t?(x*y+k)&255:250}return d}
const scr=new Uint16Array(W*320)
function dec(b){let i=0;const g=()=>b[i++],g2=()=>{const a=g();return a|g()<<8};let films=0
 while(i<b.length){const t=g()
  if(t==83){const y=g2(),h=g2();let n=g2()<<16>>16;const o=scr.slice();for(let j=0;j<h;j++){const q=j+n;if(q>=0&&q<h)scr.set(o.subarray((y+q)*W,(y+q+1)*W),(y+j)*W)}}
  else if(t==82||t==72){const two=t==72?2:1,x=g2(),y=g2(),w=g2()/two,h=g2()/two;let c=0,n=0,N=w*h;const e=new Uint16Array(N),seen=new Uint16Array(64)
   while(n<N){const v=g();let k=1,up=0;if(v<64)c=seen[v];else if(v<128)c=((c>>11)+(v>>4&3)-2&31)<<11|((c>>5)+((v>>2&3)-2)*2&63)<<5|(c+(v&3)-2&31);else if(v<192)k=(v&63)+1;else if(v<224){k=(v&31)+1;up=1}else if(v<240){k=((v&15)<<8|g())+33;up=1}else if(v==240)c=g2();else k=((v&7)<<8|g())+65
    while(k--){if(up)c=n>=w?e[n-w]:0;e[n++]=c} seen[(c^c>>6^c>>11)&63]=c}
   for(let j=0;j<h*two;j++)for(let k=0;k<w*two;k++)scr[(y+j)*W+x+k]=e[Math.floor(j/two)*w+Math.floor(k/two)]}
  else if(t==74){g();const n=g2();const row=b[i];for(let q=0;q<30;q++)if(b[i+1+(q>>3)]>>(q&7)&1){const m=c.mirror().now,at=(row+(q/15|0))*16;for(let y=at;y<at+16;y++)for(let x=q%15*16;x<q%15*16+16;x++)scr[y*W+x]=m[y*W+x]}i+=n;films++}
  else throw Error('what '+t+' at '+i)} return films}
let t0=Date.now(),n=0,tot=0
for(const films of [false,true]){c.begin(272,films);for(let k=0;k<30;k++){c.page(noise(k*(k<8?0:3)),240,272);const r=c.paint(0,0,0,12000,k*400);n++;tot+=r.bytes.length
 const f=dec(r.bytes);const m=c.mirror().now;let d=0;for(let i=0;i<240*272;i++)if(m[i]!=scr[i])d++;if(d){bad++;console.log(films,k,'differs',d)}
 if(k%10==9){let g=0;while(c.mirror().rough()&&g++<200)dec(c.sharpen(2500,1e6+k).bytes);console.log(films,k,r.bytes.length,'films',f,'sharp after',g)}}}
console.log('bad',bad,'ms each',(Date.now()-t0)/n,'bytes',tot/n|0)
