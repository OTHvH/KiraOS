/*
 * The program: what the Nokia's keys do, and what the Nokia shows. The same as Main.cs of the PC program,
 * with the iPhone's own web view in place of the hidden browser on the PC.
 * WebViewController, Device and Storage are there without an import.
 */
import { Road, Waiter } from "./road"
import { CODEC, PAGE, ENGINE, HOME, WHATSAPP, CLEAN, SOUND, FILM, LINK, HLS, MIC, ADS } from "./parts"
import { Call, Sound } from "./sound"
import { bytes64, in64 } from "./text"
import { nokiaCodec } from "./codec"

const K = { Up: 0, Right: 1, Down: 2, Left: 3, Ok: 4, LSoft: 5, RSoft: 6, Menu: 7, Back: 8, Call: 9, N0: 16, N9: 25, Star: 26, Hash: 27 }
const PHONE_ZOOM = [0.5, 2 / 3, 0.8, 1, 4 / 3], WIDE_ZOOM = [0.3, 0.5, 0.8, 1, 1.25]
const LETTERS = [" 0", ".,?!'@-/:1", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9"]
const SIGNS = "@./:-_,?!'\"()&%+=#*;$<>[]{}\\|~^"
const HIDDEN = 255                      /* the pointer, when there is none */
const FULL = 8100                       /* sound may use the last of that room */
const LATER = 1950                      /* ms that the pictures of a film wait for its sound */
const FILL = 7000                       /* so many bytes may be on their way: the Nokia has room for 8192 */
const COMPUTER = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Safari/605.1.15"

/* Every icon on the Nokia has its own tab, which stays as it was left */
const ICONS = ["main", "google", "whatsapp", "youtube", "gmail", "instagram"]
const HOMES = ["", "https://www.google.com/", "https://web.whatsapp.com/", "https://m.youtube.com/", "https://mail.google.com/mail/u/0/", "https://www.instagram.com/"]
const FIRST: [string, string][] = [["Google", "https://www.google.com"], ["WhatsApp Web", "https://web.whatsapp.com"],
  ["Wikipedia", "https://en.m.wikipedia.org"], ["BBC News", "https://www.bbc.com/news"], ["YouTube", "https://m.youtube.com"],
  ["Weather", "https://wttr.in/?0"]]

const now = () => Date.now()
const quote = (t: string) => JSON.stringify(t).replace(/</g, "\\u003c").replace(/\u2028|\u2029/g, " ")
const words = (e: any) => String(e?.message ?? e).slice(0, 90)
const clamp = (v: number, most: number) => Math.max(0, Math.min(most, v))
export function host(u: string) { const m = /^https?:\/\/([^/?#:]+)/i.exec(u); return m ? m[1].toLowerCase() : "" }

function home(h: string) { return /^(localhost|127\.|10\.|192\.168\.|169\.254\.|172\.(1[6-9]|2\d|3[01])\.)|\.local$/.test(h) }

/* The Nokia's fonts have only the simple letters */
export function plain(t: string) {
  return t.normalize("NFD").replace(/[\u2018\u2019]/g, "'").replace(/[\u201c\u201d]/g, "\"").replace(/[\u2013\u2014\u00b7\u2022]/g, "-")
    .replace(/\u2026/g, "...").replace(/\u00a0/g, " ").replace(/[^ -~]/g, "").trim()
}
function line(where: number, t: string) {
  const s = plain(t).slice(0, 60)
  return [76, where, s.length, ...Array.from(s, c => c.charCodeAt(0))]
}
export function address(t: string) {
  t = t.trim()
  if (/^https?:\/\//i.test(t)) return t
  if (!t.includes(" ") && !t.includes(":") && t.indexOf(".") > 0 && t.indexOf(".") < t.length - 1) return "https://" + t
  return "https://duckduckgo.com/?q=" + encodeURIComponent(t)
}
type Packed = { bytes: Uint8Array; sizes: number[]; tiles: number; packed: number; rough: boolean }

/* codec.js, in a web page of its own, where it is fast. If that page is gone, in this script. */
class Pictures {
  web: WebViewController
  fast = false
  private slow = nokiaCodec()
  private about = { rows: 272, films: false }
  constructor() {
    this.web = new WebViewController()
  }
  async load() {
    try {
      await this.web.setSettings({ inactiveSchedulingPolicy: "none", isScrollEnabled: false, bounces: false } as any)
    } catch (e) { console.log("engine: " + words(e)) }
    try {
      await soon(this.web.loadHTML(ENGINE.replace("/*CODEC*/", () => CODEC)), 8000)
      this.fast = await soon(this.web.evaluateJavaScript<number>("return nkBegin(272, false)"), 4000) === 1
      if (this.fast) await this.begin(this.about.rows, this.about.films)
    } catch (e) { this.fast = false; console.log("engine: " + words(e)) }
  }
  private async run(code: string): Promise<string | null> {
    if (!this.fast) return null
    const r = await soon(this.web.evaluateJavaScript<string>("return " + code), 3000)
    if (r === undefined || r === null) { this.fast = false; return null }
    return r
  }
  async begin(rows: number, films: boolean) {
    this.about = { rows, films }
    this.slow.begin(rows, films)
    await this.run(`nkBegin(${rows}, ${films})`)
  }
  /* gives how wide the picture really was */
  async page(image: UIImage, w: number, h: number, number: number): Promise<number> {
    if (this.fast) {
      const png = (image as any).toPNGBase64String?.() ?? image.toPNGData()?.toBase64String()
      if (!png) return 0
      if (png === this.last) return -1
      this.last = png
      const n = await soon(this.web.callAsyncJavaScript<number>("return await nkPage(png, w, h, number)", { png, w, h, number }), 3000)
      if (typeof n === "number") return n
      this.fast = false
      this.slow.begin(this.about.rows, this.about.films)
      this.restarted = true
    }
    const p: any = (image as any).getPixelData()
    if (!p) return 0
    const d: Uint8Array = p.data.toUint8Array()
    this.slow.page(p.width === w && p.height === h ? d : smaller(d, p.width, p.height, w, h), w, h)
    return p.width
  }
  /* A picture of a film alone, put on the last picture of the page. Places are parts of the page, 0 to 1. */
  async film(jpeg: string, at: number[], w: number, h: number, number: number): Promise<boolean> {
    if (!this.fast) return false
    return await soon(this.web.callAsyncJavaScript<number>("return await nkFilm(jpeg, at, w, h, number)", { jpeg, at, w, h, number }), 2000) === 1
  }
  private last = ""
  restarted = false                     /* what the Nokia has is not known any more */
  forget() { this.last = "" }
  private open(s: string): Packed { const o = JSON.parse(s); o.bytes = bytes64(o.bytes); return o }
  async paint(vx: number, vy: number, turned: number, budget: number, number: number): Promise<Packed | null> {
    if (!this.fast) return this.slow.paint(vx, vy, turned, budget, now())
    const s = await this.run(`nkPaint(${vx}, ${vy}, ${turned}, ${budget}, ${now()}, ${number})`)
    if (!s) { this.restarted = true; return null }
    return this.open(s)
  }
  async sharpen(room: number): Promise<Packed | null> {
    if (!this.fast) return this.slow.sharpen(room, now())
    const s = await this.run(`nkSharpen(${room}, ${now()})`)
    if (!s) { this.restarted = true; return null }
    return this.open(s)
  }
}
function smaller(d: Uint8Array, w: number, h: number, nw: number, nh: number) {
  const o = new Uint8Array(nw * nh * 4)
  for (let y = 0; y < nh; y++) for (let x = 0; x < nw; x++) {
    const a = (Math.floor((y + .5) * h / nh) * w + Math.floor((x + .5) * w / nw)) * 4, b = (y * nw + x) * 4
    o[b] = d[a]; o[b + 1] = d[a + 1]; o[b + 2] = d[a + 2]
  }
  return o
}
/* undefined when it takes too long or goes wrong */
function soon<T>(p: Promise<T>, ms: number): Promise<T | undefined> {
  return new Promise(done => {
    const t = setTimeout(() => done(undefined), ms)
    p.then(v => { clearTimeout(t); done(v) }, () => { clearTimeout(t); done(undefined) })
  })
}

/* The lists are kept twice: for this script, and where every script of the app can read them. A newer version that comes
   in as a script of its own finds them there; before 1.6 it began with nothing. */
const SHARED = { shared: true }
function kept(key: string): any {
  try { const v = Storage.get(key); if (Array.isArray(v)) return v } catch (e) { console.log(words(e)) }
  try { const v = (Storage as any).get("nokia." + key, SHARED); if (Array.isArray(v)) return v } catch (e) { console.log(words(e)) }
  return null
}
function keep(key: string, v: any) {
  try { Storage.set(key, v) } catch (e) { console.log(words(e)) }
  try { (Storage as any).set("nokia." + key, v, SHARED) } catch (e) { console.log(words(e)) }
}

let tabs = 0
class Tab {
  web: WebViewController
  title = ""; url = ""; view = ""; loading = false; editable = false; playing = false; onStart = false
  wide = false; zoomPhone = 2; zoomWide = 2; vx = 0; vy = 0; px = 120; py = 136
  /* What was asked for last. Until it is there, the old page still answers, and that must not count. */
  wants: "" | "page" | "start" = ""; wantsAt = 0
  id = "tab" + ++tabs
  wasAt = ""                            /* the address before */
  want(what: "" | "page" | "start") { this.wants = what; this.wantsAt = now() }
  constructor(public name: string, heard: (tab: Tab, what: string, a: string) => any) {
    if (name === "whatsapp") this.zoomPhone = 1
    this.web = new WebViewController({
      allowsInlineMediaPlayback: true, mediaTypesRequiringUserActionForPlayback: "none",
      settings: { inactiveSchedulingPolicy: "none", bounces: false, customUserAgent: name === "whatsapp" ? COMPUTER : null },
    } as any)
    this.ready = (async () => {
      const w = this.web
      try {
        await w.addScriptMessageHandler("nk", (b: any) => Array.isArray(b) ? heard(this, String(b[0]), String(b[1] ?? "")) ?? 1 : 1)
        this.source = (name === "whatsapp" ? "" : ADS + "\n") + SOUND + "\n" + FILM + "\n" + PAGE + "\n" + CLEAN + (name === "whatsapp" ? "\n" + MIC + "\n" + LINK + "\n" + WHATSAPP : "")
        await w.addUserScript({ source: this.source, injectionTime: "documentStart", forMainFrameOnly: false } as any)
      } catch (e) { console.log("tab: " + words(e)) }
    })()
  }
  ready: Promise<void>
  /* On its way to an address: how often it was tried, and when the next try is due */
  going = ""; tries = 0; nextAt = 0
  /* For keys: says what is wrong when the page did not take it. Where our part is missing in the page, it is put in. */
  async act(code: string): Promise<string> {
    const once = () => soon(this.web.evaluateJavaScript<string>("return window.nkp?(" + code + ",'ok'):'none'"), 2500)
    let a = await once()
    if (a === "none") { await soon(this.web.evaluateJavaScript("return (function(){" + this.source + "\n;return 1})()"), 3000); a = await once() }
    return a === "ok" ? "" : a === undefined ? "The page does not answer" : "Keys do not work on this page"
  }
  source = ""
  down = 0                              /* how far down the page is */
  unopened = ""                         /* an address that gave no page */
  news = 0                              /* when the page last said that it looks different */
  filmed = 0                            /* when a picture of a film came straight from the page */
  run(code: string, ms = 1500): Promise<string | undefined> {
    return soon(this.web.evaluateJavaScript<string>("return window.nkp?" + code + ":''"), ms)
  }
}

export class Program {
  tab: Tab
  tabs = new Map<string, Tab>()
  pictures: Pictures
  waiter: Waiter
  connected = false
  usedAt = 0                            /* the last key on the Nokia */
  touchedAt = 0                         /* the last finger or letter on the page, on the iPhone itself */
  shots = 0; shotTime = 0               /* for the page on the iPhone */
  trouble = ""
  width = 300; height = 340             /* of the web view now */
  redraw: () => void = () => {}
  viewKey: () => boolean = () => false  /* the Nokia's green key: shows or hides the page on the iPhone; gives if it is shown */
  /* signing in to WhatsApp */
  stage = ""; code = ""; stageAt = 0; slept = 0; signedAt = 0
  videoWay = ""; soundWay = ""; filmRate = 0

  private road: Road | null = null
  private stopped = false
  private signal: (() => void) | null = null
  private beat = now()

  private turned = 0; private film = false; private turnedAt = 0
  private vw = 240; private vh = 272; private scale = 0.8
  private ratio = 3; private shooting = 0; private shotAt = 0; private round = 0; private lively = 0; private changedAt = now()
  private stateAt = 0; private asking = 0; private clickedAt = 0; private cameNew = false; private failed = 0
  private message = ""; private messageUntil = 0
  private typing = false; private mode = 0; private multiKey = -1; private multiAt = 0; private multiN = 0
  private held = [0, 0, 0, 0]; private movedAt = 0; private scrollAt = 0; private hover = false
  private editing = false; private rowKey = -1; private rowAt = 0
  private layouts: Record<string, boolean> = {}
  private lastPage: [string, string] = ["", ""]; private place0 = { url: "", y: 0, now: false }     /* and how far down it was */
  private favourites: [string, string][]; private recent: [string, string][]
  private quit = false; private goneAt = 0
  private broken = 0                     /* when the way to the Nokia broke by itself: it goes on where it was */
  /* sound, and the Nokia's microphone */
  private sound = new Sound(); private call = new Call(); private micOn = false; private micSince = 0; private playsNow = false
  private turnAt = 0; private tries = 0; private again = false; private micBytes: Uint8Array[] = []; private micBusy = false; private tipped = false
  private keyAt = 0; private base = false; private filming = false; private filmAt = 0; private filmN = 0; private filmFrom = 0; private wantAt = 0; private said = ""; private byItself = 0; private linkAt = 0
  private  private coming: { at: number; number: number }[] = []; private pictureNumber = 0; private shown = 0
  /* the Nokia's screen */
  private screenful = 0                 /* counts how often everything began anew */
  private queue: Uint8Array[] = []; private painting = false; private first = false; private sharp = true; private wantAll = false
  private shownTop = ""; private shownBottom = ""; private shownX = -1; private shownY = -1; private blank = 0
  private paintedX = -1; private paintedY = -1; private doneAt = 0; private startAt = 0; private startBytes = 0; private measuring = false; private speed = 60

  constructor() {
    this.pictures = new Pictures()
    this.waiter = new Waiter(() => this.wake())
    this.favourites = kept("favourites") ?? FIRST
    this.recent = kept("recent") ?? []
    this.tab = this.tabFor("main")
  }

  // ---- the way through the program ----
  private wake() { this.signal?.() }
  private sleep(ms: number) {
    return new Promise<void>(done => {
      const t = setTimeout(end, ms), self = this
      function end() { clearTimeout(t); self.signal = null; done() }
      this.signal = end
    })
  }
  async run() {
    await this.pictures.load()
    this.start(false)
    this.waiter.begin()
    while (!this.stopped) {
      const gap = now() - this.beat
      this.beat = now()
      if (gap > 4000) this.returned()
      try { await this.step() } catch (e) { this.trouble = words(e); console.log("step: " + words(e)) }
      const busy = this.connected && (this.lively > now() || this.queue.length > 0 || this.moving() || this.multiKey >= 0)
      await this.sleep(busy ? 15 : this.connected ? 60 : 300)
    }
  }
  stop() {
    this.stopped = true
    if (this.road?.alive) this.road.screen([88])
    this.waiter.end()
    for (const t of this.tabs.values()) try { t.web.dispose() } catch { /* gone */ }
    try { this.pictures.web.dispose() } catch { /* gone */ }
  }
  /* The app stood still, because something else was on the iPhone. Its connections are dead without saying so. */
  returned(sure = true) {
    if (!sure && now() - this.beat < 4000) return       /* it went on all the time */
    this.beat = now()
    if (this.road) this.broken = now()
    this.shooting = this.asking = 0
    this.painting = false
    this.waiter.begin()
    this.pictures.load().then(() => { this.wantAll = true })
    this.busy(3000)
  }

  private async step() {
    const r = this.waiter.road
    if (r && r !== this.road && r.open) await this.begin(r)
    if (this.road && !this.road.alive) this.over()
    if (!this.road) {
      if (this.goneAt && now() - this.goneAt > 10000) { this.goneAt = 0; this.rest(this.tab) }
      if (this.pictures.fast && this.connected) this.connected = false
      /* somebody signs in on the iPhone: that goes on without the Nokia, too */
      if (this.signingIn && now() > this.linkAt) { this.linkAt = now() + 900; this.link(this.tab) }
      return
    }
    for (let k = this.road.key(); k; k = this.road.key()) { this.usedAt = this.keyAt = now(); await this.key(k.code, k.down); if (!this.road) return }
    if (this.signing !== this.signingIn) { if (this.signing) this.tab.vx = this.tab.vy = 0; this.layout() }
    this.opening(); this.wantFilms(); this.move(); this.multi(false); this.microphone(); this.hear(); this.shoot(); this.ask(); this.paint()
    if (this.quit) { this.leaveNokia(); return }
    const road = this.road
    if (road) road.ask(this.micOn ? 40 : this.moving() ? 100 : road.waiting > 0 ? 80 : this.lively > now() ? 400 : 1500)
    if (road && road.silent > 15000) { this.broken = now(); road.close(); this.over() }
  }
  private async begin(r: Road) {
    this.micOff(true)
    this.road = r; this.goneAt = 0
    r.heardMic = b => this.recorded(b)
    this.tipped = false; this.sound.clear()
    this.connected = true
    this.quit = this.typing = this.editing = false
    this.held = [0, 0, 0, 0]; this.multiKey = this.rowKey = -1
    if (this.turned) { this.tab.run("nkp.film(0)"); this.turned = 0; this.film = false }
    this.speed = 60
    this.usedAt = this.changedAt = now()
    this.blank = r.blank
    this.fresh()
    const name = ICONS[r.site] ?? "main"
    const goOn = now() - this.broken < 3600000 && this.tab.name === name && /^http/.test(this.tab.url)
    const long = now() - this.broken > 4000
    this.broken = 0
    if (goOn) { this.layout(); if (long) { this.message = "Where you were.   0 = Start"; this.messageUntil = now() + 4000 } }
    else if (name === "main") { this.use("main"); this.start(false) }
    else { const isNew = this.use(name); if (isNew || !this.tab.url) this.go(HOMES[r.site]) }
    this.busy(2500)
    this.redraw()
  }
  /* Everything has to be drawn anew on the Nokia */
  private fresh() {
    this.screenful++
    this.queue = []; this.first = false; this.sharp = true; this.shownX = this.paintedX = -1; this.shownTop = this.shownBottom = "\n"
    this.measuring = false; this.wantAll = false
    this.pictures.begin(this.turned ? 320 : 272, this.road?.films ?? false)
    this.cameNew = true
    this.pictures.forget()
  }
  private over() {
    this.micOff(true)
    if (!this.quit && !this.broken) this.broken = now()         /* the red key, or the way broke: next time it goes on there */
    this.road = null; this.goneAt = now()
    this.sound.clear()
    this.connected = false
    this.queue = []
    this.save()
    this.redraw()
  }
  private leaveNokia() {                /* Browser closes on the Nokia */
    const r = this.road
    this.micOff(true)
    if (!r) { this.quit = false; return }
    r.screen([88])
    setTimeout(() => r.close(), 1500)
    this.waiter.road = null
    this.over()
    this.quit = false; this.broken = 0
  }

  // ---- tabs and pages ----
  private tabFor(name: string) {
    let t = this.tabs.get(name)
    if (!t) { t = new Tab(name, (tab, what, a) => this.heard(tab, what, a)); this.tabs.set(name, t) }
    return t
  }
  /* What plays in a page that nobody sees stops; a call goes on */
  private rest(t: Tab) { t.web.evaluateJavaScript("return window.nkRest?nkRest():0").catch(() => {}) }
  private use(name: string) {
    const isNew = !this.tabs.has(name)
    if (this.tab.name === name) return isNew
    this.rest(this.tab)
    if (this.turned) this.turn(0)
    this.tab = this.tabFor(name)
    this.typing = false; this.multiKey = -1
    this.left()
    this.layout()
    return isNew
  }
  private get sw() { return this.turned ? 320 : 240 }
  private get sh() { return this.turned ? 240 : 272 }
  private layout() {
    const t = this.tab, s = this.scale = t.wide ? WIDE_ZOOM[t.zoomWide] : PHONE_ZOOM[t.zoomPhone]
    const signing = this.signing = this.signingIn       /* that page of WhatsApp needs 580 */
    this.width = t.wide ? Math.max(800, Math.ceil(this.sw / s)) : signing ? 600 : Math.round(this.sw / s)
    this.height = t.wide ? Math.max(600, Math.ceil(this.sh / s)) : signing ? 680 : Math.round(this.sh / s)
    this.vw = Math.max(this.sw, Math.round(this.width * s)); this.vh = Math.max(this.sh, Math.round(this.height * s))
    t.vx = clamp(t.vx, this.vw - this.sw); t.vy = clamp(t.vy, this.vh - this.sh)
    this.left(); this.busy(1500)
    this.redraw()
  }
  private left() { this.round++; this.base = this.filming = false; this.filmAt = 0; this.shooting = 0; this.asking = 0; this.shotAt = now(); this.stateAt = now() + 150; this.pictures.forget(); this.coming = [] }
  private busy(ms: number) { this.lively = Math.max(this.lively, now() + ms) }
  private tell(t: string) { this.message = t; this.messageUntil = now() + 1800; this.busy(300) }

  /* WhatsApp is open but nobody has signed in yet. That is done on the iPhone. */
  get signingIn() { return this.tab.name === "whatsapp" && host(this.tab.url) === "web.whatsapp.com" && !this.tab.view && this.stage !== "in" }
  get asksNumber() { return this.signingIn && /^(qr|number|code)$/.test(this.stage) }
  private signing = false
  /* How far the signing in is; link.js looks at the page */
  private link(b: Tab) {
    if (!this.signingIn && !this.stage) return
    soon(b.web.evaluateJavaScript<string>("return window.nkLink?nkLink():''"), 2000).then(s => {
      if (!s) return
      const [stage, code, gap] = JSON.parse(s) as [string, string, number], t = now()
      this.slept = Math.round(gap / 1000)
      if (stage && (stage !== this.stage || code !== this.code)) {
        if (stage === "in" && this.stage && this.stage !== "loading") this.signedAt = t
        this.stage = stage; this.code = code; this.stageAt = t
        if (stage === "code") b.web.evaluateJavaScript("return window.nkBeat?(nkBeat(),1):0").catch(() => {})
        this.trouble = ""
        this.redraw(); this.busy(1500)
      }
      if (stage === "in") { if (t - this.stageAt > 60000) this.stage = ""; return }
      if (stage === "qr" && this.byItself < 3 && t - this.stageAt > 1200) { this.byItself++; this.stageAt = t; this.byNumber().then(ok => { if (ok) this.byItself = 9 }) }
    })
  }
  newCode() { this.stage = this.code = ""; this.byItself = 0; this.tab.web.reload(); this.busy(5000) }
  /* Goes to WhatsApp's "Log in with phone number"; false when it is not there */
  async byNumber() {
    const s = await soon(this.tab.web.evaluateJavaScript<string>(`return (function(){
      var l=[].filter.call(document.querySelectorAll('a,button,[role=button]'),function(e){var r=e.getBoundingClientRect(),t=e.innerText||'';return r.left>=0&&r.width>20&&t.length<70&&/phone number|numero di telefono|num[eé]ro de t[eé]l[eé]phone|رقم/i.test(t)});
      if(!l[0])return '0';l[0].scrollIntoView({block:'center'});l[0].click();return '1'})()`), 2500)
    this.busy(3000)
    return s === "1"
  }
  /* The page as on a computer or as on a phone, from the iPhone */
  widen() { const b = this.tab; b.wide = !b.wide; b.vx = b.vy = 0; this.layout() }
  /* Text typed on the iPhone, for the Nokia */
  open(t: string) { if (t.trim()) this.go(t) }
  private go(t: string) {
    t = address(t)
    if (host(t) === "web.whatsapp.com") {       /* it has to be open only once, and it stays as it is */
      const isNew = this.use("whatsapp")
      if (!isNew && host(this.tab.url) === "web.whatsapp.com") return
    } else if (this.tab.name === "whatsapp" || this.tab.name === "main") this.use("main")
    const b = this.tab, wide = this.layouts[host(t)] ?? false
    b.vx = b.vy = 0; b.wide = wide; b.onStart = false; b.title = host(t); b.wasAt = b.url === t ? "" : b.url; b.url = t; b.loading = true; b.editable = false
    b.want("page")
    this.typing = false; b.unopened = ""
    if (this.place0.url === t && this.place0.y > 0) this.place0.now = true
    this.layout()
    b.going = t; b.tries = this.way; b.nextAt = now()
    this.opening()
  }
  /* An address is asked for in one way, and when nothing comes, in the next. What worked is the first way next time.
     0: as Scripting does it. 1: the page that is there goes to it. 2: a web view that is new. */
  private way = 0
  private opening() {
    const b = this.tab, t = now(), u = b.going
    if (!u) return
    if (b.wants !== "page") { b.going = ""; return }
    if (t < b.nextAt) return
    const n = b.tries++
    if (n > 2) { b.nextAt = t + 60000; this.unopened(b, u); return }
    b.nextAt = t + [5500, 5500, 14000][n]
    this.busy(6000)
    if (n) { this.message = "Trying again:  " + host(u); this.messageUntil = t + 4000 }
    const sooner = (e: any) => { if (e) console.log("page: " + words(e)); if (b.going === u && b.tries === n + 1) b.nextAt = Math.min(b.nextAt, now() + 900) }
    if (n === 1) { b.web.evaluateJavaScript(`return (setTimeout(function(){location.href=${quote(u)}},0),1)`).catch(sooner); return }
    let w = b
    if (n === 2) {
      w = new Tab(b.name, (tab, what, a) => this.heard(tab, what, a))
      w.title = b.title; w.url = b.url; w.wide = b.wide; w.zoomPhone = b.zoomPhone; w.zoomWide = b.zoomWide; w.loading = true
      w.going = u; w.tries = b.tries; w.nextAt = b.nextAt; w.want("page"); b.going = ""
      this.tabs.set(b.name, w); this.tab = w
      this.layout()
      setTimeout(() => { try { b.web.dispose() } catch { /* gone */ } }, 1500)
    }
    const late = (e: any) => { if (e) console.log("page: " + words(e)); if (w.going === u && w.tries === n + 1) w.nextAt = Math.min(w.nextAt, now() + 900) }
    w.ready.then(() => w.web.loadURL(u)).then(ok => { if (ok === false) late("") }, late)
  }
  /* No way led there. The Nokia says why, as far as the iPhone knows */
  private async unopened(b: Tab, u: string) {
    b.going = ""; b.want(""); b.loading = false; b.unopened = u
    const say = (t: string) => { if (b.unopened !== u || b !== this.tab) return; this.message = t; this.messageUntil = now() + 15000; this.busy(500) }
    say("Did not open.  7 again  0 Start")
    const no = async (a: string) => { try { return await soon((globalThis as any).fetch(a, { method: "HEAD" }).then(() => ""), 6000) ?? "timed out" } catch (e) { return words(e) || "failed" } }
    if (typeof (globalThis as any).fetch !== "function") return
    const why = await no(u)
    if (!why) return
    if (await no("https://www.apple.com/")) say("The iPhone has no internet now")
    else say(/timed out/i.test(why) ? "This website does not answer" : /host|resolve|not found|DNS/i.test(why) ? "No website at this address" : /secur|certif|SSL|TLS/i.test(why) ? "This website is not safe: not opened" : "Did not open.  7 again  0 Start")
  }
  start(focus: boolean) {
    if (this.tab.unopened) { this.tab.unopened = ""; this.messageUntil = 0 }
    this.tab.going = ""
    this.save()
    if (/^http/.test(this.tab.url) && this.tab.name === "main") {
      const u = this.tab.url
      this.lastPage = [this.tab.title, u]
      this.place0 = { url: u, y: this.tab.down, now: false }
    }
    this.use("main")
    if (this.turned) this.turn(0)
    const b = this.tab
    b.vx = b.vy = 0; b.px = 120; b.py = 136; b.wide = false; b.zoomPhone = 2; b.onStart = true; b.title = "Start"; b.url = ""; b.loading = b.editable = false
    b.want("start")
    this.typing = this.editing = false; this.rowKey = -1
    this.layout()
    const look = (this.road?.look ?? []).map(c => [(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31].map(v => Math.floor(v).toString(16).padStart(2, "0")).join("")).join("")
    const data = quote(JSON.stringify({ look, list: this.favourites, last: this.lastPage, recent: this.recent, focus }))
    const html = HOME.replace(/var d=\{\};try\{.*?catch\(e\)\{\}/, () => "var d=JSON.parse(" + data + ");").replace('id="q" ', 'id="q" inputmode="none" data-nkmode="" ')
    b.ready.then(() => b.web.loadHTML(html)).catch(e => console.log("start: " + words(e)))
    this.clickedAt = focus ? now() : 0
    this.busy(2500)
  }
  private short(t: string, u: string) { const s = plain(t).replace(/=/g, "-").slice(0, 24).trim(); return s || host(u) }
  private visited(t: string, u: string) {       /* each website once, with the page that was open last */
    if (host(u).startsWith("accounts.")) return
    const n = this.short(t, u)
    if (this.recent[0]?.[1] === u && this.recent[0][0] === n) return
    this.recent = [[n, u] as [string, string], ...this.recent.filter(f => host(f[1]) !== host(u))].slice(0, 12)
  }
  private save() { keep("recent", this.recent); keep("favourites", this.favourites) }

  private heard(tab: Tab, what: string, a: string): any {
    if (what === "sound") {             /* the answer says if a Nokia plays it; without one the iPhone does */
      if (!this.road) return 0
      const s = Sound.read(a)
      if (!s || tab !== this.tab && this.micOn) return 1
      if (!this.micOn) this.sound.put(s.bytes, s.how)
      else if (s.how === "!") for (const p of this.call.take(s.bytes, s.loud, this.road.quick && this.road.micState !== 4 ? 950 : 1950)) this.sound.put(p, "!")
      this.wake()
      return 1
    }
    if (what === "news") { tab.news = now(); if (tab === this.tab) this.wake(); return 1 }
    if (what === "sound?") return this.road ? 1 : 0
    if (what === "get") return this.fetched(a)
    if (what === "film") { this.filmed(tab, a); return 1 }
    if (what === "hls") return this.player(tab, a === "1")
    if (what === "nosound") { this.soundWay = "no (" + a + ")"; if (tab === this.tab) { this.message = "No sound from this one: " + a; this.messageUntil = now() + 5000 } }
    else if (what === "again") { if (tab === this.tab) this.tell("No sound: loading again") }
    else if (what === "way") this.drawn(tab, a)
    else if (what === "sideways") { if (tab === this.tab && this.road && !this.turned && now() - this.keyAt < 4000) this.turn(1) }
    else if (what === "mic") { if (tab.name === "whatsapp") { if (a === "1") this.micStart(); else this.micOff(false) } }
    else if (what === "touch") { this.touchedAt = now(); this.busy(1500) }
    else if (what === "go" && (tab.onStart || tab.going || tab.unopened || tab.name === "whatsapp") && tab === this.tab) this.go(a)
    else if (what === "popup" && !tab.onStart) this.tell("Pop-up stopped")
    else if (what === "alert" && tab === this.tab) { this.message = a.slice(0, 60); this.messageUntil = now() + 6000 }
  }

  // ---- films. The iPhone leaves them out of its pictures, so film.js in the page draws them; see there ----
  /* While a film plays and no key is used, its pictures come straight from the page */
  private wantFilms() {
    const t = now(), b = this.tab
    if (t < this.wantAt) return
    this.wantAt = t + 600
    if (b.onStart || this.typing || this.micOn || !this.pictures.fast || t - this.keyAt < 3500) return
    b.web.evaluateJavaScript(`return window.nkWant?(nkWant(1500,${this.scale},${this.filmGap}),1):0`).catch(() => {})
  }
  /* ms between two pictures of a film: not more than the way to the Nokia can carry, that only makes the iPhone warm */
  private get filmGap() { return Math.round(Math.max(100, Math.min(250, this.filmBytes / Math.max(15, this.speed)))) }
  private filmBytes = 4000
  private filmed(tab: Tab, a: string) {
    const t = now(), i = a.indexOf("|")
    tab.filmed = t
    if (tab !== this.tab || !this.base || this.filming || this.shooting || t - this.keyAt < 3000) return
    let at: number[]
    try { at = JSON.parse(a.slice(0, i)) } catch { return }
    const round = this.round, number = ++this.pictureNumber
    this.filming = true
    this.pictures.film(a.slice(i + 1), at, this.vw, this.vh, number).then(ok => {
      if (round !== this.round) return
      this.filming = false
      if (!ok) { this.base = false; return }
      this.pictures.forget(); this.filmAt = now()
      if (t - this.filmFrom > 3000) { this.filmRate = t - this.filmFrom < 6000 ? this.filmN * 1000 / (t - this.filmFrom) : 0; this.filmFrom = t; this.filmN = 0 }
      this.filmN++
      this.coming.push({ at: t, number })
      this.wake()
    })
  }
  private drawn(tab: Tab, a: string) {
    this.videoWay = a
    if (tab !== this.tab) return
    if (a[0] === "X") { this.message = "Video fault: " + a.slice(2); this.messageUntil = now() + 8000 }
    else if (a !== this.said) { this.message = "Video picture: way " + a; this.messageUntil = now() + 2500 }
    this.said = a
  }
  /* hls.js, for a page with a film that the iPhone's own player keeps to itself */
  private async player(tab: Tab, inPage: boolean): Promise<any> {
    if (!inPage) return HLS
    try {
      return await tab.web.evaluateJavaScript("return window.nkHls?1:(function(){var module={exports:{}},exports=module.exports;\n" + HLS + "\n;Object.defineProperty(window,'nkHls',{value:module.exports});return 1})()")
    } catch (e) { console.log("player: " + words(e)); return 0 }
  }

  /* Pieces of films with their sound, for sound.js, where the page itself may not read them. Only what the page plays anyway. */
  private async fetched(a: string) {
    try {
      const [url, part, from] = JSON.parse(a) as string[]
      if (!/^https?:/i.test(url) || home(host(url)) && !home(host(from))) return null     /* no page looks around in the home network */
      const agent = await soon(this.tab.web.evaluateJavaScript<string>("return navigator.userAgent"), 1500)
      const r = await fetch(url, { headers: { ...(part ? { Range: part } : {}), Referer: from, ...(agent ? { "User-Agent": agent } : {}) } } as any)
      if (!r.ok || part && r.status !== 206) return null
      return in64(new Uint8Array(await r.arrayBuffer()))
    } catch (e) { console.log("piece: " + words(e)); return null }
  }

  // ---- sound. It goes before pictures: a late picture is no harm, late sound is a gap ----
  private hear() {
    const r = this.road!
    this.turns()
    for (let p = this.sound.next; p && r.alive; p = this.sound.next) {
      if (this.micOn && !this.playsNow) { this.sound.clear(); break }
      if (r.waiting + p.length > FULL) break
      this.sound.gone()
      r.screen(p)
    }
    if (!this.tipped && this.sound.playing && this.tab.playing && !this.turned && !this.typing && this.tab.name !== "whatsapp" && now() - this.sound.since > 500) {
      this.tipped = true; this.message = "# = picture sideways"; this.messageUntil = now() + 5000
    }
  }

  // ---- the Nokia's microphone, for WhatsApp ----
  private toMic(t: string) { return this.tabs.get("whatsapp")?.web.evaluateJavaScript<string>(`return window.nkMicRaw?nkMicRaw('${t}'):'0'`).catch(() => "0") }
  private micStart() {
    const r = this.road
    if (this.micOn) return
    if (!r) { this.toMic(""); this.trouble = "Open WhatsApp on the Nokia to speak"; return }
    r.mic = true; r.micHeard = 0; r.micState = 0
    this.call.begin(); this.playsNow = this.again = false; this.micBytes = []
    this.micOn = true; this.micSince = now(); this.tries = 0
    this.speak()
    this.tell("Speak now")
  }
  private speak() { const r = this.road; if (!r) return; r.micState = 0; this.turnAt = now(); r.screen([77, 1]) }
  /* In a call the Nokia plays or records, never both */
  private turns() {
    if (!this.micOn || !this.road) return
    this.call.look()
    const l = this.call.listening
    if (l === this.playsNow) return
    this.playsNow = l; this.tries = 0
    if (l) { this.road.micState = 0; this.turnAt = now(); this.road.screen([77, 2]) } else { this.sound.clear(); this.speak() }
  }
  private micOff(tell: boolean) {
    if (!this.micOn) return
    this.micOn = false
    if (this.call.live) this.sound.clear()
    this.call.end()
    const r = this.road
    if (r) { r.mic = false; if (r.alive) r.screen([77, 0]) }
    if (tell) this.toMic("")
  }
  private microphone() {
    const r = this.road
    if (!this.micOn || !r) return
    if (!r.micHeard && now() - this.micSince > 4000) { this.micOff(true); this.message = "First update the card at the PC"; this.messageUntil = now() + 5000 }
    else if (r.micState === 2 && !this.playsNow && now() - this.turnAt > 400) {
      if (this.call.live && this.tries < 8) { this.tries++; this.speak() } else { this.micOff(true); this.tell("The microphone is busy") }
    }
    if (this.micBusy || !this.micBytes.length) return
    let n = 0
    for (const b of this.micBytes) n += b.length
    const all = new Uint8Array(n)
    n = 0
    for (const b of this.micBytes) { all.set(b, n); n += b.length }
    this.micBytes = []; this.micBusy = true
    if (this.again) { this.again = false; this.toMic("-") }
    soon(Promise.resolve(this.toMic(in64(all))), 3000).then(v => { this.micBusy = false; if (this.call.on) this.call.mine(Number(v) || 0) })
  }
  private recorded(b: Uint8Array) {
    if (!this.micOn) return
    if (this.road?.micState !== 1) { this.again = true; this.micBytes = []; return }
    if (b.length) this.micBytes.push(b)
  }

  // ---- pictures and the state of the page ----
  private shoot() {
    const t = now(), b = this.tab, busy = this.lively > t
    if (this.shooting && t - this.shooting > 4000) this.shooting = 0
    /* when nothing moves, less and less often: that spares the iPhone's battery */
    const quiet = t - Math.max(this.changedAt, this.usedAt), film = this.base && t - b.filmed < 700 && t - this.keyAt > 3000 && !(this.filmAt && t - this.filmAt > 1500), pace = b.playing && !this.moving() && t - this.keyAt > 500 ? 140 : busy ? 60 : b.loading ? 250 : quiet < 60000 ? 300 : 1000
    /* the page says when it looks different; then for a moment more, because things slide. Else only a look now and then */
    const moved = b.news >= this.shotAt - 700 || t - this.usedAt < 700 || b.loading || b.playing || !this.base, every = film ? 6000 : moved ? pace : busy ? 700 : quiet < 60000 ? 2500 : 5000
    /* the sound of what plays is heard late on the Nokia: then its pictures wait too, but not right after a key */
    const wait = this.pictures.fast && this.sound.late && b.playing && !this.micOn && !this.typing && t - this.sound.since > 1000 && t - this.keyAt > 2500 ? LATER : 0
    while (this.coming.length && (this.coming[0].at + wait <= t)) { this.shown = this.coming.shift()!.number; this.cameNew = true }
    if (this.shooting || this.filming || !wait && !b.playing && (this.painting || this.queue.length || this.cameNew) || t - this.shotAt < every) return
    const round = ++this.round, vw = this.vw, vh = this.vh
    this.shooting = this.shotAt = t
    ;(async () => {
      const image = await soon(b.web.takeSnapshot({ snapshotWidth: vw / this.ratio } as any), 3500)
      if (round !== this.round) return
      if (!image) {
        if (++this.failed === 6) this.trouble = "The iPhone gives no picture of the page"
        this.shooting = 0; return
      }
      this.failed = 0
      const number = ++this.pictureNumber, n = await this.pictures.page(image, vw, vh, number)
      if (round !== this.round) { this.pictures.forget(); return }      /* too late: the next one counts, even if it looks the same */
      if (n > 0) {
        if (Math.abs(n - vw) > 1) this.ratio = Math.max(1, Math.min(4, Math.round(this.ratio * n / vw * 2) / 2))
        this.coming.push({ at: t, number }); this.base = true; this.filmAt = 0; this.shots++; this.shotTime += now() - t
      }
      this.shooting = 0
      this.wake()
    })().catch(e => { this.trouble = "Picture: " + words(e); if (round === this.round) this.shooting = 0 })
  }
  private ask() {
    const t = now(), b = this.tab
    if (t < this.stateAt || this.asking && t - this.asking < 2500) return
    const quiet = t - this.usedAt > 20000 && !b.loading
    this.stateAt = t + (this.lively > t ? 250 : quiet ? 2500 : 900)
    const round = this.asking = t
    if (b.name === "whatsapp") this.link(b)
    b.run("nkp.state()").then(s => {
      if (this.asking !== round) return
      this.asking = 0
      if (s && b === this.tab) this.told(JSON.parse(s))
      this.wake()
    }).catch(() => {})
  }
  private told(l: any[]) {
    const b = this.tab, u = String(l[1]), started = !!l[5]
    if (b.wants && now() - b.wantsAt < 25000) {
      if (b.wants === "page" ? started || !/^http/.test(u) || !!b.wasAt && u === b.wasAt : !started) { this.busy(300); return }
    }
    b.want("")
    b.down = Number(l[7]) || 0
    if (!started && !/^http/.test(u)) { if (b.onStart || b.loading || b.unopened) return; this.leave(); return }
    b.view = String(l[4]); b.editable = !!l[3]; b.loading = !!l[2]; b.playing = !!l[6] || now() - b.filmed < 1500
    b.onStart = started
    if (!started && b.going) { this.way = Math.min(1, b.tries - 1); b.going = ""; if (this.message.startsWith("Trying again")) this.messageUntil = 0 }
    if (this.place0.now && u === this.place0.url && !b.loading) { this.place0.now = false; b.web.evaluateJavaScript(`return (scrollTo(0,${this.place0.y}),1)`).catch(() => {}); this.busy(800) }
    if (started) { b.title = "Start"; b.url = "" }
    else {
      b.title = String(l[0]).trim() || host(u)
      const wide = this.layouts[host(u)]
      if (host(u) !== host(b.url) && wide !== undefined && wide !== b.wide) { b.wide = wide; b.vx = b.vy = 0; this.layout() }
      b.url = u
      if (/\/sorry\//.test(u) && /(^|\.)google\./.test(host(u))) this.otherSearch(u)
      else if (!b.loading && b.name === "main") this.visited(b.title, u)
    }
    /* turned before the film was there */
    if (this.turned && !this.film && b.playing && now() - this.turnedAt > 1200 && now() - this.turnedAt < 12000) b.run("nkp.film(1)").then(v => { if (this.turned && v === "1") this.film = true })
    if (b.loading || b.playing) this.busy(b.playing ? 1200 : 600)
    if (!b.editable) { if (this.typing) { this.multi(true); this.typing = false } }
    else if (!this.typing && this.clickedAt && now() - this.clickedAt < 3000) { this.typing = true; this.clickedAt = 0 }
  }
  /* Google wants to know if this is a person. That cannot be done well on the Nokia, so the same search goes elsewhere. */
  private otherSearch(u: string) {
    const c = /[?&]continue=([^&#]*)/.exec(u), q = c && /[?&]q=([^&#]*)/.exec(decodeURIComponent(c[1]))
    this.go("https://duckduckgo.com/" + (q ? "?q=" + q[1] : ""))
    this.tell("Google asks for a test: other search")
  }

  // ---- keys ----
  private moving() { return this.held.some(v => v > 0) }
  private async key(code: number, down: boolean) {
    const b = this.tab
    if (code === K.Call) { if (down) { this.tell(this.viewKey() ? "Now use it on the iPhone" : "The iPhone is black") } return }
    if (this.turned && code < 4) code = (code + (this.turned === 1 ? 3 : 1)) % 4
    if (this.turned && this.film) {
      if (!down) return
      if (code === K.Left || code === K.Right) { b.run(`nkp.seek(${code === K.Left ? -10 : 10})`); this.busy(2500); return }
      if (code === K.Ok || code === K.N0 + 5) { b.run("nkp.seek(0)"); this.busy(2500); return }
      if (code === K.Star) { this.turn(3 - this.turned); return }
      if (code === K.Hash || code === K.Back || code === K.RSoft) { this.turn(0); return }
      if (code < 4 || code > K.N0 && code <= K.N9) return
    }
    if (code < 4) {
      const side = code === K.Left || code === K.Right
      if (b.onStart && !(this.typing && side)) {
        if (!down) { if (this.rowKey === code) this.rowKey = -1; return }
        if (this.typing) { this.multi(true); this.typing = false; this.clickedAt = 0 }
        this.row(code); this.rowKey = code; this.rowAt = now() + 450
        return
      }
      if (this.typing && side) {
        if (down) { this.multi(true); this.press(code === K.Left ? "ArrowLeft" : "ArrowRight") }
        return
      }
      if (down) {
        if (this.typing) { this.multi(true); this.typing = false; this.clickedAt = 0 }
        this.held[code] = this.movedAt = now(); this.scrollAt = this.edgeAt = 0
        this.stepTo(code, 5)
      } else if (this.held[code]) { if (now() - this.held[code] > 300) this.longWay = true; this.held[code] = 0; if (!this.moving()) this.hover = true }
      return
    }
    if (!down) return
    if (this.typing) {
      if (code >= K.N0 && code <= K.N9) { this.digit(code - K.N0); return }
      if (code === K.Star) { this.cycle(100, SIGNS); return }
      if (code === K.Hash) { this.multi(true); this.mode = (this.mode + 1) % 3; return }
      if (code === K.Ok && b.onStart) { this.multi(true); await this.typed(); return }
      if (code === K.Ok) { this.multi(true); this.press("Enter"); this.stateAt = now() + 200; this.clickedAt = now(); return }
      if (code === K.RSoft) { if (this.multiKey >= 0) this.multiKey = -1; else this.press("Backspace"); return }
      if (code === K.Back) { this.multi(true); this.typing = false; this.clickedAt = 0; return }
      this.multi(true)
    }
    if (b.onStart && await this.startKey(code)) return
    switch (code) {
      case K.Ok: case K.N0 + 5: this.click(); break
      case K.LSoft:
        if (b.name === "whatsapp" && b.view === "chat") {
          if (await b.run("(window.nkWrite?nkWrite():'0')", 700) === "1") { this.typing = b.editable = true; this.stateAt = now() + 200; this.busy(900) }
        } else this.start(b.name !== "whatsapp")
        break
      case K.Menu: case K.N0: this.start(false); break
      case K.RSoft: case K.Back: case K.N0 + 4:
        if (this.turned && code !== K.N0 + 4) this.turn(0)
        else if (b.onStart) this.quit = true
        else await this.back()
        break
      case K.N0 + 6: try { b.web.goForward() } catch { /* nothing there */ } this.busy(4000); break
      case K.N0 + 2: this.wheel(0, -200); break
      case K.N0 + 8: this.wheel(0, 200); break
      case K.N0 + 1: this.zoom(-1); break
      case K.N0 + 3: this.zoom(1); break
      case K.N0 + 7: if (b.unopened) { this.messageUntil = 0; this.go(b.unopened); break } b.web.reload(); this.busy(3000); this.tell("Loading again"); break
      case K.N9:
        if (b.onStart) break
        b.wide = this.layouts[host(b.url)] = !b.wide
        b.vx = b.vy = 0
        try { await b.web.setSettings({ customUserAgent: b.wide || b.name === "whatsapp" ? COMPUTER : null }) } catch { /* only the size changes */ }
        this.layout(); b.web.reload(); this.busy(4000); this.tell(b.wide ? "Computer page" : "Phone page")
        break
      case K.Star: if (this.micOn) { this.call.me(); break } if (this.turned) this.turn(3 - this.turned); else this.favourite(); break
      case K.Hash: if (!b.onStart) this.turn(this.turned ? 0 : 1); break
    }
  }
  private zoom(d: number) {
    const b = this.tab, cx = (b.vx + b.px) / this.scale, cy = (b.vy + b.py) / this.scale
    if (b.wide) b.zoomWide = clamp(b.zoomWide + d, 4); else b.zoomPhone = clamp(b.zoomPhone + d, 4)
    this.layout()
    if (b.wide) { b.vx = clamp(Math.floor(cx * this.scale - b.px), this.vw - this.sw); b.vy = clamp(Math.floor(cy * this.scale - b.py), this.vh - this.sh) }
    this.tell("Size " + Math.round(this.scale * 100) + "%")
  }
  private async back() {
    const b = this.tab
    this.typing = false
    if (await b.run("nkp.closeList()", 400) === "1") { this.busy(900); return }
    if (b.name === "whatsapp") {
      const s = await b.run("(window.nkBack?nkBack():'0')", 700)
      if (s === "0") this.leave(); else if (s === "E") this.press("Escape")
      this.busy(900)
      return
    }
    if (b.web.canGoBack()) {
      b.web.goBack(); b.vx = b.vy = 0; b.loading = false; this.busy(4000); this.stateAt = now() + 300; this.left()
    } else this.leave()
  }
  /* Back on the first page: out of an app with its own icon, else to the start page */
  private leave() { if (this.road && this.road.site > 0 && this.tab.name === ICONS[this.road.site]) this.quit = true; else this.start(false) }
  private favourite() {
    const b = this.tab
    if (!/^http/.test(b.url)) return
    if (this.favourites.some(f => f[1] === b.url)) { this.tell("Already a favourite"); return }
    this.favourites = [...this.favourites, [this.short(b.title, b.url), b.url]]
    this.save()
    this.tell(this.favourites.length < 10 ? "Favourite, key " + this.favourites.length : "Added to favourites")
  }

  // ---- the start page (home.html) ----
  /* The address is written and OK pressed: what stands in the field is where it goes */
  private async typed() {
    const b = this.tab, t = await soon(b.web.evaluateJavaScript<string>("return String((document.getElementById('q')||{}).value||'')"), 1500)
    if (b !== this.tab || !b.onStart) return
    if (t === undefined) this.press("Enter"); else if (t.trim()) this.go(t)
  }
  private onPage(code: string) { this.tab.run("(window.nkMove&&" + code + ",'')"); this.busy(900) }
  private row(k: number) { this.onPage("nkMove(" + (k === K.Right ? "1,0" : k === K.Left ? "-1,0" : k === K.Up ? "0,-1" : "0,1") + ")") }
  private edit(on: boolean) { this.editing = on; this.onPage(`nkEdit(${on})`) }
  private async startKey(k: number) {
    if (k === K.Ok || k === K.N0 + 5 && !this.editing) { if (!this.editing) { this.onPage("nkOpen()"); this.clickedAt = now(); this.stateAt = now() + 150 } return true }
    if (k === K.Star) { this.edit(!this.editing); return true }
    if (this.editing && (k === K.RSoft || k === K.Back)) { this.edit(false); return true }
    const number = k > K.N0 && k <= K.N9
    if (!this.editing) { if (number) this.onPage(`pick(${k - K.N0})`); return number || k === K.Hash }
    if (!number && k !== K.Hash) return k !== K.LSoft && k !== K.Menu && k !== K.N0
    const s = await this.tab.run("(window.nkChosen?nkChosen():'')", 700)
    if (!s) return true
    const c = JSON.parse(s) as string[], name = this.short(c[0], c[1]), u = c[1], l = this.favourites.slice(), at = l.findIndex(f => f[1] === u)
    let to: number
    if (k === K.Hash) {
      if (c[2] !== "0") { this.recent = this.recent.filter(f => f[1] !== u); to = -1 }
      else { if (at < 0) return true; l.splice(at, 1); to = Math.min(at, l.length - 1) }
      this.tell("Removed: " + name)
    } else {                            /* the two change places; what had this key before is not lost */
      to = Math.min(k - K.N0 - 1, at < 0 ? l.length : l.length - 1)
      const f: [string, string] = at < 0 ? [name, u] : l[at]
      if (at >= 0) { l[at] = l[to]; l[to] = f } else if (to === l.length) l.push(f); else { l.push(l[to]); l[to] = f }
      this.tell("Key " + (to + 1) + ": " + name)
    }
    this.favourites = l
    this.save()
    this.onPage(`nkSet(${JSON.stringify(l)},${JSON.stringify(this.recent)},${to})`)
    return true
  }

  // ---- letters: several on one key; the letter goes to the page when it is certain ----
  private digit(n: number) { if (this.mode === 2) { this.multi(true); this.put(String(n)) } else this.cycle(n, LETTERS[n]) }
  private cycle(key: number, set: string) {
    if (this.multiKey === key && now() - this.multiAt < 900) this.multiN = (this.multiN + 1) % set.length
    else { this.multi(true); this.multiKey = key; this.multiN = 0 }
    this.multiAt = now()
  }
  private letter() { const t = (this.multiKey === 100 ? SIGNS : LETTERS[this.multiKey])[this.multiN]; return this.mode === 1 ? t.toUpperCase() : t }
  private multi(at_once: boolean) {
    if (this.multiKey < 0 || !at_once && now() - this.multiAt < 900) return
    const t = this.letter()
    this.multiKey = -1
    this.put(t)
  }
  private act(code: string) { this.tab.act(code).then(m => { if (m) { this.trouble = m; this.tell(m) } else if (this.trouble) this.trouble = "" }) }
  private put(t: string) { this.act(`nkp.press('text',${quote(t)})`); this.busy(1200) }
  private press(name: string) { this.act(`nkp.press('${name}')`); this.busy(1500) }

  // ---- the pointer: slow at first, faster while the key is held; at the edge the page moves ----
  private place() { const b = this.tab; return `${((b.vx + b.px) / this.vw).toFixed(5)},${((b.vy + b.py) / this.vh).toFixed(5)}` }
  private click() { this.act(`nkp.click(${this.place()},${this.vw})`); this.clickedAt = now(); this.stateAt = now() + 150; this.busy(2500) }
  private wheel(dx: number, dy: number) { this.act(`nkp.wheel(${this.place()},${(dx / this.vw).toFixed(5)},${(dy / this.vh).toFixed(5)})`); this.busy(900) }
  private move() {
    const t = now()
    if (this.rowKey >= 0 && t > this.rowAt) { if (!this.tab.onStart || this.rowKey % 2 === 1) this.rowKey = -1; else { this.rowAt = t + 170; this.row(this.rowKey) } }
    if (!this.moving()) { if (this.hover) { this.hover = false; this.settle() } return }
    /* no word from the Nokia: perhaps the key is not held any more. Better stand still than run away */
    if (this.road!.silent > 350) { this.movedAt = t; return }
    const d = Math.min(100, t - this.movedAt)
    this.movedAt = t
    for (let i = 0; i < 4; i++) if (this.held[i]) {
      const since = t - this.held[i]
      if (since > 15000) this.held[i] = 0               /* the letting go got lost */
      else if (since > 180) this.stepTo(i, d * Math.min(190, 60 + (since - 180) * 0.12) / 1000)
    }
  }
  /* The key was let go: a link right beside the arrow pulls it, but only after a longer way, so that small steps stay free */
  private settle() {
    const b = this.tab, x = b.px, y = b.py
    this.busy(500)
    b.run(`nkp.hover(${this.place()},${this.longWay ? 1 : 0})`).then(a => {
      if (!a || b !== this.tab || this.moving() || b.px !== x || b.py !== y) return
      const [u, v] = a.split(",").map(Number)
      b.px = clamp(u * this.vw - b.vx, this.sw - 8); b.py = clamp(v * this.vh - b.vy, this.sh - 10)
      this.wake()
    })
    this.longWay = false
  }
  private longWay = false; private edgeAt = 0
  private stepTo(k: number, n: number) {
    const b = this.tab, dx = k === 1 ? 1 : k === 3 ? -1 : 0, dy = k === 2 ? 1 : k === 0 ? -1 : 0
    b.px += dx * n; b.py += dy * n
    while (b.px > this.sw - 30 && dx > 0 && b.vx < this.vw - this.sw) { b.vx++; b.px-- }
    while (b.px < 30 && dx < 0 && b.vx > 0) { b.vx--; b.px++ }
    while (b.py > this.sh - 36 && dy > 0 && b.vy < this.vh - this.sh) { b.vy++; b.py-- }
    while (b.py < 36 && dy < 0 && b.vy > 0) { b.vy--; b.py++ }
    const edge = b.px < 0 || b.px > this.sw - 8 || b.py < 0 || b.py > this.sh - 10
    b.px = clamp(b.px, this.sw - 8); b.py = clamp(b.py, this.sh - 10)
    /* at the edge the page moves: at once for a press; while the key is held only after a moment, and calmly */
    if (!edge) { this.edgeAt = 0; return }
    const t = now(), held = t - this.held[k] > 180
    if (!this.edgeAt) this.edgeAt = t
    if (held && t - this.edgeAt < 350 || t - this.scrollAt < 130) return
    this.scrollAt = t; this.wheel(dx * 36, dy * 36)
  }

  // ---- sideways, over the Nokia's whole screen. 1 = it lies on its left side, 2 = on its right side ----
  private turn(to: number) {
    if (to === this.turned || !this.road) return
    const stays = to !== 0 && this.turned !== 0, b = this.tab
    this.turned = to
    this.held = [0, 0, 0, 0]
    this.road.screen([70, to])
    this.fresh()
    if (!stays) {
      this.film = false; this.turnedAt = now()
      b.run(`nkp.film(${to ? 1 : 0})`).then(v => { if (this.turned) this.film = v === "1" || b.playing })
      b.px = this.sw / 2; b.py = this.sh / 2
      this.layout()
    }
    this.busy(2500)
  }

  // ---- the Nokia's screen ----
  private paint() {
    const r = this.road, b = this.tab
    if (!r) return
    if (r.blank !== this.blank || this.wantAll || this.pictures.restarted) {
      this.blank = r.blank; this.pictures.restarted = false
      this.fresh(); this.left(); this.busy(1500)
    }
    let top = b.loading ? "Loading  " + b.title : b.title
    let left = this.editing && b.onStart ? "" : b.name !== "whatsapp" ? "Address" : b.view === "chat" ? "Write" : "Start"
    let right = b.onStart ? (this.editing ? "Done" : "Close") : "Back"
    if (this.typing) {
      top = (this.mode === 0 ? "abc" : this.mode === 1 ? "ABC" : "123") + (this.multiKey >= 0 ? "   [ " + (this.letter() === " " ? "space" : this.letter()) + " ]" : "   0 space  * signs  # abc")
      right = "Delete"
    } else if (this.micOn) top = !this.call.live ? "Recording ... speak now" : this.call.listening ? "They speak    * = you" : "Speak now"
    else if (this.messageUntil > now()) top = this.message
    else if (this.signingIn && this.stage === "code") top = "Code: " + this.code.slice(0, 4) + " - " + this.code.slice(4)
    else if (this.asksNumber) top = "Sign in on the iPhone"
    const out: number[] = []
    if (!this.turned) {
      if (top !== this.shownTop) { this.shownTop = top; out.push(...line(0, top)) }
      const bottom = left + "\n" + right
      if (bottom !== this.shownBottom) { this.shownBottom = bottom; out.push(...line(1, ""), ...line(2, left), ...line(3, right)) }
    }
    const px = Math.floor(b.px), py = Math.floor(b.py)
    const x = this.typing || b.onStart || !this.first || this.film ? HIDDEN : !this.turned ? px : this.turned === 1 ? 239 - py : py
    const y = !this.turned ? py : this.turned === 1 ? px : 319 - px
    if ((x !== this.shownX || y !== this.shownY) && r.waiting < FILL) { this.shownX = x; this.shownY = y; out.push(80, x, y & 255, y >> 8) }
    if (out.length) r.screen(out)

    if (this.measuring && !this.queue.length && r.waiting < 600) {
      this.measuring = false
      const n = r.bytesOut - this.startBytes, t = Math.max(1, now() - this.startAt)
      if (n > 2500) this.speed = this.speed * 0.6 + clamp(n / t, 200) * 0.4
    }
    if (!this.queue.length && !this.painting && r.waiting < (this.moving() ? 1500 : 4000)) {
      if (this.cameNew || b.vx !== this.paintedX || b.vy !== this.paintedY) {
        this.cameNew = false; this.paintedX = b.vx; this.paintedY = b.vy
        this.pack(this.pictures.paint(b.vx, b.vy, this.turned, Math.floor(this.moving() ? 5000 : Math.max(9000, Math.min(30000, (this.sound.playing ? Math.max(20, this.speed - 8) : this.speed) * 330))), this.shown), true)
      } else if (!this.sharp && now() - this.doneAt > 300) this.pack(this.pictures.sharpen(5000), false)
    }
    while (this.queue.length && r.alive && r.waiting + Math.min(4000, this.queue[0].length) <= FILL) {
      const q = this.queue.shift()!
      r.screen(q)
      if (!this.queue.length) { this.doneAt = now(); this.first = true }
    }
  }
  private pack(p: Promise<Packed | null>, whole: boolean) {
    const r = this.road, screen = this.screenful
    this.painting = true
    p.then(o => {
      this.painting = false
      if (!o || r !== this.road || !r || screen !== this.screenful) return
      this.sharp = !o.rough
      if (o.sizes.length) {
        let i = 0
        for (const n of o.sizes) { this.queue.push(o.bytes.slice(i, i + n)); i += n }
        if (whole) {
          this.changedAt = now(); this.startAt = now(); this.startBytes = r.bytesOut; this.measuring = r.waiting < 600
          if (this.filmAt) this.filmBytes = this.filmBytes * .8 + o.bytes.length * .2
          if (o.tiles > 5) this.busy(700)       /* something moves: look again soon */
        }
        if (whole || this.sharp) this.queue.push(new Uint8Array([69]))
      }
      this.wake()
    }, () => { this.painting = false })
  }
}
