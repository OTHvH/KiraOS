await import('./mock.mjs'); import fs from 'fs'; import {execSync} from 'child_process'
execSync("/tmp/sc/node_modules/esbuild/bin/esbuild /tmp/sn/Nokia/program.ts --bundle --platform=neutral --format=esm --outfile=/tmp/sn/test/real.mjs --log-level=warning && sed -i 's/__require(/globalThis.require(/' /tmp/sn/test/real.mjs")
const {Program}=await import('/tmp/sn/test/real.mjs'); const p=new Program(); p.redraw=()=>{const w=p.tab.web;w.up.then(()=>w.size(p.width,p.height))}; const S=ms=>new Promise(r=>setTimeout(r,ms))
p.run(); await S(2500); const net=(await import('net')).default; const c=net.connect(1082,'127.0.0.1'); let taken=0,buf=Buffer.alloc(0); const ans=()=>{const a=Buffer.alloc(32);a[0]=0xA5;a.writeUInt32LE(taken,1);a[30]=6;a[31]=0x5A;c.write(a)}
c.on('data',d=>{buf=Buffer.concat([buf,d]);while(buf.length>=3){const l=buf.readUInt16LE(1);if(buf.length<3+l)break;if(buf[0]==2)ans();else taken+=l;buf=buf.subarray(3+l)}}); ans(); await S(1000)
p.open('web.whatsapp.com'); await S(16000); console.log(p.signingIn,p.width,p.height,p.tab.title,p.trouble)
const shot=async n=>fs.writeFileSync('/tmp/sn/shots/'+n+'.png',Buffer.from((await p.tab.web.c('Page.captureScreenshot',{format:'png'})).data,'base64'))
console.log('stage',p.stage,p.code,p.asksNumber); await S(4000); console.log('stage',p.stage); await shot('x2'); process.exit()
