// @ts-nocheck
// The pictures for the Nokia: finds what changed, and packs it the way its Browser reads it (PROTOCOL.md).
// The same sums as in Picture.cs and Film.cs of the PC program. It runs in a web page, because there
// JavaScript is many times faster than in a script; if that fails, in the script itself.
export function nokiaCodec() {
  var W = 240, T = 16, ACROSS = 15
  var ZIGZAG = [0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63]
  var FINE = [[16,11,12,14,12,10,16,14,13,14,18,17,16,19,24,40,26,24,22,22,24,49,35,37,29,40,58,51,61,60,57,51,56,55,64,72,92,78,64,68,87,69,55,56,80,109,81,87,95,98,103,104,103,62,77,113,121,112,100,120,92,101,103,99],[17,18,18,24,21,24,47,26,26,47,99,66,56,66,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99]]
  var TABLES = [[0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11],[0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11],[0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,81,97,7,34,113,20,50,129,145,161,8,35,66,177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,131,132,133,134,135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250],[0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,119,0,1,2,3,17,4,5,33,49,6,18,65,81,7,97,113,19,34,50,129,8,20,66,145,161,177,193,9,35,51,82,240,21,98,114,209,10,22,36,52,225,37,241,23,24,25,26,38,39,40,41,42,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,130,131,132,133,134,135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,226,227,228,229,230,231,232,233,234,242,243,244,245,246,247,248,249,250]]
  var CODE = [], BITS = [], COS = new Float64Array(64), i, u, x
  for (var t = 0; t < 4; t++) {
    CODE[t] = new Int32Array(256); BITS[t] = new Int32Array(256)
    for (var c = 0, k = 16, n = 1; n <= 16; n++, c <<= 1)
      for (i = 0; i < TABLES[t][n - 1]; i++, c++, k++) { CODE[t][TABLES[t][k]] = c; BITS[t][TABLES[t][k]] = n }
  }
  for (u = 0; u < 8; u++) for (x = 0; x < 8; x++) COS[u * 8 + x] = Math.cos((2 * x + 1) * u * Math.PI / 16) * (u == 0 ? Math.sqrt(0.125) : 0.5)

  // ---- bytes, collected ----
  function Pack(room) { this.b = new Uint8Array(room || 8192); this.n = 0 }
  Pack.prototype.byte = function (v) {
    if (this.n == this.b.length) { var o = this.b; this.b = new Uint8Array(2 * o.length); this.b.set(o) }
    this.b[this.n++] = v
  }
  Pack.prototype.two = function (v) { this.byte(v & 255); this.byte(v >> 8 & 255) }
  Pack.prototype.cut = function () { return this.b.slice(0, this.n) }

  // ---- a piece with exact dots, or with slack: dots that may differ a little ----
  function near(a, b, s) {
    if (a == b) return true
    if (!s) return false
    return Math.abs((a >> 11) - (b >> 11)) <= s && Math.abs((a & 31) - (b & 31)) <= s && Math.abs((a >> 5 & 63) - (b >> 5 & 63)) <= 2 * s
  }
  function above(e, i, k, w, s) {
    if (i + k < w) return 0
    var q = i + k - w
    if (s) while (q >= i) { q -= w; if (q < 0) return 0 }
    return e[q]
  }
  var seen = new Uint16Array(64)
  function rect(o, p, x, y, w, h, slack, half, got) {
    o.byte(half ? 72 : 82); o.two(x); o.two(y); o.two(w); o.two(h)
    var two = half ? 2 : 1; w /= two; h /= two
    var c = 0, n = w * h, i = 0, j, k, d = new Uint16Array(n), e = slack ? new Uint16Array(n) : d
    seen.fill(0)
    for (j = 0; j < h; j++)
      if (!half) for (k = 0; k < w; k++) d[j * w + k] = p[(y + j) * W + x + k]
      else for (k = 0; k < w; k++) {
        var a = (y + 2 * j) * W + x + 2 * k, p0 = p[a], p1 = p[a + 1], p2 = p[a + W], p3 = p[a + W + 1]
        d[j * w + k] = ((p0 >> 11) + (p1 >> 11) + (p2 >> 11) + (p3 >> 11) + 2 >> 2) << 11 |
          ((p0 >> 5 & 63) + (p1 >> 5 & 63) + (p2 >> 5 & 63) + (p3 >> 5 & 63) + 2 >> 2) << 5 | (p0 & 31) + (p1 & 31) + (p2 & 31) + (p3 & 31) + 2 >> 2
      }
    while (i < n) {
      var same = 0, up = 0, v, q = d[i]
      while (i + same < n && same < 2112 && near(d[i + same], c, slack)) same++
      while (i + up < n && up < 4128 && near(d[i + up], above(e, i, up, w, slack), slack)) up++
      k = (q ^ q >> 6 ^ q >> 11) & 63
      if (same > 0 && same >= up) {
        if (same <= 64) o.byte(0x80 | same - 1); else { v = same - 65; o.byte(0xF8 | v >> 8); o.byte(v & 255) }
        if (slack) for (k = 0; k < same; k++) e[i + k] = c
        i += same
      } else if (up > 1 || up == 1 && seen[k] != q) {
        if (up <= 32) o.byte(0xC0 | up - 1); else { v = up - 33; o.byte(0xE0 | v >> 8); o.byte(v & 255) }
        if (slack) for (k = 0; k < up; k++) e[i + k] = i + k >= w ? e[i + k - w] : 0
        i += up; c = e[i - 1]
      } else {
        if (seen[k] == q) o.byte(k)
        else {
          var r = (q >> 11) - (c >> 11), g = (q >> 5 & 63) - (c >> 5 & 63), b = (q & 31) - (c & 31), like = -1
          if (slack) for (var m = 0; m < 64 && like < 0; m++) if (near(q, seen[m], slack)) like = m
          if (like >= 0) { o.byte(like); q = seen[like] }
          else if (slack && r >= -2 - slack && r <= 1 + slack && b >= -2 - slack && b <= 1 + slack && g >= -4 - 2 * slack && g <= 2 + 2 * slack) {
            r = Math.max(-2, Math.min(1, r)); b = Math.max(-2, Math.min(1, b)); g = Math.max(-2, Math.min(1, Math.floor((g + 1) / 2)))
            if ((c >> 5 & 63) + 2 * g > 63) g--
            o.byte(0x40 | r + 2 << 4 | g + 2 << 2 | b + 2)
            q = ((c >> 11) + r & 31) << 11 | ((c >> 5) + 2 * g & 63) << 5 | (c + b & 31)
          } else if (r >= -2 && r < 2 && b >= -2 && b < 2 && g >= -4 && g <= 2 && !(g & 1)) o.byte(0x40 | r + 2 << 4 | g / 2 + 2 << 2 | b + 2)
          else { o.byte(0xF0); o.two(q) }
        }
        e[i++] = q; c = q
      }
      seen[(c ^ c >> 6 ^ c >> 11) & 63] = c
    }
    for (j = 0; j < h * two; j++)
      if (!half) for (k = 0; k < w; k++) got[(y + j) * W + x + k] = e[j * w + k]
      else for (k = 0; k < 2 * w; k++) got[(y + j) * W + x + k] = e[(j >> 1) * w + (k >> 1)]
  }

  // ---- photos, packed as in a JPEG picture; film.c on the Nokia does the same sums backwards ----
  function F(x) { return Math.floor(x * 2048 + .5) }
  var A1 = F(.541196100), A2 = F(1.847759065), A3 = F(.765366865), A4 = F(1.175875602), A5 = F(.298631336), A6 = F(2.053119869), A7 = F(3.072711026),
    A8 = F(1.501321110), A9 = F(.899976223), B1 = F(2.562915447), B2 = F(1.961570560), B3 = F(.390180644)
  function line(p, o, s, round, shift) {
    var z = (p[o + 2 * s] + p[o + 6 * s]) * A1, c = z - p[o + 6 * s] * A2, d = z + p[o + 2 * s] * A3, a = p[o] + p[o + 4 * s] << 11, b = p[o] - p[o + 4 * s] << 11
    var t0 = a + d + round, t3 = a - d + round, t1 = b + c + round, t2 = b - c + round
    a = p[o + 7 * s]; b = p[o + 5 * s]; c = p[o + 3 * s]; d = p[o + s]
    var e = a + d, f = b + c, g = a + c, h = b + d
    z = (g + h) * A4
    a *= A5; b *= A6; c *= A7; d *= A8; e = -e * A9; f = -f * B1; g = z - g * B2; h = z - h * B3
    a += e + g; b += f + h; c += f + g; d += e + h
    p[o] = t0 + d >> shift; p[o + 7 * s] = t0 - d >> shift; p[o + s] = t1 + c >> shift; p[o + 6 * s] = t1 - c >> shift
    p[o + 2 * s] = t2 + b >> shift; p[o + 5 * s] = t2 - b >> shift; p[o + 3 * s] = t3 + a >> shift; p[o + 4 * s] = t3 - a >> shift
  }
  function clip(v) { return v < 0 ? 0 : v > 255 ? 255 : v }
  function size(v) { return 32 - Math.clz32(v < 0 ? -v : v) }
  function even(v) { var f = Math.floor(v), r = v - f; return r > .5 || r == .5 && f & 1 ? f + 1 : f }
  var blocks = [], dots = [], step = [new Int32Array(64), new Int32Array(64)], part = new Int32Array(64), middle = new Float64Array(64)
  for (i = 0; i < 6; i++) { blocks.push(new Float64Array(64)); dots.push(new Int32Array(64)) }
  function film(want, row, rows, tiles, q, got) {
    var o = new Pack(16384), map = [row, 0, 0, 0, 0], scale = q < 50 ? Math.floor(5000 / q) : 200 - 2 * q, last = [0, 0, 0], have = 0, bits = 0
    function put(v, n) { have = have << n | v & (1 << n) - 1; bits += n; while (bits >= 8) { bits -= 8; o.byte(have >> bits & 255) } have &= 255 }
    var i, j, k, x, y, u, v, n, l
    for (i = 0; i < 2; i++) for (j = 0; j < 64; j++) step[i][j] = Math.max(1, Math.min(255, Math.floor((FINE[i][j] * scale + 50) / 100)))
    for (var n0 = 0; n0 < 30 && row + Math.floor(n0 / ACROSS) < rows / 16; n0++) {
      var t = row * ACROSS + n0
      if (!tiles[t]) continue
      map[1 + (n0 >> 3)] |= 1 << n0 % 8
      var at = Math.floor(t / ACROSS) * 16 * W + t % ACROSS * 16, c, r, g, b
      blocks[4].fill(0); blocks[5].fill(0)
      for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        c = want[at + y * W + x]; r = (c >> 11) * 255 / 31; g = (c >> 5 & 63) * 255 / 63; b = (c & 31) * 255 / 31
        k = (y >> 1) * 8 + (x >> 1)
        blocks[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)] = .299 * r + .587 * g + .114 * b - 128
        blocks[4][k] += (-.168736 * r - .331264 * g + .5 * b) / 4; blocks[5][k] += (.5 * r - .418688 * g - .081312 * b) / 4
      }
      for (i = 0; i < 6; i++) {
        var which = i > 3 ? 1 : 0, one = i < 4 ? 0 : i - 3, zeros = 0, a = blocks[i], st = step[which], dc = CODE[which], dcb = BITS[which], ac = CODE[2 + which], acb = BITS[2 + which]
        for (y = 0; y < 8; y++) for (u = 0; u < 8; u++) { v = 0; for (x = 0; x < 8; x++) v += a[y * 8 + x] * COS[u * 8 + x]; middle[y * 8 + u] = v }
        for (k = 0; k < 64; k++) {
          var z = ZIGZAG[k], w = z >> 3; u = z & 7; v = 0
          for (y = 0; y < 8; y++) v += middle[y * 8 + u] * COS[w * 8 + y]
          v /= st[k]; n = k == 0 ? even(v) : Math.trunc(v + (v < 0 ? -.42 : .42)); n = Math.max(-1023, Math.min(1023, n))
          if (k == 0) { var d = n - last[one]; l = size(d); last[one] = n; put(dc[l], dcb[l]); if (l) put(d < 0 ? d + (1 << l) - 1 : d, l) }
          else if (n == 0) zeros++
          else {
            for (; zeros > 15; zeros -= 16) put(ac[0xF0], acb[0xF0])
            l = size(n); c = zeros << 4 | l; put(ac[c], acb[c]); put(n < 0 ? n + (1 << l) - 1 : n, l); zeros = 0
          }
          part[z] = n * st[k]
        }
        if (zeros > 0) put(ac[0], acb[0])
        for (j = 0; j < 8; j++) line(part, j, 8, 1 << 8, 9)
        for (j = 0; j < 8; j++) line(part, 8 * j, 1, 1 << 15, 16)
        for (j = 0; j < 64; j++) dots[i][j] = clip(part[j] + 128)
      }
      for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        l = dots[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)]; k = (y >> 1) * 8 + (x >> 1); u = dots[4][k] - 128; v = dots[5][k] - 128
        r = clip(l + (v * 359 + 128 >> 8)); g = clip(l - (u * 88 + v * 183 + 128 >> 8)); b = clip(l + (u * 454 + 128 >> 8))
        got[at + y * W + x] = r * 249 + 1014 >> 11 << 11 | g * 253 + 505 >> 10 << 5 | b * 249 + 1014 >> 11
      }
    }
    if (bits > 0) put(0x7F, 8 - bits)
    var all = new Uint8Array(9 + o.n)
    all[0] = 74; all[1] = q; all[2] = 5 + o.n & 255; all[3] = 5 + o.n >> 8; all.set(map, 4); all.set(o.b.subarray(0, o.n), 9)
    return all
  }

  // ---- what the Nokia has, and how to get from there to a new picture ----
  function Mirror(rows) {
    var H = rows, DOWN = H / T, N = ACROSS * DOWN, now = new Uint16Array(W * H), page = new Uint16Array(W * H), rough = new Uint8Array(N), since = new Float64Array(N)
    var known = false, good = 55, last = -1e9, SLACK = [0, 1, 2, 1, 2], self = this
    this.rows = H; this.now = now; this.tiles = 0; this.films = false; this.packed = 0
    this.forget = function () { known = false }
    this.rough = function () { return rough.indexOf(1) >= 0 }
    function make(q, want) { q.p = new Pack(1024); q.got = new Uint16Array(W * H); rect(q.p, want, q.x * T, q.y * T, q.n * T, T, SLACK[q.level], q.level > 2, q.got) }
    function same(w, x, y) {
      for (var j = y * T; j < y * T + T; j++) for (var i = x * T; i < x * T + T; i++) if (w[j * W + i] != page[j * W + i]) return false
      return true
    }
    function take(q, want, l) {
      l.push(q.p.cut())
      var x, y, i, r
      for (y = q.y * T; y < q.y * T + T; y++) for (i = q.x * T; i < (q.x + q.n) * T; i++) now[y * W + i] = q.got[y * W + i]
      for (x = q.x; x < q.x + q.n; x++) {
        r = 0
        for (y = q.y * T; y < q.y * T + T && !r; y++) for (i = x * T; i < x * T + T; i++) if (now[y * W + i] != want[y * W + i]) { r = 1; break }
        rough[q.y * ACROSS + x] = r
      }
    }
    function finer(want, room, at, age, l) {
      if (room <= 0) return
      for (var y = 0; y < DOWN; y++) for (var x = 0; x < ACROSS; x++) {
        if (!rough[y * ACROSS + x] || at - since[y * ACROSS + x] < age) continue
        var q = { x: x, y: y, n: 0, level: 0 }
        while (x < ACROSS && rough[y * ACROSS + x] && at - since[y * ACROSS + x] >= age) { q.n++; x++ }
        make(q, want); if (q.p.n > room && age > 0) return
        room -= q.p.n; take(q, want, l); if (room <= 0) return
      }
    }
    // tiles that would cost too much with every dot exact go as in a JPEG picture; says which
    function pictures(want, budget, at, moving, l) {
      var pic = new Uint8Array(N), cost = new Int32Array(N), sum = 0, many = 0, got = new Uint16Array(W * H), x, y, i, o, order = []
      for (y = 0; y < DOWN; y++) for (x = 0; x < ACROSS; x++)
        if (!known || !same(want, x, y)) { var p = new Pack(1024); rect(p, want, x * T, y * T, T, T, 0, false, got); sum += cost[y * ACROSS + x] = p.n }
      if (sum <= budget) return pic
      for (i = 0; i < N; i++) if (cost[i] > 90) order.push(i)
      order.sort(function (a, b) { return cost[b] - cost[a] })
      for (o = 0; o < order.length && sum > budget; o++) { pic[order[o]] = 1; many++; sum -= cost[order[o]] - 45 }
      if (!many) return pic
      var rest = 0, bytes = 0
      for (i = 0; i < N; i++) if (!pic[i]) rest += cost[i]
      var room = Math.max(budget >> 1, budget - rest); if (!moving) good = Math.max(good, 45)
      for (var round = 0; ; round++) {
        var all = [], fits = true; bytes = 0
        for (y = 0; y < DOWN; y += 2) {
          var any = false; for (i = y * ACROSS; i < Math.min(N, (y + 2) * ACROSS); i++) any = any || !!pic[i]
          if (any) { var b = film(want, y, H, pic, good, got); all.push(b); bytes += b.length; if (b.length >= 8000) fits = false }
        }
        if (fits && (bytes <= room * 5 / 4 || good <= 12 || round >= 3) || round == 9) { all.forEach(function (b) { l.push(b) }); break }
        good = Math.max(10, Math.floor(good * Math.min(.8, Math.sqrt(room / bytes))))
      }
      if (bytes < room * 3 / 4) good = Math.min(85, good + 1 + Math.floor(good / 10))
      self.packed = bytes
      for (i = 0; i < N; i++) {
        if (!pic[i]) continue
        var tx = i % ACROSS * T, ty = Math.floor(i / ACROSS) * T, r = 0; since[i] = at
        for (y = ty; y < ty + T; y++) for (x = tx; x < tx + T; x++) { o = y * W + x; now[o] = got[o]; if (got[o] != want[o]) r = 1 }
        rough[i] = r
      }
      return pic
    }
    function sums(p) { var h = new Int32Array(H); for (var y = 0; y < H; y++) { var v = 17; for (var x = 0; x < W; x++) v = Math.imul(v, 16777619) ^ p[y * W + x]; h[y] = v } return h }
    function shift(a, top, h, n) { var old = a.slice(); for (var y = 0; y < h; y++) { var q = y + n; if (q >= 0 && q < h) a.set(old.subarray((top + q) * W, (top + q + 1) * W), (top + y) * W) } }
    // when a part of the page only moved up or down, the Nokia can move it itself
    function scroll(want, l) {
      var a = sums(page), b = sums(want), bestN = 0, bestY = 0, bestH = 0, best = 0, differ = 0, y, n, v
      for (y = 0; y < H; y++) if (a[y] != b[y]) differ++
      if (differ < 24) return
      for (n = -240; n <= 240; n++) {
        if (!n) continue
        var gain = 0, from = 0
        for (y = Math.max(0, -n); y < H && y + n < H; y++) {
          v = b[y] == a[y + n] ? (b[y] == a[y] ? 0 : 2) : b[y] == a[y] ? -4 : -1
          if (gain <= 0) { gain = 0; from = y }
          gain += v; if (gain > best) { best = gain; bestN = n; bestY = from; bestH = y - from + 1 }
        }
      }
      if (best < 48) return
      var top = Math.min(bestY, bestY + bestN), end = Math.max(bestY, bestY + bestN) + bestH, hh = end - top
      if (Math.abs(bestN) >= hh) return
      var o = new Pack(16); o.byte(83); o.two(top); o.two(hh); o.two(bestN); l.push(o.cut())
      shift(now, top, hh, bestN); shift(page, top, hh, bestN)
      var was = rough.slice()
      for (y = Math.floor(top / T); y <= Math.floor((end - 1) / T); y++) for (var x = 0; x < ACROSS; x++)
        for (v = y * T + bestN; v < y * T + T + bestN + T; v += T) {
          var q = Math.min(v, y * T + T - 1 + bestN)
          if (q >= top && q < end && was[Math.floor(q / T) * ACROSS + x]) rough[y * ACROSS + x] = 1
        }
    }
    // the pieces for a new picture, about 'budget' bytes if possible; none when nothing has changed
    this.next = function (want, budget, at) {
      var l = [], parts = [], sum = 0, x, y, q, pic = null, moving = at - last < 900
      last = at; this.tiles = this.packed = 0
      if (known) scroll(want, l)
      if (this.films) {
        if (moving) budget = Math.max(3500, budget * 2 / 5 >> 0)
        pic = pictures(want, budget, at, moving, l); budget = Math.max(1500, budget - this.packed)
      }
      for (y = 0; y < DOWN; y++) {
        q = null
        for (x = 0; x < ACROSS; x++) {
          if (pic && pic[y * ACROSS + x]) { q = null; this.tiles++; continue }
          if (known && same(want, x, y)) { q = null; continue }
          since[y * ACROSS + x] = at; this.tiles++
          if (!q) { q = { x: x, y: y, n: 0, level: 0 }; parts.push(q) }
          q.n++
        }
      }
      parts.forEach(function (q) { make(q, want); sum += q.p.n })
      // the piece that costs most for its size becomes coarser, until all fits
      while (sum > budget) {
        var m = null, most = 0
        parts.forEach(function (q) { if (q.level < 4 && q.p.n > 60) { var v = q.p.n / q.n / (1 + q.level); if (v > most) { most = v; m = q } } })
        if (!m) break
        sum -= m.p.n; m.level += m.level == 0 ? 2 : 1; make(m, want); sum += m.p.n
      }
      parts.forEach(function (q) { take(q, want, l) })
      if (l.length) finer(want, Math.max(moving && this.films ? 900 : 0, budget - sum), at, 700, l)
      known = true; page.set(want)
      return l
    }
    this.sharpen = function (room, at) { var l = []; finer(page, room, at, 0, l); return l }
  }

  // ---- for the program ----
  var mirror = new Mirror(272), page = null, pw = 0, ph = 0
  function out(l) {
    var n = 0
    l.forEach(function (b) { n += b.length })
    var all = new Uint8Array(n); n = 0
    l.forEach(function (b) { all.set(b, n); n += b.length })
    return { bytes: all, sizes: l.map(function (b) { return b.length }), tiles: mirror.tiles, packed: mirror.packed, rough: mirror.rough() }
  }
  return {
    mirror: function () { return mirror },
    begin: function (rows, films) { if (mirror.rows != rows) mirror = new Mirror(rows); mirror.forget(); mirror.films = films },
    // a picture of the page: red, green, blue, and a fourth that does not matter
    page: function (d, w, h) { this.use(this.thin(d, w, h)) },
    thin: function (d, w, h) {
      var n = w * h, p = new Uint16Array(n)
      for (var i = 0, o = 0; i < n; i++, o += 4) p[i] = Math.floor((d[o] * 31 + 127) / 255) << 11 | Math.floor((d[o + 1] * 63 + 127) / 255) << 5 | Math.floor((d[o + 2] * 31 + 127) / 255)
      return { p: p, w: w, h: h }
    },
    use: function (o) { page = o.p; pw = o.w; ph = o.h },
    // what the Nokia shows of it. turned: 1 and 2 = it lies on its left or right side
    paint: function (vx, vy, turned, budget, at) {
      if (!page) return out([])
      var H = mirror.rows, sw = turned ? H : W, sh = turned ? W : H, want = new Uint16Array(W * H), w = Math.min(sw, pw - vx), h = Math.min(sh, ph - vy)
      for (var j = 0; j < h; j++) for (var i = 0; i < w; i++) want[turned == 1 ? i * W + 239 - j : turned ? (H - 1 - i) * W + j : j * W + i] = page[(vy + j) * pw + vx + i]
      return out(mirror.next(want, budget, at))
    },
    sharpen: function (room, at) { return out(mirror.sharpen(room, at)) }
  }
}
