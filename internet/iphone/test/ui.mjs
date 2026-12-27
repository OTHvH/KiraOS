globalThis.h=(t,p,...c)=>({t,p:p??{},c}); await import('./mock.mjs'); import('./ui.out.mjs').catch(e=>console.log('LOAD',e))
const S=ms=>new Promise(r=>setTimeout(r,ms)), texts=()=>find('Text').map(t=>t.c.join('')).concat(find('WebView').map(w=>JSON.stringify([w.p.frame,w.p.scaleEffect])))
await S(4000); console.log(texts());
const net=globalThis.require&&(await import('net')).default; let taken=0,n=0,keys=[];const c=net.connect(1082,'127.0.0.1');const ans=()=>{const a=Buffer.alloc(32);a[0]=0xA5;a.writeUInt32LE(taken,1);a[5]=keys.length&255;keys.slice(-8).forEach((k,i)=>a[6+((keys.length-Math.min(8,keys.length)+i)&7)]=k);a[30]=6;a[31]=0x5A;c.write(a)}
let buf=Buffer.alloc(0);c.on('data',d=>{buf=Buffer.concat([buf,d]);while(buf.length>=3){const l=buf.readUInt16LE(1);if(buf.length<3+l)break;if(buf[0]==2)ans();else taken+=l;process.env.V&&console.log(l,buf.subarray(3,3+Math.min(l,20)));buf=buf.subarray(3+l)}});c.on('close',()=>console.log('NOKIA: closed'));ans();
await S(2000);console.log(texts(),'got',taken);find('Button',b=>/black/.test(b.p.title))[0].p.action();await S(1500);console.log(texts(),'got',taken);
find('VStack',w=>w.p.onTapGesture)[0].p.onTapGesture();await S(1000);console.log('after a tap',texts());

const P=globalThis.__p; for(let i=0;i<33;i++){ans();await S(1000)} console.log('33 s without a touch: dark?',find('VStack',w=>w.p.onTapGesture).length>0);find('VStack',w=>w.p.onTapGesture)[0].p.onTapGesture();await S(500); P.open('http://127.0.0.1:8099/login.html'); await S(2500);
const w=()=>P.tab.web; await w().evaluateJavaScript("return window.__code='ABCD-1234'");
console.log('waiting');console.log('sign-in:',P.signingIn,P.tab.url,P.width,texts()); 
for(let i=0;i<34;i++){ans();await S(1000)} console.log('34 s later dark?',find('VStack',w=>w.p.onTapGesture).length>0,'connected',P.connected);
phase.forEach(f=>f('background'));await S(1500);phase.forEach(f=>f('active'));await S(2500);console.log('back: code still there:',await w().evaluateJavaScript("return window.__code||null"),'signing in',P.signingIn);
find('Button',b=>b.p.title=='Wide')[0].p.action();await S(700);console.log('wide',P.width,P.height,await w().evaluateJavaScript("return [innerWidth,window.__code]"));
find('Button',b=>b.p.title=='Close')[0].p.action();await S(1500)
