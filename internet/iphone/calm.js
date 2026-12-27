// Films: the noise that packing leaves in each picture of a film dances, and the Nokia's narrow way is wasted on it. So what
// hardly differs from the last picture stays as it was, and small differences are taken over softly. What really moves is
// taken as it is, at once.
function nkCalm() {
  var old = null, W = 0, H = 0, key = '', B = 8, was = 0
  return function (d, w, h, x0, y0, fw, fh, at) {
    var k = [w, h, x0, y0, fw, fh].join(), x, y, i, j, c, v, o, n, sum, top, dr, dg, db, m, a, x1 = Math.min(w, x0 + fw), y1 = Math.min(h, y0 + fh)
    x0 = Math.max(0, x0); y0 = Math.max(0, y0)
    if (!old || k != key || at - was > 1500) { old = new Uint8ClampedArray(d); key = k; was = at; return }
    was = at
    for (y = y0; y < y1; y += B) for (x = x0; x < x1; x += B) {
      var ye = Math.min(y1, y + B), xe = Math.min(x1, x + B)
      sum = top = n = 0
      for (j = y; j < ye; j++) for (i = x, o = (j * w + x) * 4; i < xe; i++, o += 4) {
        v = Math.abs(2 * (d[o] - old[o]) + 5 * (d[o + 1] - old[o + 1]) + (d[o + 2] - old[o + 2])) / 8; sum += v; if (v > top) top = v; n++
      }
      if (sum < 2.6 * n && top < 14) {             // nothing happens here
        for (j = y; j < ye; j++) { o = (j * w + x) * 4; d.set(old.subarray(o, o + (xe - x) * 4), o) }
        continue
      }
      for (j = y; j < ye; j++) for (i = x, o = (j * w + x) * 4; i < xe; i++, o += 4) {
        dr = d[o] - old[o]; dg = d[o + 1] - old[o + 1]; db = d[o + 2] - old[o + 2]; m = Math.max(Math.abs(dr), Math.abs(dg), Math.abs(db))
        a = m < 6 ? .35 : m < 18 ? .35 + (m - 6) * .054 : 1
        if (a < 1) { d[o] = old[o] + dr * a; d[o + 1] = old[o + 1] + dg * a; d[o + 2] = old[o + 2] + db * a }
        old[o] = d[o]; old[o + 1] = d[o + 1]; old[o + 2] = d[o + 2]
      }
    }
  }
}
