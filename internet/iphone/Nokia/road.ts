/*
 * The way to the Nokia: its Browser calls port 1082 over the iPhone's Bluetooth hotspot. What goes over it
 * is the same as between the Nokia and the PC program (PROTOCOL.md there):
 * from the Nokia 32 bytes at a time: A5, how much it has taken, its keys, its colours, what it can do;
 * to the Nokia a kind (1 = for the screen, 2 = "say something", 3 = the same with sound from its microphone), a length in
 * two bytes, the bytes. With sound an answer begins with A6 and goes on: state, length in two bytes, the sound.
 */
export const PORT = 1082
const RELEASED = 0x80

export type NokiaKey = { code: number; down: boolean }

export class Road {
  open = false
  mic = false                           /* we want the sound of its microphone now */
  micState = 0                          /* 1 = it records, 2 = it can't, 3 = it plays instead, 4 = that, but with a long delay */
  micHeard = 0                          /* when it last sent any of that */
  heardMic: (b: Uint8Array) => void = () => {}
  look: number[] = []
  site = 0
  films = false
  quick = false                         /* in a call it plays with only a short delay */
  blank = 0
  bytesOut = 0
  private taken = 0
  private keys = -1
  private queue: NokiaKey[] = []
  private buffer = new Uint8Array(0)
  private asked = 0
  private heard = Date.now()

  constructor(private socket: any, private wake: () => void) {}

  /* Bytes from the Nokia. False = this is not its Browser. */
  take(d: Uint8Array): boolean {
    const all = new Uint8Array(this.buffer.length + d.length)
    all.set(this.buffer); all.set(d, this.buffer.length)
    let i = 0
    while (i + 32 <= all.length) {
      const a = all.subarray(i, i + 32), sound = a[0] === 0xA6
      if (a[0] !== 0xA5 && !sound || (a[31] & 0xFE) !== 0x5A) return false
      if (!sound) { this.answer(a); i += 32; continue }
      if (i + 35 > all.length) break
      const n = all[i + 33] | all[i + 34] << 8
      if (n > 1000) return false
      if (i + 35 + n > all.length) break
      this.answer(a)
      this.micState = all[i + 32]
      this.micHeard = Date.now()
      if (this.mic) this.heardMic(all.slice(i + 35, i + 35 + n))
      i += 35 + n
    }
    this.buffer = all.slice(i)
    if (this.buffer.length && this.buffer[0] !== 0xA5 && this.buffer[0] !== 0xA6) return false
    this.wake()
    return true
  }

  private answer(a: Uint8Array) {
    this.heard = Date.now()
    this.taken = a[1] + a[2] * 256 + a[3] * 65536 + a[4] * 16777216
    const count = a[5]
    if (this.keys < 0) this.keys = count                    /* keys from before do not count */
    let news = (count - this.keys) & 255
    if (news > 8) news = 8
    for (; news > 0; news--) {
      const k = a[6 + ((count - news) & 7)]
      this.queue.push({ code: k & ~RELEASED, down: !(k & RELEASED) })
    }
    this.keys = count
    if (!this.open) for (let i = 0; i < 8; i++) this.look.push(a[14 + 2 * i] | a[15 + 2 * i] << 8)
    this.films = (a[30] & 7) === 7
    this.quick = (a[30] & 7) >= 6
    this.blank = a[30] >> 5
    this.site = (a[30] >> 3 & 3) | (a[31] & 1) << 2
    this.open = true
  }

  key(): NokiaKey | undefined { return this.queue.shift() }
  /* On its way, or not yet shown by the Nokia */
  get waiting() { return Math.max(0, this.bytesOut - this.taken) }
  get silent() { return Date.now() - this.heard }

  screen(b: Uint8Array | number[]) {
    const n = b.length
    if (!n || !this.socket) return
    const o = new Uint8Array(n + 3 * Math.ceil(n / 4000))
    let w = 0
    for (let i = 0; i < n; i += 4000) {
      const k = Math.min(4000, n - i)
      o[w] = 1; o[w + 1] = k & 255; o[w + 2] = k >> 8
      o.set((b as any).slice(i, i + k), w + 3)
      w += k + 3
    }
    this.bytesOut += n
    this.write(o)
  }
  /* "Are you there, and how far are you?" at most every so many ms */
  ask(every: number) {
    const now = Date.now()
    if (now - this.asked < every) return
    this.asked = now
    this.write(new Uint8Array([this.mic ? 3 : 2, 0, 0]))
  }
  private write(b: Uint8Array) { try { this.socket?.write(b) } catch { this.close() } }
  close() {
    const s = this.socket
    this.socket = null
    this.open = false
    try { s?.destroy() } catch { /* it has gone already */ }
    this.wake()
  }
  get alive() { return !!this.socket }
}

/* Waits for the Nokia; the newest call counts. After the iPhone has let the app stand still, begin() again. */
export class Waiter {
  road: Road | null = null
  problem = ""
  private server: any
  private round = 0
  constructor(private wake: () => void) {}

  begin() {
    this.end()
    const round = this.round
    try {
      const net: any = require("node:net")
      const server = this.server = net.createServer((socket: any) => {
        if (round !== this.round) { socket.destroy(); return }
        try { socket.setNoDelay(true) } catch { /* only slower */ }
        const road = new Road(socket, this.wake)
        socket.on("error", () => road.close())
        socket.on("close", () => road.close())
        socket.on("end", () => road.close())
        socket.on("data", (d: Uint8Array) => {
          const first = !road.open
          if (!road.take(d)) {
            if (d[0] === 71 && !road.open) try { socket.end(HELLO) } catch { /* the iPhone app's test, key 4 */ }
            else road.close()
          } else if (first && road.open) {
            this.road?.close()
            this.road = road
            this.wake()
          }
        })
      })
      server.on("error", (e: any) => { this.problem = String(e?.message ?? e); if (round === this.round) this.again() })
      server.listen({ port: PORT, host: "0.0.0.0" }, () => { this.problem = "" })
    } catch (e: any) {
      this.problem = String(e?.message ?? e)
    }
  }
  private again() { const round = this.round; setTimeout(() => { if (round === this.round) this.begin() }, 1500) }
  end() {
    this.round++
    this.road?.close()
    this.road = null
    try { this.server?.close() } catch { /* it has gone already */ }
    this.server = null
  }
}
const HELLO = "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n" +
  "<html><body><p>The iPhone answers.</p><p>Now open Browser on the Nokia.</p></body></html>"
