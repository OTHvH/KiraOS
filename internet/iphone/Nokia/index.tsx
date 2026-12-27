/*
 * Nokia: does the job of the PC program on the iPhone. The Nokia's Browser, Google, WhatsApp, YouTube, Gmail and
 * Instagram apps call it over the iPhone's Personal Hotspot; the pages are open here, and the Nokia gets pictures of
 * them and sends its keys. This page has to stay open. It goes dark by itself while the Nokia is used.
 * Nothing is sent anywhere but to the websites and to the Nokia. Sign-ins stay in the web views of Scripting.
 */
import {
  AppEvents, Button, HStack, Navigation, NavigationStack, Script, Text, TextField, VStack, WebView, ZStack,
  useEffect, useState,
} from "scripting"
import { Program } from "./program"

const WIDE = 374                        /* the web view on the iPhone's screen, in points */
const DARK_AFTER = 30000, ALONE = 60000, LONGER = 120000, DIM = 0.12

const words = (e: any) => String(e?.message ?? e).slice(0, 90)
let program: Program

/* ---- the brightness of the screen. Scripting asks once for a permission for that, when "Make the screen black" is pressed; without
 * it only the page is black ---- */
let bright = -1, allowed = false
async function askForBrightness() {
  if (allowed || Storage.get("asked")) return
  Storage.set("asked", true)
  try { allowed = (await Script.requestAccess(["objcRuntime"] as any) as any).includes("objcRuntime"); Storage.set("bright", allowed) } catch (e) { console.log("access: " + words(e)) }
}
async function screen(): Promise<any> {
  const UI: any = await import("UIKit" as any)
  try { const s = UI.UIScreen.mainScreen; if (s && typeof s.brightness === "number") return s } catch { /* the other way */ }
  const s = UI.getClass("UIScreen").send("mainScreen")
  return { get brightness() { return Number(s.send("brightness")) }, set brightness(v: number) { try { s.brightness = v } catch { s.send("setBrightness:", v) } } }
}
async function dim(on: boolean) {
  if (!allowed) return
  try {
    const s = await screen()
    if (on && bright < 0) { bright = s.brightness; s.brightness = Math.min(bright, DIM) }
    else if (!on && bright >= 0) { const b = bright; bright = -1; s.brightness = b }
  } catch (e) { console.log("brightness: " + words(e)) }
}

/* ---- a quiet tone while somebody goes to WhatsApp with the code. Without it the iPhone stops this app after a few seconds, and WhatsApp
 * waits for an answer that never comes. The page itself plays one too (sound.js), because it is stopped separately ---- */
let player: any = null, awake = "", awakeSince = 0
async function stayAwake(on: boolean) {
  const page = program.tabs.get("whatsapp")?.web
  if (!on) {
    if (!awakeSince) return
    awakeSince = 0
    try { player?.pause() } catch (e) { console.log(words(e)) }
    page?.evaluateJavaScript("return window.nkAwake?(nkAwake(false),1):0").catch(() => {})
    return
  }
  if (awakeSince) return
  awakeSince = Date.now(); awake = ""
  try {
    if (!player) {
      const path = FileManager.temporaryDirectory + "/nokia-awake.wav"
      FileManager.writeAsBytesSync(path, tone(300))
      player = new AVPlayer()
      if (!player.setSource(path)) throw new Error("no tone")
      player.onEnded = () => { if (awakeSince) player.play() }
      player.onError = (e: any) => { awake += " app: " + words(e) }
    }
    await SharedAudioSession.setCategory("playback", ["mixWithOthers"])
    await SharedAudioSession.setActive(true)
    player.play()
  } catch (e) { awake += " app: " + words(e) }
  try {
    const a = await page?.callAsyncJavaScript<string>("return window.nkAwake ? await nkAwake(true) : 'no'")
    if (a !== "on") awake += " page: " + a
  } catch (e) { awake += " page: " + words(e) }
}
function tone(seconds: number) {        /* 8000 numbers a second, one byte each */
  const n = 8000 * seconds, b = new Uint8Array(44 + n), d = new DataView(b.buffer)
  const put = (at: number, t: string) => { for (let i = 0; i < t.length; i++) b[at + i] = t.charCodeAt(i) }
  put(0, "RIFF"); d.setUint32(4, 36 + n, true); put(8, "WAVEfmt "); d.setUint32(16, 16, true); d.setUint16(20, 1, true); d.setUint16(22, 1, true)
  d.setUint32(24, 8000, true); d.setUint32(28, 8000, true); d.setUint16(32, 1, true); d.setUint16(34, 8, true); put(36, "data"); d.setUint32(40, n, true)
  for (let i = 0; i < n; i++) b[44 + i] = 128 + Math.round(1.4 * Math.sin(2 * Math.PI * 220 * i / 8000))
  return b
}

