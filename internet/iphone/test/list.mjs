await import('/tmp/sn/test/mock.mjs'); import fs from 'fs'; import {spawn} from 'child_process'
const kids=[[8099,'/tmp/bt/web/site/m']].map(a=>spawn('python3',['/tmp/sn/test/serve.py',''+a[0],a[1]])); process.on('exit',()=>kids.forEach(k=>k.kill())); await new Promise(r=>setTimeout(r,600))
const S=ms=>new Promise(r=>setTimeout(r,ms)); const w=new WebViewController({}); await w.up; let n=0,T=Date.now()
const HLS=fs.readFileSync('/tmp/sn/vendor/hls.js','utf8')
await w.addScriptMessageHandler('nk',async b=>{if(b[0]=='sound'){n++;return 1} console.log(Date.now()-T,b[0],String(b[1]).slice(0,60)); if(b[0]=='hls'){return await w.evaluateJavaScript("return window.nkHls?1:(function(){var module={exports:{}},exports=module.exports;\n"+HLS+"\n;Object.defineProperty(window,'nkHls',{value:module.exports});return 1})()")} return 1})
await w.addUserScript({source:'window.nkDbg=[];addEventListener("error",e=>nkDbg.push("ERR "+e.message))'})
for(const f of ['sound.js','film.js','page.js','/tmp/bt/web/pc/program/clean.js'])await w.addUserScript({source:fs.readFileSync(f[0]=='/'?f:'/tmp/sn/'+f,'utf8')})
await w.loadURL('http://127.0.0.1:8099/'+(process.argv[2]||'list.html?blacklist')); for(let i=0;i<9;i++){await S(1500);console.log(await w.evaluateJavaScript("return JSON.stringify([v.outerHTML.slice(0,300),v.currentSrc.slice(0,50),v.networkState,v.currentTime,v.paused,v.readyState,v.error&&v.error.message,v.videoWidth,nkDbg,!!window.nkHls,v.muted])"),n)} process.exit()
