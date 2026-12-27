await import('./mock.mjs'); import fs from 'fs'
const {PAGE,WHATSAPP,CLEAN}=await import('./parts.mjs')
const UA="Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Safari/605.1.15"
const w=new WebViewController({settings:{customUserAgent:UA}}); await w.up; await w.addUserScript({source:PAGE+"\n"+CLEAN+"\n"+WHATSAPP}); await w.size(360,408)
console.log('load',await w.loadURL('https://web.whatsapp.com/')); 
const S=ms=>new Promise(r=>setTimeout(r,ms)); await S(15000)
const shot=async n=>fs.writeFileSync('/tmp/sn/shots/'+n+'.png',Buffer.from((await w.c('Page.captureScreenshot',{format:'png'})).data,'base64'))
const info=()=>w.evaluateJavaScript(`return JSON.stringify({w:innerWidth,sw:document.documentElement.scrollWidth,sh:document.documentElement.scrollHeight,t:document.body.innerText.slice(0,900),l:[].filter.call(document.querySelectorAll('a,button,[role=button]'),e=>/phone|number/i.test(e.innerText)&&e.innerText.length<60).map(e=>{var r=e.getBoundingClientRect();return [e.tagName,e.innerText,r.left|0,r.top|0,r.width|0,r.height|0]}),s:[].filter.call(document.querySelectorAll('*'),e=>e.scrollHeight>e.clientHeight+20&&/auto|scroll/.test(getComputedStyle(e).overflowY)).map(e=>[e.tagName,e.clientHeight,e.scrollHeight])})`)

const wide=()=>w.evaluateJavaScript(`return JSON.stringify([].filter.call(document.querySelectorAll('#app *'),e=>{var r=e.getBoundingClientRect();return r.left>=0&&r.right>innerWidth+4&&r.width>40}).slice(0,14).map(e=>{var r=e.getBoundingClientRect(),c=getComputedStyle(e);return [e.tagName,e.className.toString().slice(0,30),r.left|0,r.width|0,'min',c.minWidth,'pad',c.paddingLeft,(e.innerText||'').slice(0,20)]}))`)
console.log(await wide());
for(const W of [500,600,700,760]){await w.size(W,Math.round(W*1.13));await S(500);console.log(W,(await wide()).length)}
process.exit()