function Page() {
  const dismiss = Navigation.useDismiss()
  const [, draw] = useState(0)
  const [dark, setDark] = useState(false)
  const [typed, setTyped] = useState("")
  const [state] = useState({ dark: false, touched: Date.now(), signing: false, waits: 0, longer: false, was: "" })

  function darken(on: boolean) {
    state.touched = Date.now()
    state.longer = false
    if (state.dark === on) return
    state.dark = on
    setDark(on)
    dim(on)
  }
  const black = () => { askForBrightness().then(() => darken(true)) }
  useEffect(() => {
    let last = ""
    program.redraw = () => draw(Date.now())
    program.viewKey = () => { darken(!state.dark); state.longer = !state.dark; return !state.dark }
    const timer = setInterval(() => {
      const p = program
      const quiet = Date.now() - Math.max(state.touched, p.touchedAt)
      const signing = p.asksNumber
      if (signing !== state.signing) { state.signing = signing; if (signing) darken(false) }
      if (!state.dark && !p.signingIn && quiet > (state.longer ? LONGER : p.connected ? DARK_AFTER : ALONE)) darken(true)
      /* only while a code is waiting, and not for ever */
      const waits = signing && (p.stage === "code" || p.stage === "number")
      if (p.stage + p.code !== state.was) { state.was = p.stage + p.code; if (waits) state.waits = Date.now() }
      stayAwake(waits && Date.now() - state.waits < 360000)
      const now = p.connected + p.trouble + p.waiter.problem + p.tab.title + p.signingIn + p.stage + p.code + p.videoWay + p.soundWay + (p.stage === "code" ? Math.floor((Date.now() - p.stageAt) / 5000) + p.slept : "") + (Date.now() - p.signedAt < 15000) + (state.dark ? Math.floor(Date.now() / 60000) : "")
      if (now !== last) { last = now; draw(Date.now()) }
    }, 1000)
    /* a look at the notifications does not count; only when the iPhone let the app stand still do the connections die */
    let away = false
    const phase = (v: string) => {
      if (v === "background") { away = true; dim(false) }
      else if (v === "active") { if (away) program.returned(false); away = false; state.touched = Date.now(); if (state.dark) dim(true) }
    }
    try { AppEvents?.scenePhase.addListener(phase as any) } catch (e) { console.log(words(e)) }
    return () => {
      clearInterval(timer)
      try { AppEvents?.scenePhase.removeListener(phase as any) } catch { /* it is closing */ }
    }
  }, [])

  const p = program, high = Math.round(WIDE * p.height / p.width)
  const open = () => { state.touched = Date.now(); p.open(typed); setTyped("") }
  const copy = () => { state.touched = Date.now(); Pasteboard.setString(p.code) }
  const again = () => { state.touched = Date.now(); p.newCode(); draw(Date.now()) }
  const signIn = () => { state.touched = Date.now(); p.byNumber().then(() => draw(Date.now())) }
  const info = p.waiter.problem ? "The way to the Nokia is closed: " + p.waiter.problem
    : p.trouble || (p.connected ? "Nokia connected" + (p.shots ? `, a picture takes ${Math.round(p.shotTime / p.shots)} ms` : "") + (p.videoWay ? `, video ${p.videoWay}` + (p.filmRate ? `, ${p.filmRate.toFixed(1)} a second` : "") : "") + (p.soundWay ? `, sound ${p.soundWay}` : "") : "Waiting for the Nokia")
  const since = Math.round((Date.now() - p.stageAt) / 1000)
  const steps = p.stage === "code" ? [
    "3. Go to the WhatsApp app and type this code. The Nokia shows it too.",
    "4. Come back here at once and wait up to a minute." + (p.slept > 4 ? ` (This page was stopped for ${p.slept} s.)` : awake ? ` (Quiet tone:${awake})` : ""),
  ] : [
    "1. First open the WhatsApp app: Settings, Linked devices, Link a device, Link with phone number instead. Leave it at the empty boxes.",
    p.stage === "number" ? "2. Come back here. Choose your country, write your number, press Next." : "2. Come back here. The page for your number opens by itself.",
  ]
  return (
    <ZStack interactiveDismissDisabled>
      <WebView controller={p.pictures.web} frame={{ width: 60, height: 60 }} allowsHitTesting={false} />
      <NavigationStack>
        <VStack navigationTitle="Nokia 1.6" navigationBarTitleDisplayMode="inline"
          toolbar={{
            cancellationAction: <Button title="Close" action={() => dismiss()} />,
          }}>
          <Text font="footnote">{info}</Text>
          <HStack padding={{ horizontal: 16 }}>
            <TextField title="Website or search for the Nokia" value={typed} onChanged={v => { state.touched = Date.now(); setTyped(v) }} onSubmit={open} />
            <Button title="Open" action={open} />
            <Button title={p.tab.wide ? "Phone size" : "Wide"} action={() => { state.touched = Date.now(); p.widen(); draw(Date.now()) }} />
          </HStack>
          {p.asksNumber ? <VStack padding={{ horizontal: 16 }} spacing={4}>
            <Text font="headline">Sign in to WhatsApp</Text>
            {steps.map((t, i) => <Text key={String(i)} font="footnote">{t}</Text>)}
            {p.stage === "code" ? <HStack>
              <Text font="title">{p.code.slice(0, 4) + "-" + p.code.slice(4)}</Text>
              <Button title="Copy" action={copy} />
              {since > 60 ? <Button title="New code" action={again} /> : <Text> </Text>}
            </HStack> : p.stage === "qr" ? <Button title="Sign in with the phone number" action={signIn} /> : <Text> </Text>}
          </VStack> : Date.now() - p.signedAt < 15000 ? <Text font="headline">WhatsApp is signed in. Use it on the Nokia.</Text> : <Text> </Text>}
          <VStack frame={{ width: WIDE, height: high }} clipped>
            <WebView key={p.tab.id} controller={p.tab.web} frame={{ width: p.width, height: p.height }} scaleEffect={WIDE / p.width} />
          </VStack>
          <Button title="Make the screen black" action={black} />
        </VStack>
      </NavigationStack>
      {(dark ? ["cover"] : []).map(k => <VStack key={k} frame={{ maxWidth: "infinity", maxHeight: "infinity" }} background="black" ignoresSafeArea contentShape="rect" onTapGesture={() => darken(false)}>
        <Text font="title3" foregroundStyle="#8a8a8a" padding={{ top: 40 * (Math.floor(Date.now() / 60000) % 4) }}>
          {(p.connected ? "The Nokia uses this iPhone." : "Waiting for the Nokia.") + " Keep this page open."}
        </Text>
        <Text font="title2" foregroundStyle="#b0b0b0">Touch the screen anywhere to use it here.</Text>
      </VStack>)}
    </ZStack>
  )
}

async function run() {
  try {
    allowed = Storage.get("bright") === true
    program = new Program()
    try { await Device.setWakeLockEnabled(true) } catch (e) { program.trouble = "The iPhone may lock itself: " + words(e) }
    program.run().catch(e => { program.trouble = words(e) })
    await Navigation.present({ element: <Page />, modalPresentationStyle: "fullScreen" } as any)
    program.stop()
  } catch (e) {
    await Navigation.present(<NavigationStack><Text>{"Nokia stopped: " + words(e)}</Text></NavigationStack>)
  }
  await stayAwake(false)
  await dim(false)
  try { await Device.setWakeLockEnabled(false) } catch (e) { console.log(words(e)) }
  Script.exit()
}

run()
