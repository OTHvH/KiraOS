// WebViewController on top of the real WebKit (Safari's engine), over WebDriver. User scripts run after loading here, not before.
import {spawn} from 'child_process'; import fs from 'fs'
let port=4470; const kids=[]; process.on('exit',()=>kids.forEach(k=>k.kill()))
class Img{constructor(b){this.b=b} toPNGData(){return {toBase64String:()=>this.b}} getPixelData(){throw new Error('no')}}
globalThis.WebViewController=class{
  constructor(o){this.o=o;this.scripts=[];this.handlers={};this.w=300;this.h=340;this.q=Promise.resolve();this.up=this.make();this.hist=0}
  async make(){const p=this.p=port++;kids.push(spawn('/usr/bin/WebKitWebDriver',['--port='+p],{stdio:'ignore',env:{...process.env,WEBKIT_DISABLE_COMPOSITING_MODE:'1',LIBGL_ALWAYS_SOFTWARE:'1',WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS:'1'}}));
    await new Promise(r=>setTimeout(r,700)); const args=['--automation','--autoplay-policy=allow']; if(this.o?.settings?.customUserAgent)args.push('--user-agent='+this.o.settings.customUserAgent)
    const r=await this.r('POST','/session',{capabilities:{alwaysMatch:{'webkitgtk:browserOptions':{binary:'/usr/lib/x86_64-linux-gnu/webkit2gtk-4.1/MiniBrowser',args}}}}); this.id=r.sessionId; await this.size(this.w,this.h)
    this.poll=setInterval(()=>{if(this.busyp||!this.id||this.loading)return;this.busyp=1;this.x("var a=window.__q||[];window.__q=[];return [a,!!window.__nk]").then(async([a,ok])=>{a.forEach(([n,b])=>(console.log('MESSAGE',JSON.stringify(b)),this.handlers[n]?.(b)));if(!ok)await this.inject()}).catch(()=>{}).finally(()=>this.busyp=0)},100)}
  async r(m,u,b){const f=await fetch('http://127.0.0.1:'+this.p+u,{method:m,body:b?JSON.stringify(b):undefined});const j=await f.json();if(j.value?.error)throw new Error(j.value.error+' '+j.value.message);return j.value}
  s(m,u,b){const p=this.q.then(()=>this.r(m,'/session/'+this.id+u,b));this.q=p.catch(()=>{});return p}
  x(c,a=[]){return this.s('POST','/execute/sync',{script:c,args:a})}
  async size(w,h){this.w=w;this.h=h;if(!this.id)return;let ow=w,oh=h;for(let i=0;i<6;i++){await this.s('POST','/window/rect',{width:ow,height:oh});const [a,b]=await this.x('return [innerWidth,innerHeight]');if(a==w&&b==h)break;if(a>0){ow=Math.max(1,ow+w-a);oh=Math.max(1,oh+h-b)}await new Promise(r=>setTimeout(r,200))} const g=await this.x('return [innerWidth,innerHeight]');if(g[0]!=w||g[1]!=h)console.log('SIZE',w,h,'is',g)}
  inject(){return this.x("if(window.__nk)return;window.__nk=1;window.__q=[];try{Object.defineProperty(window,'webkit',{value:{messageHandlers:new Proxy({},{get:(o,n)=>({postMessage:b=>window.__q.push([n,b])})})},configurable:true})}catch(e){}"+this.scripts.map(s=>'\n(0,eval)(arguments['+this.scripts.indexOf(s)+']);').join(''),this.scripts)}
  async addScriptMessageHandler(n,f){this.handlers[n]=f} async addUserScript(o){this.scripts.push(o.source);return'1'} async setSettings(){}
  async loadURL(u){await this.up;this.loading=1;try{await this.s('POST','/url',{url:u});await this.inject();this.hist++}finally{this.loading=0}return true}
  loadHTML(h){fs.mkdirSync('/tmp/sn/html',{recursive:true});const f='/tmp/sn/html/'+Math.random().toString(36).slice(2)+'.html';fs.writeFileSync(f,h);return this.loadURL('file://'+f)}
  async evaluateJavaScript(c){await this.up;return await this.x(c)??null}
  async callAsyncJavaScript(c,a={}){await this.up;const k=Object.keys(a);const r=await this.s('POST','/execute/async',{script:`var A=arguments,d=A[A.length-1];(async function(${k}){${c}}).apply(null,[].slice.call(A,0,-1)).then(v=>d([v]),e=>d(['ERR '+e]))`,args:Object.values(a)});if(/^ERR/.test(r[0]))throw new Error(r[0]);return r[0]}
  async takeSnapshot(){await this.up;return new Img(await this.s('GET','/screenshot'))}
  canGoBack(){return this.hist>1} goBack(){this.hist--;this.s('POST','/back',{})} goForward(){this.s('POST','/forward',{})} reload(){this.s('POST','/refresh',{})} dispose(){}
}
