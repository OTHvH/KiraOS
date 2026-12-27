await import('/tmp/sn/test/mock.mjs'); if(process.env.WEBKIT) await import('/tmp/sn/test/webkit.mjs')
import fs from 'fs'
if(process.env.FAVS)store.favourites=process.env.FAVS
const {Program}=await import('/tmp/sn/test/program.mjs')
const p=globalThis.p=new Program(); p.redraw=()=>{const w=p.tab.web;w.up.then(()=>w.size(p.width,p.height))}
setInterval(async()=>{for(const t of p.tabs.values()){if(typeof t.web.hist!='function')continue;const h=await t.web.hist().catch(()=>null);if(h)t.web.can=h.currentIndex>0&&!/^(about:blank|file:)/.test(h.entries[h.currentIndex-1].url)||h&&h.currentIndex>0&&/^file/.test(h.entries[h.currentIndex-1].url)}
 if(process.env.LOG)console.log(new Date().toISOString().slice(17,23),p.connected,p.tab.name,p.tab.title,p.tab.url,'shot ms',p.shots&&Math.round(p.shotTime/p.shots),'fast',p.pictures.fast,'typing',p.typing,p.trouble,p.waiter.problem,'WAY',p.videoWay,p.soundWay,p.filmRate.toFixed(1),p.message)},400)
p.run().catch(e=>console.log('RUN',e))
if(process.env.DUMP){const f=fs.openSync('/tmp/sn/test/stream.bin','w');let q=null;setInterval(()=>{const r=p.waiter.road;if(r&&r!==q){q=r;const s=r.screen.bind(r);r.screen=b=>{const u=Uint8Array.from(b);const h=Buffer.alloc(4);h.writeUInt32LE(u.length);fs.writeSync(f,h);fs.writeSync(f,u);s(b)}}},1)}
