await import('/tmp/sn/test/mock.mjs'); import fs from 'fs'; import {spawn} from 'child_process'
const kids=[8099,8098].map(a=>spawn('python3',['/tmp/sn/test/serve.py',''+a,a==8099?'/tmp/bt/web/site/m':'/tmp/sn/media'])); process.on('exit',()=>kids.forEach(k=>k.kill())); await new Promise(r=>setTimeout(r,600))
const S=ms=>new Promise(r=>setTimeout(r,ms)); const w=new WebViewController({}); await w.up; await w.size(300,340); await w.addScriptMessageHandler('nk',async b=>{if(b[0]!='sound')console.log(b[0],String(b[1]).slice(0,60));return 1})
for(const f of ['sound.js','film.js','page.js','/tmp/bt/web/pc/program/clean.js'])await w.addUserScript({source:fs.readFileSync(f[0]=='/'?f:'/tmp/sn/'+f,'utf8')})
await w.loadURL('http://127.0.0.1:8099/other.html'); await S(2500)
const q=()=>w.evaluateJavaScript("return JSON.stringify([innerWidth,innerHeight].concat([v,document.querySelector('[data-nkdraw]')].map(function(e){var r=e.getBoundingClientRect();return [r.left,r.top,r.width,r.height]})))")
console.log(await q()); await w.evaluateJavaScript("return nkp.film(1)"); await S(50); await w.size(400,300); await S(1500); console.log(await q()); await w.evaluateJavaScript("return nkp.film(0)"); await w.size(300,340); await S(1000); console.log(await q()); process.exit()
