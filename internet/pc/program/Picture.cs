// Pictures: reading the browser's PNG, and writing the short form that WEB on the phone reads (PROTOCOL.md).
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;

namespace PhoneBrowser
{
    public class Frame
    {
        public readonly int W, H; public readonly ushort[] P;
        public Frame(int w, int h) { W = w; H = h; P = new ushort[w * h]; }

        // The same picture in another size. Every new dot is the average of what it covers.
        public Frame Size(int w, int h)
        {
            if (w == W && h == H) return this;
            Frame f = new Frame(w, h); int[] x0, xn, y0, yn; Parts(W, w, out x0, out xn); Parts(H, h, out y0, out yn);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    int r = 0, g = 0, b = 0, sum = 0;
                    for (int j = 0; j < yn.Length / h; j++)
                        for (int i = 0; i < xn.Length / w; i++)
                        {
                            int m = yn[y * (yn.Length / h) + j] * xn[x * (xn.Length / w) + i]; if (m == 0) continue;
                            int c = P[(y0[y] + j) * W + x0[x] + i]; r += m * (c >> 11); g += m * (c >> 5 & 63); b += m * (c & 31); sum += m;
                        }
                    int o = sum / 2; f.P[y * w + x] = (ushort)((r + o) / sum << 11 | (g + o) / sum << 5 | (b + o) / sum);
                }
            return f;
        }
        // For each new dot: the first old one, and how much of each old one from there on (in 64ths)
        static void Parts(int old, int now, out int[] first, out int[] much)
        {
            int k = old / now + 2; first = new int[now]; much = new int[now * k];
            for (int i = 0; i < now; i++)
            {
                double a = (double)i * old / now, e = (double)(i + 1) * old / now; first[i] = (int)a;
                for (int j = 0; j < k && first[i] + j < old; j++) much[i * k + j] = Math.Max(0, (int)Math.Round(64 * (Math.Min(e, first[i] + j + 1) - Math.Max(a, first[i] + j))));
            }
        }
    }

    public static class Png
    {
        static int Int(byte[] b, int o) { return b[o] << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]; }
        public static Frame Read(byte[] b)
        {
            int o = 8, w = 0, h = 0, n = 0;
            MemoryStream z = new MemoryStream();
            while (o + 8 <= b.Length)
            {
                int len = Int(b, o); string t = "" + (char)b[o + 4] + (char)b[o + 5] + (char)b[o + 6] + (char)b[o + 7];
                if (t == "IHDR")
                {
                    w = Int(b, o + 8); h = Int(b, o + 12);
                    if (b[o + 16] != 8 || b[o + 20] != 0 || (b[o + 17] != 2 && b[o + 17] != 6)) throw new Exception("unknown PNG");
                    n = b[o + 17] == 2 ? 3 : 4;
                }
                else if (t == "IDAT") z.Write(b, o + 8, len);
                else if (t == "IEND") break;
                o += 12 + len;
            }
            z.Position = 2;
            Frame f = new Frame(w, h); int s = w * n; byte[] up = new byte[s], row = new byte[s + 1];
            using (DeflateStream d = new DeflateStream(z, CompressionMode.Decompress))
                for (int y = 0; y < h; y++)
                {
                    int g = 0;
                    while (g <= s) { int k = d.Read(row, g, s + 1 - g); if (k == 0) throw new Exception("short PNG"); g += k; }
                    int kind = row[0];
                    for (int i = 0; i < s; i++)
                    {
                        int a = i >= n ? row[i + 1 - n] : 0, u = up[i], c = i >= n ? up[i - n] : 0, v = row[i + 1];
                        if (kind == 1) v += a;
                        else if (kind == 2) v += u;
                        else if (kind == 3) v += (a + u) >> 1;
                        else if (kind == 4)
                        {
                            int p = a + u - c, pa = Math.Abs(p - a), pu = Math.Abs(p - u), pc = Math.Abs(p - c);
                            v += pa <= pu && pa <= pc ? a : pu <= pc ? u : c;
                        }
                        row[i + 1] = (byte)v;
                    }
                    for (int x = 0; x < w; x++) f.P[y * w + x] = To565(row[1 + x * n], row[2 + x * n], row[3 + x * n]);
                    Array.Copy(row, 1, up, 0, s);
                }
            return f;
        }
        public static ushort To565(int r, int g, int b)
        {
            return (ushort)((r * 31 + 127) / 255 << 11 | (g * 63 + 127) / 255 << 5 | (b * 31 + 127) / 255);
        }
    }

    // Bytes for the phone, collected
    public class Pack
    {
        public byte[] B = new byte[65536]; public int N;
        public void Byte(int v) { if (N == B.Length) Array.Resize(ref B, 2 * N); B[N++] = (byte)v; }
        public void Two(int v) { Byte(v); Byte(v >> 8); }

        public void Line(int where, string t)
        {
            t = Plain(t); if (t.Length > 60) t = t.Substring(0, 60);
            Byte('L'); Byte(where); Byte(t.Length); foreach (char c in t) Byte(c);
        }
        // The phone's fonts have only the simple letters.
        public static string Plain(string t)
        {
            System.Text.StringBuilder s = new System.Text.StringBuilder();
            foreach (char c in t.Normalize(System.Text.NormalizationForm.FormD))
            {
                if (c >= ' ' && c < 127) s.Append(c);
                else if (c == '\u2019' || c == '\u2018') s.Append('\'');
                else if (c == '\u201c' || c == '\u201d') s.Append('"');
                else if (c == '\u2013' || c == '\u2014' || c == '\u00b7' || c == '\u2022') s.Append('-');
                else if (c == '\u2026') s.Append("...");
                else if (c == '\u00a0') s.Append(' ');
            }
            return s.ToString().Trim();
        }

// Writes the piece x,y,w,h of p. slack > 0: dots may differ that much from the real colour, which
        // saves many bytes in photos. half: every dot stands for two by two. What the phone will have
        // there goes into 'got'.
        public void Rect(ushort[] p, int wide, int x, int y, int w, int h, int slack, bool half, ushort[] got)
        {
            Byte(half ? 'H' : 'R'); Two(x); Two(y); Two(w); Two(h);
            int gx = x, gy = y, two = half ? 2 : 1; w /= two; h /= two;
            ushort[] seen = new ushort[64]; int c = 0, n = w * h, i = 0;
            ushort[] d = new ushort[n], e = slack > 0 ? new ushort[n] : d;      // e = as the phone gets it
            for (int j = 0; j < h; j++)
                if (!half) Array.Copy(p, (y + j) * wide + x, d, j * w, w);
                else for (int k = 0; k < w; k++)
                {
                    int o = (y + 2 * j) * wide + x + 2 * k, p0 = p[o], p1 = p[o + 1], p2 = p[o + wide], p3 = p[o + wide + 1];
                    d[j * w + k] = (ushort)((p0 >> 11) + (p1 >> 11) + (p2 >> 11) + (p3 >> 11) + 2 >> 2 << 11 |
                        (p0 >> 5 & 63) + (p1 >> 5 & 63) + (p2 >> 5 & 63) + (p3 >> 5 & 63) + 2 >> 2 << 5 | (p0 & 31) + (p1 & 31) + (p2 & 31) + (p3 & 31) + 2 >> 2);
                }
            while (i < n)
            {
                int same = 0, up = 0;
                while (i + same < n && same < 2112 && Near(d[i + same], c, slack)) same++;
                while (i + up < n && up < 4128 && Near(d[i + up], Up(e, d, i, up, w, slack), slack)) up++;
                if (same > 0 && same >= up)
                {
                    if (same <= 64) Byte(0x80 | same - 1); else { int v = same - 65; Byte(0xF8 | v >> 8); Byte(v); }
                    if (slack > 0) for (int k = 0; k < same; k++) e[i + k] = (ushort)c;
                    i += same;
                }
                else if (up > 1 || up == 1 && !Cheap(d[i], c, seen))
                {
                    if (up <= 32) Byte(0xC0 | up - 1); else { int v = up - 33; Byte(0xE0 | v >> 8); Byte(v); }
                    if (slack > 0) for (int k = 0; k < up; k++) e[i + k] = i + k >= w ? e[i + k - w] : (ushort)0;
                    i += up; c = e[i - 1];
                }
                else
                {
                    int q = d[i], k = (q ^ q >> 6 ^ q >> 11) & 63;
                    if (seen[k] == q) Byte(k);
                    else
                    {
                        int r = (q >> 11) - (c >> 11), g = (q >> 5 & 63) - (c >> 5 & 63), b = (q & 31) - (c & 31), like = -1;
                        if (slack > 0) for (int m = 0; m < 64 && like < 0; m++) if (Near(q, seen[m], slack)) like = m;
                        if (like >= 0) { Byte(like); q = seen[like]; }
                        else if (slack > 0 && r >= -2 - slack && r <= 1 + slack && b >= -2 - slack && b <= 1 + slack && g >= -4 - 2 * slack && g <= 2 + 2 * slack)
                        {
                            r = Math.Max(-2, Math.Min(1, r)); b = Math.Max(-2, Math.Min(1, b)); g = Math.Max(-2, Math.Min(1, (int)Math.Floor((g + 1) / 2.0))); if ((c >> 5 & 63) + 2 * g > 63) g--;
                            Byte(0x40 | r + 2 << 4 | g + 2 << 2 | b + 2);
                            q = ((c >> 11) + r & 31) << 11 | ((c >> 5) + 2 * g & 63) << 5 | (c + b & 31);
                        }
                        else if (r >= -2 && r < 2 && b >= -2 && b < 2 && g >= -4 && g <= 2 && (g & 1) == 0)
                            Byte(0x40 | r + 2 << 4 | g / 2 + 2 << 2 | b + 2);
                        else { Byte(0xF0); Two(q); }
                    }
                    e[i++] = (ushort)q; c = q;
                }
                seen[(c ^ c >> 6 ^ c >> 11) & 63] = (ushort)c;
            }
            for (int j = 0; j < h * two; j++)
                if (!half) Array.Copy(e, j * w, got, (gy + j) * wide + gx, w);
                else for (int k = 0; k < 2 * w; k++) got[(gy + j) * wide + gx + k] = e[(j >> 1) * w + (k >> 1)];
        }
        static int Up(ushort[] e, ushort[] d, int i, int k, int w, int slack)
        {
            if (i + k < w) return 0;
            // rows that this very run would have written: their colours come from still further up
            int q = i + k - w; if (slack > 0) while (q >= i) { q -= w; if (q < 0) return 0; }
            return e[q];
        }
        static bool Near(int a, int b, int slack)
        {
            if (a == b) return true;
            if (slack == 0) return false;
            return Math.Abs((a >> 11) - (b >> 11)) <= slack && Math.Abs((a & 31) - (b & 31)) <= slack && Math.Abs((a >> 5 & 63) - (b >> 5 & 63)) <= 2 * slack;
        }
        static bool Cheap(int q, int c, ushort[] seen) { return seen[(q ^ q >> 6 ^ q >> 11) & 63] == q; }
    }

