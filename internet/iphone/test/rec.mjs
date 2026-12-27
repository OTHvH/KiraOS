// The recorder and the call of WhatsApp, as they are made there, on Safari's engine: is the voice clean, and how late is it? node rec.mjs mic.js
await import('/tmp/sn/test/webkit.mjs'); import fs from 'fs'; import http from 'http'
const srv=http.createServer((q,r)=>{r.setHeader('content-type','text/html');r.end('<!DOCTYPE html><title>x</title><body>x')}).listen(8097)
const S=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767],T=[-1,-1,-1,-1,2,4,6,8]
let s=0,at=0; function block(f){const b=Buffer.alloc(256);let v=Math.round(f(at++));b.writeInt16LE(v,0);b[2]=s;for(let j=8;j<512;j++){const x=f(at++);let d=x-v;const q=S[s],m=Math.min(7,Math.floor(Math.abs(d)*4/q)),e=q*(2*m+1)>>3;v=Math.max(-32768,Math.min(32767,v+(d<0?-e:e)));b[j>>1]|=(m|(d<0?8:0))<<4*(j&1);s=Math.max(0,Math.min(88,s+T[m]))}return b}
const w=new WebViewController({}); await w.up; clearInterval(w.poll)
const src=fs.readFileSync(process.argv[2],'utf8')
for(const kind of ['record','call']){
 s=0;at=0
 await w.s('POST','/url',{url:'http://127.0.0.1:8097/nk-rec'}); await w.inject(); await w.x("(0,eval)(arguments[0])",[src])
 await w.x(`window.out=[];window.stamp=[];navigator.mediaDevices.getUserMedia({audio:true}).then(st=>{window.st=st;
  var c=window.c=${kind=='record'?'new AudioContext':'new AudioContext({sampleRate:16000,latencyHint:"interactive"})'},p=window.p=c.createScriptProcessor(${kind=='record'?4096:256},1,1);window.rate=c.sampleRate;
  p.onaudioprocess=e=>{out.push(Array.from(e.inputBuffer.getChannelData(0)));stamp.push(performance.now())};c.createMediaStreamSource(st).connect(p);p.connect(c.destination);c.resume()}).catch(e=>window.err=String(e))`)
 // speech-like: bursts of a 440 Hz tone, 300 ms each second quiet; time is kept
 const f=n=>{const t=n/16000;return (t%1<.7?1:0)*9000*Math.sin(2*Math.PI*440*t)}
 const t0=Date.now(); let sent=0
 while(Date.now()-t0<9000){ await new Promise(r=>setTimeout(r,40+Math.random()*50)); if(Date.now()-t0>4000&&Date.now()-t0<4400) await new Promise(r=>setTimeout(r,500))
  const n=Math.floor((Date.now()-t0)*16/505)-sent; if(n<1)continue; const b=Buffer.concat(Array.from({length:n},()=>block(f))); sent+=n; await w.x("nkMicRaw(arguments[0])",[b.toString('base64')]); if(!w.first){w.first=await w.x("return performance.now()")-(Date.now()-t0)} }
 const perf=w.first; w.first=0
 const {o,st,rate,err,gaps}=await w.x("return {o:[].concat.apply([],out.map(a=>a.map(x=>Math.round(x*32768)))),st:stamp,rate:window.rate,err:window.err,gaps:window.nkMicTest.sinks?nkMicTest.sinks().map(k=>[k.gaps,k.dropped,k.lead]):0}")
 // noise: in windows where the tone is steady, what is left without 440 Hz
 const N=Math.round(rate*.05),k=2*Math.PI*440/rate,res=[]; let edges=[]
 for(let i=0;i+N<=o.length;i+=N){let e=0,c=0,d=0;for(let j=0;j<N;j++){const v=o[i+j];e+=v*v;c+=v*Math.cos(k*j);d+=v*Math.sin(k*j)} e/=N; const p=2*(c*c+d*d)/N/N; if(e>1e6)res.push(10*Math.log10(p/Math.max(1,e-p)))}
 res.sort((a,b)=>a-b)
 // delay: start of each burst (at whole seconds of the source)
 const B=kind=='record'?4096:256; let q=0; for(let i=0;i<o.length;i++){ if(Math.abs(o[i])>2500){ if(i-q>rate*.12) edges.push(st[Math.floor(i/B)]-perf-B*1000/rate+(i%B)*1000/rate); q=i } }
 console.log(kind,'rate',rate,'seconds',(o.length/rate).toFixed(1),err||'','clean dB worst/10%/middle',[0,.1,.5].map(x=>res[Math.floor(res.length*x)]?.toFixed(0)).join('/'),'windows',res.length,'bursts at ms',edges.map(x=>Math.round(x)).join(' '),'gaps,dropped,lead',JSON.stringify(gaps))
}
process.exit()
