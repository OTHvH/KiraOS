/*
 * The sound for the Nokia, and who is heard in a call. The same as Sound.cs and Call.cs of the PC program;
 * sound.js has already packed the sound in the web page.
 */
import { bytes64 } from "./text"

const now = () => Date.now()

/* A call in WhatsApp. The Nokia can't record and play at the same time (its own software refuses), so this decides
 * who is heard: the other person whenever they speak, else the Nokia's microphone is on. */
const PIECE = 64, BEFORE = 5, REST = 800, TAIL = 256    /* ms in a piece; pieces kept from before we knew; silence that ends it; that still goes along */
export class Call {
  on = false; live = false; listening = false
  private kept: Uint8Array[] = []
  private quiet = 60; private voices = 0; private voiceAt = 0; private endAt = 0; private mineUntil = 0; private loudAt = 0
  begin() { this.kept = []; this.quiet = 60; this.voices = 0; this.on = true; this.live = this.listening = false; this.mineUntil = this.loudAt = this.voiceAt = 0 }
  end() { this.on = this.live = this.listening = false; this.kept = [] }
  /* What the microphone hears: while somebody speaks into it, a short noise from the other side does not interrupt */
  mine(loud: number) { if (loud > 1200) this.loudAt = now() }
  /* The Nokia's owner wants to speak now, whatever the other side does */
  me() { if (!this.on) return; this.mineUntil = now() + 6000; this.listening = false; this.voices = 0; this.kept = [] }
  /* gives the pieces that the Nokia has to play now. late = how long it takes until a piece is heard */
  take(p: Uint8Array, v: number, late: number): Uint8Array[] {
    const t = now(), voice = v > Math.max(220, this.quiet * 2.5)
    this.live = true
    this.quiet = v < this.quiet ? Math.max(20, v) : Math.min(3000, this.quiet * 1.012)      /* a noise that goes on is no voice after a while */
    if (voice) this.voiceAt = t
    if (this.listening) {
      if (t - this.voiceAt > TAIL) return []
      this.endAt = Math.max(this.endAt, t + late) + PIECE
      return [p]
    }
    this.kept.push(p)
    if (this.kept.length > BEFORE) this.kept.shift()
    this.voices = voice ? this.voices + 2 : Math.max(0, this.voices - 1)
    if (t < this.mineUntil || this.voices < (t - this.loudAt < 500 ? 14 : 6)) return []
    const l = this.kept
    this.listening = true; this.voices = 0; this.kept = []
    this.endAt = t + late + l.length * PIECE
    return l
  }
  /* To be asked often: the other person has finished, and everything was heard */
  look() { if (this.on && this.listening && now() - this.voiceAt > REST && now() > this.endAt) { this.listening = false; this.voices = 0; this.kept = [] } }
}

export class Sound {
  pieces = 0
  since = 0                             /* when the sound began that goes on now */
  private last = 0; private ready: Uint8Array[] = []; private heldUntil = 0
  get playing() { return now() - this.last < 1000 }
  /* Heard while it plays, so its pictures have to wait. Sound that comes ahead of time needs no waiting. */
  get late() { return now() < this.heldUntil }
  /* "how loudness:packed". how: ! = a call, > = ahead of time */
  static read(a: string) { const m = /^([!>]?)(\d+):(.*)$/.exec(a); return m ? { how: m[1], loud: +m[2], bytes: bytes64(m[3]) } : null }
  put(p: Uint8Array, how: string) {
    this.ready.push(p); this.pieces++
    if (!this.playing) this.since = now()
    this.last = now()
    if (!how) this.heldUntil = this.last + 1000
    while (this.ready.length > 12) this.ready.shift()       /* the way is too slow: rather a gap than a long delay */
  }
  get next() { return this.ready[0] }
  gone() { this.ready.shift() }
  clear() { this.ready = [] }
}
