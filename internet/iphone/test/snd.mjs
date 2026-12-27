// What sound.js hands over, for each way: is it the right sound, and does it come as much ahead as it should? The film's tone rises 50 Hz a second from 300.
await import('/tmp/sn/test/mock.mjs'); import fs from 'fs'; import {spawn} from 'child_process'
const kids=[[8099,'/tmp/sn/media'],[8098,'/tmp/sn/media']].map(a=>spawn('python3',['/tmp/sn/test/serve.py',...a.map(String)],{stdio:'inherit'})); process.on('exit',()=>kids.forEach(k=>k.kill())); await new Promise(r=>setTimeout(r,600))
const ST=eval(/STEPS = (\[[^\]]*\])/.exec(fs.readFileSync('/tmp/sn/sound.js','utf8'))[1]),TU=[-1,-1,-1,-1,2,4,6,8]
function dec(b){let v=b.readInt16LE(3),s=b[5],o=[];for(let i=12;i<2*b.length;i++){const c=b[i>>1]>>4*(i&1)&15,d=ST[s]*(2*(c&7)+1)>>3;v=Math.max(-32768,Math.min(32767,v+(c>7?-d:d)));s=Math.max(0,Math.min(88,s+TU[c&7]));o.push(v)}return o}
function hz(l){let n=0,f=-1,e=0;for(let i=1;i<l.length;i++)if(l[i-1]<0&&l[i]>=0){const x=i-l[i]/(l[i]-l[i-1]);if(f<0)f=x;else n++;e=x}return n?16000*n/(e-f):0}
for(const page of (process.argv[2]||'x_mse,x_mse.html?m=1,x_full_mp4,x_fast_mp4,x_ts_m3u8,x_enc_m3u8,x_fm_m3u8,x_master_m3u8,x_mp3,x_blob,x_wa,x_frame').split(',')){
 const w=new WebViewController({}); let got=[],gets=0,no=0,last=null,on=1,asks=0
 await w.addScriptMessageHandler('nk',async b=>{if(b[0]=='sound'){got.push([Date.now(),b[1]]);return on} if(b[0]=='sound?'){asks++;return on} if(b[0]=='nosound')no++; if(b[0]=='get'){gets++;const [u,r]=JSON.parse(b[1]);const a=await fetch(u,r?{headers:{Range:r}}:{});return Buffer.from(await a.arrayBuffer()).toString('base64')}return 1})
 await w.addUserScript({source:fs.readFileSync('/tmp/sn/sound.js','utf8')}); await w.loadURL('http://127.0.0.1:8099/'+(page.includes('html')?page:page+'.html')); await new Promise(r=>setTimeout(r,1200))
 const fr=page=='x_frame', ev=c=>w.evaluateJavaScript(/^return /.test(c)?c:'return (function(){'+c+'})()'); let T
 if(fr){const q=await w.c('Page.getFrameTree');const {targetInfos}=await cdpT();T=null}
 if(!fr) await ev("return v.play().catch(e=>window.err=String(e)),1")
 async function cdpT(){return {targetInfos:[]}}
 await new Promise(r=>setTimeout(r,6000)); const s=fr?null:JSON.parse(await ev("return JSON.stringify([Date.now(),v.currentTime,v.muted,window.err||'',window.sup])")||'null')
 const f=got.map(([t,x])=>{const m=/^([!>]?)(\d+):(.*)$/.exec(x);return [t,m[1],+m[2],hz(dec(Buffer.from(m[3],'base64')))]}); let lead=[]
 if(s)for(const g of f.slice(8,-1))if(g[3]>200)lead.push((g[3]-300)/50-0.032-(s[1]-(s[0]-g[0])/1000))
 lead.sort((a,b)=>a-b); let line=[page,'pieces',f.length,'way',[...new Set(f.map(g=>g[1]))].join()||'-','loud',f.at(-1)?.[2],'Hz',f.slice(-3).map(g=>Math.round(g[3])).join(),'ahead',lead.length?[lead[0],lead[lead.length>>1],lead.at(-1)].map(x=>x.toFixed(2)).join('/'):'','by program',gets,'none',no,s?.slice(1)]
 if(s&&s[1]>0){ got=[]; await ev("v.currentTime=2;return 1"); await new Promise(r=>setTimeout(r,2500)); const p=JSON.parse(await ev("return JSON.stringify([Date.now(),v.currentTime])")); const g=got.at(-1); if(g){const h=hz(dec(Buffer.from(g[1].split(':')[1],'base64'))); line.push('after going back',((h-300)/50-.032-(p[1]-(p[0]-g[0])/1000)).toFixed(2))}
  await ev("v.pause();return 1"); await new Promise(r=>setTimeout(r,400)); got=[]; await new Promise(r=>setTimeout(r,700)); line.push('paused: pieces',got.length); on=0; await ev("v.play();return 1"); await new Promise(r=>setTimeout(r,1000)); got=[]; await new Promise(r=>setTimeout(r,1500)); line.push('no Nokia: pieces',got.length,'asks',asks) }
 console.log(line.join(' ')); await w.c('Page.navigate',{url:'about:blank'})
}
process.exit()
