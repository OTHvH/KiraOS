// The parts of Scripting that the program uses, on top of a real Chrome. Only what is documented; anything else throws.
import {createRequire} from 'module'; import {spawn} from 'child_process'; import fs from 'fs'
const real=createRequire(import.meta.url), port=9333, dir='/tmp/sn/chrome'
globalThis.require=n=>{ if(n!=='node:net') throw new Error('no module '+n); return {createServer:f=>{ const s=real('node:net').createServer(k=>{ globalThis.lastSocket=k; if(process.env.ASK){const t=setInterval(()=>k.destroyed?clearInterval(t):k.nk&&k.write(Buffer.from([2,0,0])),+process.env.ASK); k.once('data',()=>k.nk=1)} f(k)}); return s}}}
fs.rmSync(dir,{recursive:true,force:true})
const chrome=spawn('/usr/bin/google-chrome',['--headless=new','--no-sandbox','--remote-debugging-port='+port,'--user-data-dir='+dir,'--hide-scrollbars','--disable-gpu','--autoplay-policy=no-user-gesture-required','about:blank'],{stdio:'ignore'})
process.on('exit',()=>chrome.kill()); process.on('SIGTERM',()=>process.exit()); 
let ver; for(let i=0;i<60&&!ver;i++){ try{ver=await(await fetch(`http://127.0.0.1:${port}/json/version`)).json()}catch{await new Promise(r=>setTimeout(r,200))} }
const ws=new WebSocket(ver.webSocketDebuggerUrl); await new Promise(r=>ws.onopen=r)
let id=0; const wait=new Map(), on=new Map(); ws.onmessage=m=>{const d=JSON.parse(m.data); if(d.id){const w=wait.get(d.id); wait.delete(d.id); d.error?w[1](new Error(d.error.message)):w[0](d.result)} else on.get(d.sessionId)?.(d.method,d.params)}
const cdp=(method,params={},sessionId)=>new Promise((a,b)=>{const n=++id; wait.set(n,[a,b]); ws.send(JSON.stringify({id:n,method,params,sessionId}))})
class Data{constructor(b){this.b=b} toUint8Array(){return new Uint8Array(this.b)} toBase64String(){return Buffer.from(this.b).toString('base64')}}
class Img{constructor(b){this.b=b} toPNGData(){return new Data(this.b)} getPixelData(){throw new Error('not here')}}
globalThis.WebViewController=class{
  constructor(o){this.o=o;this.w=300;this.h=340;this.handlers={};this.title=null;this.url=null;this.up=this.make()}
  async make(){const {targetId}=await cdp('Target.createTarget',{url:'about:blank',newWindow:true}); this.t=targetId; const {sessionId}=await cdp('Target.attachToTarget',{targetId,flatten:true}); this.s=sessionId
    on.set(sessionId,(m,p)=>{ if(m=='Runtime.bindingCalled'&&p.name=='__nk'){const [n,b,i]=JSON.parse(p.payload); Promise.resolve(this.handlers[n]?.(b)).then(v=>i&&this.c('Runtime.evaluate',{expression:`window.__got&&__got(${i},${JSON.stringify(v??null)})`,contextId:p.executionContextId})).catch(()=>{})} if(m=='Page.loadEventFired')this.loaded?.(true); if(m=='Runtime.exceptionThrown')console.log('PAGE ERROR',p.exceptionDetails.exception?.description?.slice(0,300)) })
    await this.c('Page.enable'); await this.c('Runtime.enable'); await this.c('Runtime.addBinding',{name:'__nk'}); await this.c('Page.setBypassCSP',{enabled:true})
    await this.c('Page.addScriptToEvaluateOnNewDocument',{source:"window.webkit={messageHandlers:new Proxy({},{get:(o,n)=>({postMessage:b=>new Promise(r=>{var i=window.__no=(window.__no||0)+1;(window.__w=window.__w||{})[i]=r;__nk(JSON.stringify([n,b,i]))})})})};window.__got=(i,v)=>{var f=__w[i];delete __w[i];f&&f(v)}"}); await this.c('Page.addScriptToEvaluateOnNewDocument',{source:fs.readFileSync('/tmp/sn/test/iphone.js','utf8')}); await this.size(this.w,this.h)
    if(this.o?.settings?.customUserAgent)await this.c('Emulation.setUserAgentOverride',{userAgent:this.o.settings.customUserAgent}) }
  c(m,p){return cdp(m,p,this.s)}
  async size(w,h){this.w=w;this.h=h;await this.c('Emulation.setDeviceMetricsOverride',{width:w,height:h,deviceScaleFactor:2,mobile:false})}
  async addScriptMessageHandler(n,f){await this.up;this.handlers[n]=f}
  async addUserScript(o){await this.up;await this.c('Page.addScriptToEvaluateOnNewDocument',{source:o.source});return'1'}
  async setSettings(o){await this.up;if('customUserAgent'in o)await this.c('Emulation.setUserAgentOverride',{userAgent:o.customUserAgent??''})}
  async loadURL(u){await this.up;await new Promise(r=>setTimeout(r,+process.env.COMMIT||0));const p=new Promise(r=>{this.loaded=r;setTimeout(()=>r(false),15000)});const r=await this.c('Page.navigate',{url:u});if(r.errorText)return false;return p}
  async loadHTML(h,b){await this.up;const p=new Promise(r=>{this.loaded=r;setTimeout(()=>r(false),8000)});await this.c('Page.navigate',{url:'about:blank#'+Math.random()});await new Promise(r=>setTimeout(r,60));
    fs.mkdirSync('/tmp/sn/html',{recursive:true}); const f='/tmp/sn/html/'+Math.random().toString(36).slice(2)+'.html'; fs.writeFileSync(f,h); await this.c('Page.navigate',{url:'file://'+f}); return p}
  async evaluateJavaScript(c){await this.up;if(!/^return /.test(c))throw new Error('needs return: '+c);const r=await this.c('Runtime.evaluate',{expression:'(function(){'+c+'})()',returnByValue:true,userGesture:true});if(r.exceptionDetails)throw new Error('js: '+(r.exceptionDetails.exception?.description??'')+' in '+c.slice(0,80));return r.result.value??null}
  async callAsyncJavaScript(c,a={}){await this.up;const r=await this.c('Runtime.evaluate',{expression:`(async function(${Object.keys(a)}){${c}})(${Object.values(a).map(v=>JSON.stringify(v))})`,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw new Error('js: '+r.exceptionDetails.exception?.description);return r.result.value??null}
  async takeSnapshot(o={}){await this.up;if(this.hidden)return null;await new Promise(r=>setTimeout(r,+process.env.SHOT||0));const k=(o.snapshotWidth??this.w)*3/this.w;const v=(await this.c('Page.getLayoutMetrics')).cssVisualViewport;const r=await this.c('Page.captureScreenshot',{format:'png',clip:{x:v.pageX,y:v.pageY,width:this.w,height:this.h,scale:k/2},optimizeForSpeed:true});return new Img(Buffer.from(r.data,'base64'))}
  async hist(){const h=await this.c('Page.getNavigationHistory');this.h1=h;return h}
  canGoBack(){return !!this.can}
  goBack(){this.hist().then(h=>h.currentIndex>0&&this.c('Page.navigateToHistoryEntry',{entryId:h.entries[h.currentIndex-1].id}));return true}
  goForward(){this.hist().then(h=>h.entries[h.currentIndex+1]&&this.c('Page.navigateToHistoryEntry',{entryId:h.entries[h.currentIndex+1].id}));return true}
  reload(){this.c('Page.reload')} dispose(){}
}
const store={}; globalThis.store=store; globalThis.Storage={get:k=>k in store?JSON.parse(store[k]):null,set:(k,v)=>{store[k]=JSON.stringify(v);return true}}
globalThis.Device={setWakeLockEnabled(){}}
