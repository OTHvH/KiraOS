/* Bytes as text (base64), without help from outside: a script has no atob */
const text64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
const back64 = new Uint8Array(128)
for (let i = 0; i < 64; i++) back64[text64.charCodeAt(i)] = i
/* pieces one after the other, each may end in "=" */
export function bytes64(s: string) {
  const o = new Uint8Array(Math.ceil(s.length * 3 / 4))
  let n = 0
  for (let i = 0; i + 3 < s.length; i += 4) {
    const v = back64[s.charCodeAt(i)] << 18 | back64[s.charCodeAt(i + 1)] << 12 | back64[s.charCodeAt(i + 2)] << 6 | back64[s.charCodeAt(i + 3)]
    o[n++] = v >> 16
    if (s[i + 2] !== "=") o[n++] = v >> 8 & 255
    if (s[i + 3] !== "=") o[n++] = v & 255
  }
  return o.subarray(0, n)
}
export function in64(b: Uint8Array) {
  let s = ""
  for (let i = 0; i < b.length; i += 3) {
    const v = b[i] << 16 | (b[i + 1] ?? 0) << 8 | (b[i + 2] ?? 0)
    s += text64[v >> 18] + text64[v >> 12 & 63] + (i + 1 < b.length ? text64[v >> 6 & 63] : "=") + (i + 2 < b.length ? text64[v & 63] : "=")
  }
  return s
}
