import fs from 'fs'
const W=240,scr=new Uint16Array(W*320),f=fs.readFileSync('/tmp/sn/test/stream.bin'); let p=0,js=[]
while(p<f.length){const L=f.readUInt32LE(p),b=f.subarray(p+4,p+4+L);p+=4+L;let i=0;const g=()=>b[i++],g2=()=>{const a=g();return a|g()<<8}
 const t=g(); if(t==83){const y=g2(),h=g2();let n=g2()<<16>>16;const o=scr.slice();console.log('S',y,h,n);for(let j=0;j<h;j++){const q=j+n;if(q>=0&&q<h)scr.set(o.subarray((y+q)*W,(y+q+1)*W),(y+j)*W)}}
 else if(t==82||t==72){const two=t==72?2:1,x=g2(),y=g2(),w=g2()/two,h=g2()/two;let c=0,n=0,N=w*h;const e=new Uint16Array(N),seen=new Uint16Array(64)
   while(n<N){const v=g();if(v===undefined){console.log('SHORT',x,y,w,h,L);break}let k=1,up=0;if(v<64)c=seen[v];else if(v<128)c=((c>>11)+(v>>4&3)-2&31)<<11|((c>>5)+((v>>2&3)-2)*2&63)<<5|(c+(v&3)-2&31);else if(v<192)k=(v&63)+1;else if(v<224){k=(v&31)+1;up=1}else if(v<240){k=((v&15)<<8|g())+33;up=1}else if(v==240)c=g2();else k=((v&7)<<8|g())+65
    while(k--){if(up)c=n>=w?e[n-w]:0;e[n++]=c} seen[(c^c>>6^c>>11)&63]=c}
   if(i!=L)console.log('LEFT',L-i); for(let j=0;j<h*two;j++)for(let k=0;k<w*two;k++)scr[(y+j)*W+x+k]=e[Math.floor(j/two)*w+Math.floor(k/two)]}
 else if(t==69)fs.writeFileSync('/tmp/sn/test/scr.bin',new Uint8Array(scr.slice().buffer)) }
