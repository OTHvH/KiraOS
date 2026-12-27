await import('/tmp/sn/test/webkit.mjs'); import fs from 'fs'; import {spawn} from 'child_process'
const kids=[8099,8098].map(a=>spawn('python3',['/tmp/sn/test/serve.py',''+a,'/tmp/sn/media'])); process.on('exit',()=>kids.forEach(k=>k.kill())); await new Promise(r=>setTimeout(r,600))
const src=fs.readFileSync('/tmp/sn/test/snd.mjs','utf8'); const [,a]=/(const ST=[\s\S]*?)for\(const page/.exec(src); globalThis.fs=fs; const {dec,hz}=new Function('fs',a+';return {dec,hz}')(fs)
const w=new WebViewController({}); await w.up; clearInterval(w.poll)
for(const page of (process.argv[2]||'w_mse,w_full_mp4,w_ts_m3u8,w_enc_m3u8,w_mp3,w_blob,w_wa').split(',')){
 await w.s('POST','/url',{url:'http://127.0.0.1:8099/'+page+'.html'}); await new Promise(r=>setTimeout(r,1500)); await w.x("v.play().catch(e=>window.err=String(e))"); await new Promise(r=>setTimeout(r,6000))
 const [q,...s]=await w.x("return [window.__q,Date.now(),v.currentTime,v.muted,window.err||'',window.sup,v.error&&v.error.message,v.readyState]"); const f=q.filter(b=>b[1]=='sound').map(b=>{const m=/^([!>]?)(\d+):(.*)$/.exec(b[2]);return [b[0],m[1],+m[2],hz(dec(Buffer.from(m[3],'base64')))]})
 const lead=f.slice(8,-1).filter(g=>g[3]>200).map(g=>(g[3]-300)/50-.032-(s[1]-(s[0]-g[0])/1000)).sort((a,b)=>a-b)
 console.log(page,'pieces',f.length,'way',[...new Set(f.map(g=>g[1]))].join()||'-','loud',f.at(-1)?.[2],'Hz',f.slice(-3).map(g=>Math.round(g[3])).join(),'ahead',lead.length?[lead[0],lead[lead.length>>1],lead.at(-1)].map(x=>x.toFixed(2)).join('/'):'',q.filter(b=>b[1]!='sound').map(b=>b[1]).join(),JSON.stringify(s.slice(1)))
}
process.exit()
