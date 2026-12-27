await import(process.env.WK?'/tmp/sn/test/webkit.mjs':'/tmp/sn/test/mock.mjs'); import {spawn} from 'child_process'
const k=spawn('python3',['/tmp/sn/test/serve.py','8099','/tmp/sn/media']); process.on('exit',()=>k.kill()); await new Promise(r=>setTimeout(r,600)); const w=new WebViewController({}); await w.up; clearInterval(w.poll)
for(const p of ['ad0','ad1']){ await w.loadURL('http://127.0.0.1:8099/'+p+'.html'); await new Promise(r=>setTimeout(r,2500)); console.log(p,await w.evaluateJavaScript("return JSON.stringify([window.evil||0,document.title,r,i.naturalWidth,[].map.call(document.querySelectorAll('iframe'),f=>f.src+' '+getComputedStyle(f).display),t.textContent,performance.getEntriesByType('resource').filter(e=>/double/.test(e.name)).length])"))}
process.exit()
