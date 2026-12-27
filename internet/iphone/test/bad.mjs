await import('/tmp/sn/test/mock.mjs'); import fs from 'fs'; import {spawn} from 'child_process'
const kids=[8099,8098].map(a=>spawn('python3',['/tmp/sn/test/serve.py',''+a,'/tmp/sn/media'])); process.on('exit',()=>kids.forEach(k=>k.kill())); await new Promise(r=>setTimeout(r,600))
const src=fs.readFileSync(process.argv[2]||'/tmp/sn/sound.js','utf8')
const S=ms=>new Promise(r=>setTimeout(r,ms)); const net="var F=window.fetch,T0=Date.now();window.fetch=function(u){return window.__bad&&Date.now()-T0<window.__bad?Promise.reject(new TypeError('Load failed')):F.apply(this,arguments)};"
for(const [n,page,pre,prog] of [['full film, network gone for 3 s','x_full_mp4','window.__bad=3000;',3000],['list, network gone for 3 s','x_ts_m3u8','window.__bad=3000;',3000],['unpacker hangs once','x_mse',"var D=OfflineAudioContext.prototype.decodeAudioData||BaseAudioContext.prototype.decodeAudioData,n=0;OfflineAudioContext.prototype.decodeAudioData=function(){return n++==1?new Promise(()=>{}):D.apply(this,arguments)};",0],['pieces unreadable until loaded again','x_mse',"if(!sessionStorage.getItem('once'))OfflineAudioContext.prototype.decodeAudioData=function(){return Promise.reject(new Error('x'))};sessionStorage.setItem('once',1);",0],['starts muted after a press','x_mse','',0]]){
 const w=new WebViewController({}); let got=[],msg=[],t0; const T=Date.now()
 await w.addScriptMessageHandler('nk',async b=>{if(b[0]=='sound'){got.push(Date.now());return 1} if(b[0]=='get'){if(prog&&Date.now()-t0<prog)return null;const [u,r]=JSON.parse(b[1]);const a=await fetch(u,r?{headers:{Range:r}}:{});return Buffer.from(await a.arrayBuffer()).toString('base64')} if(b[0]!='sound?')msg.push(b.join(' '));return 1})
 await w.addUserScript({source:pre+net+src}); await w.addUserScript({source:"addEventListener('load',()=>setTimeout(()=>{"+(n.includes('muted')?"v.muted=true;dispatchEvent(new MouseEvent('mousedown'));":"")+"v.play().catch(()=>{})},300))"}); t0=Date.now(); await w.loadURL('http://127.0.0.1:8099/'+page+'.html'); const p0=Date.now()
 await S(34000>0&&n.includes('unreadable')?34000:15000); const st=await w.evaluateJavaScript("return JSON.stringify([v.currentTime,v.paused,v.ended,v.muted])")
 console.log(n+': sound after',got[0]?((got[0]-p0)/1000).toFixed(1)+' s':'NEVER','pieces',got.length,msg.join(' | '),st); await w.c('Page.navigate',{url:'about:blank'})
}
process.exit()