// What the phone has, and how to get from there to a new picture. The phone puts a picture together
    // out of sight and shows it when all of it has come, so a picture may never take long: what costs
    // too many bytes is sent a little coarser first, and exactly as soon as the page is quiet.
    public class Mirror
    {
        public const int W = 240, T = 16, Across = W / T; public readonly int H, Down;
        public readonly ushort[] Now;       // the dots as the phone has them
        readonly ushort[] Page;             // the page they stand for
        readonly bool[] rough;        // sent coarser than the page
        readonly int[] since;          // when this tile changed last
        bool known;                                             // false: the phone's picture is unknown
        public int Tiles;                                       // changed in the last picture
        public bool Films;                                      // the phone can unpack what Film.cs makes
        int good = 55, last = Environment.TickCount - 60000; public int Packed;       // how good the last film was; its bytes

        public Mirror(int rows) { H = rows; Down = H / T; Now = new ushort[W * H]; Page = new ushort[W * H]; rough = new bool[Across * Down]; since = new int[Across * Down]; }
        public void Forget() { known = false; }
        public bool Rough { get { foreach (bool b in rough) if (b) return true; return false; } }

        class Part { public int X, Y, N; public int Level; public Pack P; public ushort[] Got; }
        static readonly int[] Slack = { 0, 1, 2, 1, 2 };

        void Make(Part q, ushort[] want)
        {
            q.P = new Pack(); q.Got = new ushort[W * H];
            q.P.Rect(want, W, q.X * T, q.Y * T, q.N * T, T, Slack[q.Level], q.Level > 2, q.Got);
        }

        // The pieces for a new picture, at most about 'budget' bytes when that is possible.
        // Empty when nothing has changed. The end mark is not in it.
        public List<byte[]> Next(ushort[] want, int budget, int now)
        {
            List<byte[]> l = new List<byte[]>(); Pack o = new Pack();
            if (known && Scroll(want, o)) l.Add(Cut(o));
            List<Part> parts = new List<Part>(); Tiles = 0; int sum = 0; Packed = 0;
            bool[] film = null; bool moving = now - last < 900; last = now;
            if (Films) { if (moving) budget = Math.Max(3500, budget * 2 / 5); film = Pictures(want, budget, now, moving, l); foreach (byte[] b in l) if (b[0] == 'J') Packed += b.Length; budget = Math.Max(1500, budget - Packed); }
            for (int y = 0; y < Down; y++)
            {
                Part q = null;
                for (int x = 0; x < Across; x++)
                {
                    if (film != null && film[y * Across + x]) { q = null; Tiles++; continue; }
                    if (known && Same(want, x, y)) { q = null; continue; }
                    since[y * Across + x] = now; Tiles++;
                    if (q == null) { q = new Part(); q.X = x; q.Y = y; parts.Add(q); }
                    q.N++;
                }
            }
            foreach (Part q in parts) { Make(q, want); sum += q.P.N; }
            // the piece that costs most for its size becomes coarser, until all fits
            while (sum > budget)
            {
                Part m = null; double most = 0;
                foreach (Part q in parts)
                    if (q.Level < 4 && q.P.N > 60) { double v = (double)q.P.N / q.N / (1 + q.Level); if (v > most) { most = v; m = q; } }
                if (m == null) break;
                sum -= m.P.N; m.Level += m.Level == 0 ? 2 : 1; Make(m, want); sum += m.P.N;
            }
            foreach (Part q in parts) Take(q, want, l);
            // room left: make older coarse pieces exact
            if (l.Count > 0) Finer(want, Math.Max(moving && Films ? 900 : 0, budget - sum), now, 700, l);
            known = true; Array.Copy(want, Page, Page.Length);
            return l;
        }
        // Tiles that would cost too much with every dot exact go as in a JPEG picture. Says which.
        bool[] Pictures(ushort[] want, int budget, int now, bool moving, List<byte[]> l)
        {
            bool[] film = new bool[Across * Down]; int[] cost = new int[Across * Down]; int sum = 0, many = 0; Pack p = new Pack(); ushort[] got = new ushort[W * H];
            for (int y = 0; y < Down; y++) for (int x = 0; x < Across; x++)
                if (!known || !Same(want, x, y)) { p.N = 0; p.Rect(want, W, x * T, y * T, T, T, 0, false, got); sum += cost[y * Across + x] = p.N; }
            if (sum <= budget) return film;
            // the dearest first, until all fits; a packed tile costs about 45 bytes
            List<int> order = new List<int>(); for (int i = 0; i < cost.Length; i++) if (cost[i] > 90) order.Add(i);
            order.Sort(delegate(int a, int b) { return cost[b].CompareTo(cost[a]); });
            foreach (int i in order) { if (sum <= budget) break; film[i] = true; many++; sum -= cost[i] - 45; }
            if (many == 0) return film;
            int rest = 0; for (int i = 0; i < cost.Length; i++) if (!film[i]) rest += cost[i];
            int room = Math.Max(budget / 2, budget - rest), size = 0; if (!moving) good = Math.Max(good, 45);
            for (int round = 0; ; round++)
            {
                List<byte[]> o = new List<byte[]>(); size = 0;
                for (int y = 0; y < Down; y += 2)
                {
                    bool any = false; for (int i = y * Across; i < Math.Min(film.Length, (y + 2) * Across); i++) any |= film[i];
                    if (any) { byte[] b = Film.Make(want, y, H, film, good, got); o.Add(b); size += b.Length; }
                }
                bool fits = true; foreach (byte[] b in o) fits &= b.Length < 8000;
                if (fits && (size <= room * 5 / 4 || good <= 12 || round == 3)) { l.AddRange(o); break; }
                good = Math.Max(10, (int)(good * Math.Min(.8, Math.Sqrt((double)room / size))));
            }
            if (size < room * 3 / 4) good = Math.Min(85, good + 1 + good / 10);
            for (int i = 0; i < film.Length; i++)
            {
                if (!film[i]) continue; int x = i % Across * T, y = i / Across * T; bool r = false; since[i] = now;
                for (int j = y; j < y + T; j++) for (int k = x; k < x + T; k++) { int o = j * W + k; Now[o] = got[o]; r |= got[o] != want[o]; }
                rough[i] = r;
            }
            return film;
        }

        // Coarse pieces that did not change for 'age' ms, exactly
        public void Finer(ushort[] want, int room, int now, int age, List<byte[]> l)
        {
            if (room <= 0) return;
            for (int y = 0; y < Down; y++)
                for (int x = 0; x < Across; x++)
                {
                    if (!rough[y * Across + x] || now - since[y * Across + x] < age) continue;
                    Part q = new Part(); q.X = x; q.Y = y;
                    while (x < Across && rough[y * Across + x] && now - since[y * Across + x] >= age) { q.N++; x++; }
                    Make(q, want); if (q.P.N > room && age > 0) return;
                    room -= q.P.N; Take(q, want, l); if (room <= 0) return;
                }
        }
        public List<byte[]> Sharpen(int room, int now) { List<byte[]> l = new List<byte[]>(); Finer(Page, room, now, 0, l); return l; }

        void Take(Part q, ushort[] want, List<byte[]> l)
        {
            l.Add(Cut(q.P));
            for (int y = q.Y * T; y < q.Y * T + T; y++) Array.Copy(q.Got, y * W + q.X * T, Now, y * W + q.X * T, q.N * T);
            for (int x = q.X; x < q.X + q.N; x++)
            {
                bool r = false;
                for (int y = q.Y * T; y < q.Y * T + T && !r; y++)
                    for (int i = x * T; i < x * T + T; i++) if (Now[y * W + i] != want[y * W + i]) { r = true; break; }
                rough[q.Y * Across + x] = r;
            }
        }
        static byte[] Cut(Pack o) { byte[] b = new byte[o.N]; Array.Copy(o.B, b, o.N); return b; }
        bool Same(ushort[] w, int x, int y)
        {
            for (int j = y * T; j < y * T + T; j++) for (int i = x * T; i < x * T + T; i++) if (w[j * W + i] != Page[j * W + i]) return false;
            return true;
        }

        uint[] Rows(ushort[] p)
        {
            uint[] h = new uint[H];
            for (int y = 0; y < H; y++) { uint v = 17; for (int x = 0; x < W; x++) v = v * 16777619 ^ p[y * W + x]; h[y] = v; }
            return h;
        }
        // When a part of the page only moved up or down, the phone can move it itself.
        bool Scroll(ushort[] want, Pack o)
        {
            uint[] a = Rows(Page), b = Rows(want); int bestN = 0, bestY = 0, bestH = 0, best = 0;
            int differ = 0; for (int y = 0; y < H; y++) if (a[y] != b[y]) differ++;
            if (differ < 24) return false;
            for (int n = -240; n <= 240; n++)
            {
                if (n == 0) continue;
                // the stretch where moving gains most; the pointer may spoil some rows in it
                int gain = 0, from = 0;
                for (int y = Math.Max(0, -n); y < H && y + n < H; y++)
                {
                    int v = b[y] == a[y + n] ? (b[y] == a[y] ? 0 : 2) : b[y] == a[y] ? -4 : -1;
                    if (gain <= 0) { gain = 0; from = y; }
                    gain += v;
                    if (gain > best) { best = gain; bestN = n; bestY = from; bestH = y - from + 1; }
                }
            }
            if (best < 48) return false;
            // rows bestY.. come from bestY + n..; the moved part has to hold both places
            int top = Math.Min(bestY, bestY + bestN), end = Math.Max(bestY, bestY + bestN) + bestH, hh = end - top;
            if (Math.Abs(bestN) >= hh) return false;
            o.Byte('S'); o.Two(top); o.Two(hh); o.Two(bestN);
            Shift(Now, top, hh, bestN); Shift(Page, top, hh, bestN);
            // the coarse tiles went along; say so for every tile they may touch now
            bool[] was = (bool[])rough.Clone();
            for (int y = top / T; y <= (end - 1) / T; y++)
                for (int x = 0; x < Across; x++)
                    for (int v = y * T + bestN; v < y * T + T + bestN + T; v += T)
                        { int q = Math.Min(v, y * T + T - 1 + bestN); if (q >= top && q < end && was[q / T * Across + x]) rough[y * Across + x] = true; }
            return true;
        }
        static void Shift(ushort[] a, int top, int h, int n)
        {
            ushort[] old = (ushort[])a.Clone();
            for (int y = 0; y < h; y++) { int q = y + n; if (q >= 0 && q < h) Array.Copy(old, (top + q) * W, a, (top + y) * W, W); }
        }
    }
}
