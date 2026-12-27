// WebViewController on the real WebKit through wkview.py; timing of scripts, messages and about:blank as on the iPhone
import {spawn} from 'child_process'; import readline from 'readline'
const kids=[]; process.on('exit',()=>kids.forEach(k=>k.kill()))
globalThis.Img2=class{constructor(b){this.b=Buffer.from(b,'base64')} toPNGData(){const b=this.b;return{toUint8Array:()=>new Uint8Array(b),toBase64String:()=>b.toString('base64')}} getPixelData(){throw new Error('no')}}
globalThis.WebViewController=class{
  constructor(o){this.w=300;this.h=340;this.handlers={};this.wait=new Map();this.n=0;this.url=null
    const k=this.k=spawn('python3.12',['/tmp/sn/test/wkview.py',o?.settings?.customUserAgent??'Mozilla/5.0 (iPhone; CPU iPhone OS 18_7 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.7 Mobile/15E148 Safari/604.1'],{stdio:['pipe','pipe',process.env.WKERR?'inherit':'ignore'],env:{...process.env,DISPLAY:':77',LIBGL_ALWAYS_SOFTWARE:'1',WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS:'1',WEBKIT_DISABLE_COMPOSITING_MODE:'1'}}); kids.push(k); this.up=Promise.resolve()
    readline.createInterface({input:k.stdout}).on('line',l=>{let m;try{m=JSON.parse(l)}catch{return}
      if(m.i){const w=this.wait.get(m.i);this.wait.delete(m.i);w&&('e'in m?w[1](new Error(m.e)):w[0](m.r))}
      else if('msg'in m){if(process.env.WKLOG&&m.body[0]!='news'&&m.body[0]!='film')console.log('MSG',JSON.stringify(m.body).slice(0,120));Promise.resolve(this.handlers[m.msg]?.(m.body)).then(r=>this.s({do:'reply',n:m.n,r:r??null}))}
      else if(m.load){if(process.env.WKLOG)console.log('LOAD',m.load,m.uri);if(m.load=='finished'){this.loaded?.(true);this.loaded=null}} else if(m.fail){if(process.env.WKLOG)console.log('FAIL',m.fail,m.why);this.loaded?.(false);this.loaded=null}})}
  s(o){this.k.stdin.write(JSON.stringify(o)+'\n')}
  ask(o){return new Promise((a,b)=>{const i=++this.n;this.wait.set(i,[a,b]);this.s({...o,i})})}
  async size(w,h){this.w=w;this.h=h;this.s({do:'size',w,h})}
  async addScriptMessageHandler(n,f){this.handlers[n]=f;this.s({do:'handler',s:n})}
  async addUserScript(o){this.s({do:'script',s:o.source});return'1'} async setSettings(){}
  loadURL(u){this.loaded?.(false);const p=new Promise(r=>this.loaded=r);this.s({do:'url',s:u});return p}
  loadHTML(h){this.loaded?.(false);const p=new Promise(r=>this.loaded=r);this.s({do:'html',s:h});return p}
  async evaluateJavaScript(c){return await this.ask({do:'js',s:c})??null}
  async callAsyncJavaScript(c,a={}){return await this.ask({do:'js',s:Object.entries(a).map(([k,v])=>`var ${k}=${JSON.stringify(v)};`).join('')+c})??null}
  async takeSnapshot(o={}){return new Img2(await this.ask({do:'shot',w:Math.round((o.snapshotWidth??this.w)*3/2)}))}
  hist(){return this.ask({do:'can'}).then(r=>{this.can=r;return null})}
  canGoBack(){return !!this.can} goBack(){this.s({do:'back'});return true} goForward(){this.s({do:'forward'});return true} reload(){this.s({do:'reload'})} dispose(){}
}
