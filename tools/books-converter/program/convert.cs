// Turns books (EPUB, TXT) and manga (CBZ, ZIP, CBR, folders of pictures) into
// files for the Books and Manga apps on the phone. See FORMAT.txt.
// Written for the C# compiler that is part of Windows (C# 5), so no newer syntax.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

namespace PhoneReader {

public class Problem : Exception { public Problem(string m) : base(m) { } }

// ---- Small tools ----------------------------------------------------------

static class Tool
{
    public static uint Hash(string s)
    {
        uint h = 2166136261;
        foreach (byte b in Encoding.UTF8.GetBytes(s)) h = (h ^ b) * 16777619;
        return h == 0 ? 1 : h;
    }

    // Up to 5 letters of the title and 3 more signs, so names are short and never clash
    public static string ShortName(string title, uint id)
    {
        const string signs = "0123456789ABCDEFGHJKLMNPQRSTUVWXYZ";
        StringBuilder b = new StringBuilder();
        foreach (char c in title.Normalize(NormalizationForm.FormD).ToUpperInvariant())
            if (b.Length < 5 && (c >= 'A' && c <= 'Z' || c >= '0' && c <= '9')) b.Append(c);
        while (b.Length < 8) { b.Append(signs[(int)(id % 34)]); id /= 34; }
        return b.ToString();
    }

    // "2" before "10"
    public static int Natural(string a, string b)
    {
        int i = 0, j = 0;
        while (i < a.Length && j < b.Length) {
            if (IsDigit(a[i]) && IsDigit(b[j])) {
                int si = i, sj = j;
                while (i < a.Length && IsDigit(a[i])) i++;
                while (j < b.Length && IsDigit(b[j])) j++;
                string x = a.Substring(si, i - si).TrimStart('0'), y = b.Substring(sj, j - sj).TrimStart('0');
                int r = x.Length != y.Length ? x.Length - y.Length : string.CompareOrdinal(x, y);
                if (r != 0) return r;
            } else {
                int r = char.ToUpperInvariant(a[i]).CompareTo(char.ToUpperInvariant(b[j]));
                if (r != 0) return r;
                i++; j++;
            }
        }
        return (a.Length - i) - (b.Length - j);
    }
    static bool IsDigit(char c) { return c >= '0' && c <= '9'; }

    public static bool IsPicture(string n)
    {
        string e = Path.GetExtension(n).ToLowerInvariant();
        return !Path.GetFileName(n).StartsWith(".") && !n.Contains("__MACOSX") &&
               (e == ".jpg" || e == ".jpeg" || e == ".png" || e == ".webp" || e == ".bmp" || e == ".gif" || e == ".avif" || e == ".jxl");
    }

    public static byte[] ReadAll(ZipArchiveEntry e)
    {
        using (Stream s = e.Open())
        using (MemoryStream m = new MemoryStream()) { s.CopyTo(m); return m.ToArray(); }
    }

    public static void Put16(byte[] d, int at, int v) { d[at] = (byte)v; d[at + 1] = (byte)(v >> 8); }
    public static void Put32(byte[] d, int at, uint v) { Put16(d, at, (int)(v & 65535)); Put16(d, at + 2, (int)(v >> 16)); }

    public static byte[] Pad(byte[] d)
    {
        byte[] r = new byte[(d.Length + 511) / 512 * 512];
        Buffer.BlockCopy(d, 0, r, 0, d.Length);
        return r;
    }

    // Writes under another name first, so that a stopped run leaves no half file
    public static void Finish(string temp, string file)
    {
        if (File.Exists(file)) File.Delete(file);
        File.Move(temp, file);
    }
}

// A picture as bytes: 1 (grey) or 3 (blue, green, red) per dot
class Raster
{
    public int W, H, N;
    public byte[] D;
    public Raster(int w, int h, int n) { W = w; H = h; N = n; D = new byte[w * h * n]; }

    public static Raster Load(byte[] file)
    {
        Bitmap b = null;
        try { b = new Bitmap(new MemoryStream(file)); }
        catch (Exception) { b = new Bitmap(new MemoryStream(ByWindows(file))); }
        using (b) return From(b);
    }

    // Formats like WEBP: the picture decoders of Windows itself, if it has one for them
    static byte[] ByWindows(byte[] file)
    {
        const string where = ", PresentationCore, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35";
        Type frame = Type.GetType("System.Windows.Media.Imaging.BitmapFrame" + where, false);
        Type png = Type.GetType("System.Windows.Media.Imaging.PngBitmapEncoder" + where, false);
        if (frame == null || png == null) throw new Problem("this kind of picture is not known here");
        MethodInfo make = frame.GetMethods().First(m => m.Name == "Create" && m.GetParameters().Length == 3 &&
                                                        m.GetParameters()[0].ParameterType == typeof(Stream));
        ParameterInfo[] p = make.GetParameters();
        object one = make.Invoke(null, new object[] { new MemoryStream(file), Enum.ToObject(p[1].ParameterType, 0),
                                                      Enum.ToObject(p[2].ParameterType, 1) });
        object encoder = Activator.CreateInstance(png);
        System.Collections.IList frames = (System.Collections.IList)png.GetProperty("Frames").GetValue(encoder, null);
        frames.Add(one);
        MemoryStream to = new MemoryStream();
        png.GetMethod("Save").Invoke(encoder, new object[] { to });
        return to.ToArray();
    }

    public static Raster From(Bitmap b)
    {
        Raster r = new Raster(b.Width, b.Height, 3);
        Bitmap flat = b;
        if (b.PixelFormat != PixelFormat.Format24bppRgb) {      // see-through parts become white
            flat = new Bitmap(b.Width, b.Height, PixelFormat.Format24bppRgb);
            using (Graphics g = Graphics.FromImage(flat)) {
                g.Clear(Color.White);
                g.DrawImage(b, new Rectangle(0, 0, b.Width, b.Height), 0, 0, b.Width, b.Height, GraphicsUnit.Pixel);
            }
        }
        BitmapData d = flat.LockBits(new Rectangle(0, 0, r.W, r.H), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
        for (int y = 0; y < r.H; y++)
            Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), r.D, y * r.W * 3, r.W * 3);
        flat.UnlockBits(d);
        if (flat != b) flat.Dispose();
        return r;
    }

    public bool Colourful()
    {
        if (N == 1) return false;
        long far = 0, all = 0;
        for (int i = 0; i < D.Length; i += 3 * 7) {
            int hi = Math.Max(D[i], Math.Max(D[i + 1], D[i + 2])), lo = Math.Min(D[i], Math.Min(D[i + 1], D[i + 2]));
            if (hi - lo > 40) far++;
            all++;
        }
        return far * 50 > all;          // more than 2 %
    }

    public Raster Grey()
    {
        if (N == 1) return this;
        Raster r = new Raster(W, H, 1);
        for (int i = 0; i < r.D.Length; i++)
            r.D[i] = (byte)((D[3 * i] * 29 + D[3 * i + 1] * 150 + D[3 * i + 2] * 77) >> 8);
        return r;
    }

    public Raster Cut(int x, int y, int w, int h)
    {
        Raster r = new Raster(w, h, N);
        for (int j = 0; j < h; j++) Buffer.BlockCopy(D, ((y + j) * W + x) * N, r.D, j * w * N, w * N);
        return r;
    }

    // Every new dot is the average of the area it covers (or in between dots when it grows)
    public Raster Size(int w, int h)
    {
        if (w == W && h == H) return this;
        return Across(w).Down(h);
    }

    static void Weights(int from, int to, int i, out int first, out float[] w)
    {
        double scale = (double)from / to, reach = Math.Max(scale, 1.0), mid = (i + 0.5) * scale - 0.5;
        first = (int)Math.Ceiling(mid - reach);
        int last = (int)Math.Floor(mid + reach);
        w = new float[last - first + 1];
        double sum = 0;
        for (int k = 0; k < w.Length; k++) sum += w[k] = (float)Math.Max(0, 1 - Math.Abs(first + k - mid) / reach);
        for (int k = 0; k < w.Length; k++) w[k] /= (float)sum;
    }

    Raster Across(int w)
    {
        Raster r = new Raster(w, H, N);
        for (int x = 0; x < w; x++) {
            int first; float[] f;
            Weights(W, w, x, out first, out f);
            int[] at = new int[f.Length];
            for (int k = 0; k < f.Length; k++) at[k] = Math.Min(W - 1, Math.Max(0, first + k)) * N;
            for (int y = 0; y < H; y++)
                for (int c = 0; c < N; c++) {
                    float s = 0.5f;
                    int row = y * W * N + c;
                    for (int k = 0; k < f.Length; k++) s += D[row + at[k]] * f[k];
                    r.D[(y * w + x) * N + c] = (byte)Math.Min(255f, s);
                }
        }
        return r;
    }

    Raster Down(int h)
    {
        Raster r = new Raster(W, h, N);
        int n = W * N;
        for (int y = 0; y < h; y++) {
            int first; float[] f;
            Weights(H, h, y, out first, out f);
            float[] sum = new float[n];
            for (int k = 0; k < f.Length; k++) {
                int from = Math.Min(H - 1, Math.Max(0, first + k)) * n;
                float v = f[k];
                for (int i = 0; i < n; i++) sum[i] += D[from + i] * v;
            }
            for (int i = 0; i < n; i++) r.D[y * n + i] = (byte)Math.Min(255f, sum[i] + 0.5f);
        }
        return r;
    }

    // Makes lines clearer after shrinking
    public void Sharpen(float much)
    {
        byte[] o = (byte[])D.Clone();
        int n = W * N;
        for (int y = 1; y < H - 1; y++)
            for (int i = N; i < n - N; i++) {
                int a = y * n + i;
                float v = o[a] + much * (o[a] - 0.25f * (o[a - n] + o[a + n] + o[a - N] + o[a + N]));
                D[a] = (byte)(v < 0 ? 0 : v > 255 ? 255 : v);
            }
    }

    // Grey paper becomes white, washed-out ink becomes black
    public void Stretch()
    {
        int[] count = new int[256];
        for (int i = 0; i < D.Length; i++) count[D[i]]++;
        int lo = 0, hi = 255, few = D.Length / 200, s = 0;
        while (lo < 80 && (s += count[lo]) < few) lo++;
        s = 0;
        while (hi > 180 && (s += count[hi]) < few * 4) hi--;
        if (lo == 0 && hi == 255) return;
        byte[] map = new byte[256];
        for (int i = 0; i < 256; i++) map[i] = (byte)Math.Max(0, Math.Min(255, (i - lo) * 255 / (hi - lo)));
        for (int i = 0; i < D.Length; i++) D[i] = map[D[i]];
    }

    // Takes off empty edges, at most an eighth of the page on each side
    public Raster Trim()
    {
        Raster g = Grey();
        int l = 0, r = W, t = 0, b = H;
        while (l < W / 8 && g.Empty(l, 0, 0, 1, H)) l++;
        while (r > W - W / 8 && g.Empty(r - 1, 0, 0, 1, H)) r--;
        while (t < H / 8 && g.Empty(0, t, 1, 0, W)) t++;
        while (b > H - H / 8 && g.Empty(0, b - 1, 1, 0, W)) b--;
        int gap = Math.Max(2, W / 100);
        l = Math.Max(0, l - gap); t = Math.Max(0, t - gap); r = Math.Min(W, r + gap); b = Math.Min(H, b + gap);
        return l == 0 && t == 0 && r == W && b == H ? this : Cut(l, t, r - l, b - t);
    }

    bool Empty(int x, int y, int dx, int dy, int n)
    {
        int bad = 0;
        for (int i = 0; i < n; i++, x += dx, y += dy) if (D[y * W + x] < 225) bad++;
        return bad * 200 <= n;
    }
}

// Files that are made of blocks of 512 bytes
class Blocks : IDisposable
{
    readonly FileStream f;
    public uint Count;
    public Blocks(string name) { f = new FileStream(name, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 16); }
    public uint Add(byte[] d)
    {
        uint at = Count;
        d = d.Length % 512 == 0 ? d : Tool.Pad(d);
        f.Write(d, 0, d.Length);
        Count += (uint)(d.Length / 512);
        return at;
    }
    public void AddFile(string name)
    {
        byte[] part = new byte[1 << 20];
        using (FileStream i = File.OpenRead(name)) {
            int n;
            while ((n = i.Read(part, 0, part.Length)) > 0) { f.Write(part, 0, n); Count += (uint)(n / 512); }
        }
    }
    public void Rewrite(uint block, byte[] d)
    {
        long end = f.Position;
        f.Position = (long)block * 512;
        f.Write(d, 0, d.Length);
        f.Position = end;
    }
    public void Dispose() { f.Dispose(); }
}

// ---- Text ------------------------------------------------------------------

enum Script { Neutral, Left, Right, Asian }

class Fonts : IDisposable
{
    readonly Dictionary<string, Font> made = new Dictionary<string, Font>();
    readonly Dictionary<string, float> widths = new Dictionary<string, float>();
    static readonly Dictionary<Script, string> family = new Dictionary<Script, string>();
    public readonly StringFormat Format;
    readonly Bitmap dot = new Bitmap(1, 1);
    readonly Graphics g;

    public Fonts()
    {
        Format = (StringFormat)StringFormat.GenericTypographic.Clone();
        Format.FormatFlags |= StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
        g = Graphics.FromImage(dot);
        g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
    }

    static string Family(Script s)
    {
        string name;
        lock (family) {
            if (family.TryGetValue(s, out name)) return name;
            string[] list = s == Script.Right ? new[] { "Segoe UI", "Tahoma", "Noto Naskh Arabic", "Arial", "DejaVu Sans" }
                : s == Script.Asian ? new[] { "Yu Gothic", "MS Gothic", "Microsoft YaHei", "Malgun Gothic", "Noto Sans CJK JP", "Arial" }
                : new[] { "Georgia", "Times New Roman", "Liberation Serif", "DejaVu Serif" };
            name = null;
            foreach (string n in list) {
                try { using (FontFamily f = new FontFamily(n)) if (f.Name == n) { name = n; break; } }
                catch (ArgumentException) { }
            }
            if (name == null) name = FontFamily.GenericSerif.Name;
            family[s] = name;
            return name;
        }
    }

    public Font Get(Script s, int size, FontStyle style)
    {
        string key = (int)s + "/" + size + "/" + (int)style;
        Font f;
        if (!made.TryGetValue(key, out f)) {
            if (s == Script.Right) style &= ~FontStyle.Italic;
            made[key] = f = new Font(Family(s), size, style, GraphicsUnit.Pixel);
        }
        return f;
    }

    public float Width(string t, Script s, int size, FontStyle style)
    {
        string key = (int)s + "/" + size + "/" + (int)style + "/" + t;
        float w;
        if (!widths.TryGetValue(key, out w)) {
            w = g.MeasureString(t, Get(s, size, style), new PointF(0, 0), Format).Width;
            if (widths.Count > 200000) widths.Clear();
            widths[key] = w;
        }
        return w;
    }

    public void Dispose()
    {
        foreach (Font f in made.Values) f.Dispose();
        g.Dispose(); dot.Dispose(); Format.Dispose();
    }
}

// A run of letters in one direction, without spaces
class Piece
{
    public string Text;
    public Script Kind;
    public FontStyle Style;
    public int Place;           // of its first letter in the book
    public bool Space;          // there is a space before it
    public bool Break;          // a line may start with it
    public float W;
    public Script Dir;
}

class Paragraph
{
    public List<Piece> Pieces = new List<Piece>();
    public int Head;            // 0 = text, 1.. = headline
    public bool Middle, NewPage, Right, Quote, Gap, Flat;    // Flat: no indent, after a line break
    public byte[] Picture;
    public int Place;
}

static class Letters
{
    public static Script Of(char c)
    {
        if (c >= 0x0590 && c <= 0x08FF || c >= 0xFB1D && c <= 0xFDFF || c >= 0xFE70 && c <= 0xFEFE) return Script.Right;
        if (c >= 0x2E80 && c <= 0x9FFF || c >= 0xAC00 && c <= 0xD7AF || c >= 0xF900 && c <= 0xFAFF || c >= 0xFF00 && c <= 0xFFEF)
            return Script.Asian;
        if (char.IsLetterOrDigit(c) || char.IsSurrogate(c)) return Script.Left;
        return Script.Neutral;
    }

    static bool Mark(char c)
    {
        System.Globalization.UnicodeCategory u = char.GetUnicodeCategory(c);
        return u == System.Globalization.UnicodeCategory.NonSpacingMark || c == '\u200C' || c == '\u200D' || c == '\u0640';
    }

    static bool NoStart(char c) { return "\u3001\u3002\uFF0C\uFF0E\uFF01\uFF1F\u300D\u300F\u3011\uFF09\u30FC\u3083\u3085\u3087\u3063\u30E3\u30E5\u30E7\u30C3\uFF1A\uFF1B".IndexOf(c) >= 0; }

    // Splits a word in pieces that each have one direction
    public static void Split(string word, FontStyle style, int place, bool space, List<Piece> to)
    {
        int i = 0;
        bool first = true;
        while (i < word.Length) {
            int start = i;
            Script k = Of(word[i]);
            if (k == Script.Asian) {
                i++;
                while (i < word.Length && NoStart(word[i])) i++;
            } else if (k == Script.Neutral && HasRight(word)) {
                i++;                    // signs next to Arabic or Hebrew are placed one by one
            } else {
                i++;
                while (i < word.Length) {
                    Script n = Of(word[i]);
                    if (n == Script.Asian || (k != Script.Right && n == Script.Right)) break;
                    if (k == Script.Right && n != Script.Right && !Mark(word[i])) break;
                    if (k == Script.Left && n == Script.Neutral && HasRight(word) &&
                        !(i + 1 < word.Length && Of(word[i + 1]) == Script.Left)) break;
                    i++;
                    // a long word may be cut after a dash
                    if ((word[i - 1] == '-' || word[i - 1] == '\u2014' || word[i - 1] == '\u2013') && i - start > 1 && !HasRight(word)) break;
                }
            }
            Piece p = new Piece();
            p.Text = word.Substring(start, i - start);
            p.Kind = p.Dir = k;
            p.Style = style;
            p.Place = place + start;
            p.Space = first && space;
            p.Break = first ? space : k == Script.Asian || Asian(word, start - 1) || EndsWithDash(word, start) && !HasRight(word);
            to.Add(p);
            first = false;
        }
    }
    static bool Asian(string w, int i) { return i >= 0 && Of(w[i]) == Script.Asian; }
    static bool EndsWithDash(string w, int i) { return i > 0 && (w[i - 1] == '-' || w[i - 1] == '\u2014' || w[i - 1] == '\u2013'); }
    static bool HasRight(string w) { foreach (char c in w) if (Of(c) == Script.Right) return true; return false; }

    public static string Mirror(string s)
    {
        if (s.Length != 1) return s;
        const string a = "()[]{}<>\u00AB\u00BB\u2039\u203A", b = ")(][}{><\u00BB\u00AB\u203A\u2039";
        int i = a.IndexOf(s[0]);
        return i < 0 ? s : b.Substring(i, 1);
    }

    // The pieces of a line from left to right, as they are shown
    public static List<Piece> Show(List<Piece> line, bool right)
    {
        Script main = right ? Script.Right : Script.Left;
        int n = line.Count;
        for (int i = 0; i < n; i++) line[i].Dir = line[i].Kind == Script.Asian ? Script.Left : line[i].Kind;
        for (int i = 0; i < n; i++)
            if (line[i].Dir == Script.Neutral) {
                int j = i;
                while (j < n && line[j].Dir == Script.Neutral) j++;
                Script before = i > 0 ? line[i - 1].Dir : main, after = j < n ? line[j].Dir : main;
                for (; i < j; i++) line[i].Dir = before == after ? before : main;
            }
        List<Piece> r = new List<Piece>(line);
        if (right) r.Reverse();
        for (int i = 0; i < n; i++)
            if (r[i].Dir != main) {
                int j = i;
                while (j < n && r[j].Dir != main) j++;
                r.Reverse(i, j - i);
                i = j;
            }
        return r;
    }
}

// Pictures of text with 4 shades
static class Text2
{
    public static byte[] Pack(Bitmap b)
    {
        int w = b.Width, h = b.Height;
        byte[] r = new byte[(w + 3) / 4 * h];
        byte[] line = new byte[w * 4];
        BitmapData d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        for (int y = 0; y < h; y++) {
            Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), line, 0, line.Length);
            for (int x = 0; x < w; x++) {
                int ink = 255 - (line[4 * x] + 2 * line[4 * x + 1] + line[4 * x + 2]) / 4;
                int v = ink < 36 ? 0 : ink < 105 ? 1 : ink < 185 ? 2 : 3;
                r[y * ((w + 3) / 4) + x / 4] |= (byte)(v << (6 - 2 * (x & 3)));
            }
        }
        b.UnlockBits(d);
        return r;
    }

    public static Bitmap Sheet(int w, int h, out Graphics g)
    {
        Bitmap b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        g = Graphics.FromImage(b);
        g.Clear(Color.White);
        g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
        return b;
    }

    public static List<Piece> Words(string text, FontStyle style)
    {
        List<Piece> l = new List<Piece>();
        foreach (string w in text.Split(new[] { ' ', '\t', '\n', '\r', '\u00A0' }, StringSplitOptions.RemoveEmptyEntries))
            Letters.Split(w, style, 0, l.Count > 0, l);
        return l;
    }

    public static bool IsRight(List<Piece> l)
    {
        foreach (Piece p in l)
            if (p.Kind == Script.Right) return true;
            else if (p.Kind != Script.Neutral && !char.IsDigit(p.Text[0])) return false;
        return false;
    }

    public static float Gap(Fonts f, Piece p, int size) { return p.Space ? f.Width(" ", p.Kind == Script.Right ? Script.Right : Script.Left, size, FontStyle.Regular) + (p.Kind == Script.Right ? 1 : 0) : 0; }

    public static List<List<Piece>> Lines(Fonts f, List<Piece> pieces, int size, int wide, int indent)
    {
        List<List<Piece>> lines = new List<List<Piece>>();
        List<Piece> line = new List<Piece>();
        float x = indent;
        Queue<Piece> todo = new Queue<Piece>();
        foreach (Piece piece in pieces) {
            todo.Enqueue(piece);
            while (todo.Count > 0) {
                Piece p = todo.Dequeue();
                p.W = f.Width(p.Text, p.Kind, size, p.Style);
                float gap = line.Count > 0 ? Gap(f, p, size) : 0;
                if (x + gap + p.W > wide && line.Count > 0) {
                    // go back to the last place where a line may end
                    int cut = line.Count;
                    if (!p.Break) {
                        cut--;
                        while (cut > 0 && !line[cut].Break) cut--;
                    }
                    if (cut > 0) {
                        List<Piece> rest = line.GetRange(cut, line.Count - cut);
                        line.RemoveRange(cut, line.Count - cut);
                        lines.Add(line);
                        line = rest;
                        x = 0;
                        for (int i = 0; i < line.Count; i++) x += line[i].W + (i > 0 ? Gap(f, line[i], size) : 0);
                        gap = line.Count > 0 ? Gap(f, p, size) : 0;
                    } else {
                        lines.Add(line);
                        line = new List<Piece>();
                        x = gap = 0;
                    }
                }
                if (x + gap + p.W > wide && p.Text.Length > 1) {
                    // one word that is wider than the line: cut it
                    int n = p.Text.Length;
                    while (n > 1 && x + gap + f.Width(p.Text.Substring(0, n), p.Kind, size, p.Style) > wide) n--;
                    if (n < p.Text.Length) {
                        if (n > 1 && char.IsLowSurrogate(p.Text[n])) n--;
                        Piece q = new Piece();
                        q.Text = p.Text.Substring(n); q.Kind = q.Dir = p.Kind; q.Style = p.Style; q.Place = p.Place + n; q.Break = true;
                        p.Text = p.Text.Substring(0, n);
                        p.W = f.Width(p.Text, p.Kind, size, p.Style);
                        todo.Enqueue(q);
                    }
                }
                line.Add(p);
                x += gap + p.W;
            }
        }
        if (line.Count > 0) lines.Add(line);
        return lines;
    }

    public static void DrawLine(Graphics g, Fonts f, List<Piece> line, int size, float left, float base_, int wide, bool right, bool middle, int indent)
    {
        float total = 0;
        for (int i = 0; i < line.Count; i++) total += line[i].W + (i > 0 ? Gap(f, line[i], size) : 0);
        float x = middle ? left + (wide - total) / 2 : right ? left + wide - indent - total : left + indent;
        List<Piece> show = Letters.Show(line, right);
        for (int i = 0; i < show.Count; i++) {
            Piece p = show[i];
            // the space belongs to the piece that comes later in the text
            if (i > 0) {
                Piece later = line.IndexOf(show[i - 1]) > line.IndexOf(p) ? show[i - 1] : p;
                x += Gap(f, later, size);
            }
            Font font = f.Get(p.Kind, size, p.Style);
            FontFamily y = font.FontFamily;
            float up = font.Size * y.GetCellAscent(font.Style) / y.GetEmHeight(font.Style);
            string t = p.Kind == Script.Neutral && p.Dir == Script.Right ? Letters.Mirror(p.Text) : p.Text;
            g.DrawString(t, font, Brushes.Black, (float)Math.Round(x), (float)Math.Round(base_ - up), f.Format);
            x += p.W;
        }
    }

    // A few lines in a small picture: titles
    public static byte[] Label(Fonts f, string title, string under, int w, int h, int size, int max)
    {
        Graphics g;
        using (Bitmap b = Sheet(w, h, out g))
        using (g) {
            int step = size + 3, y = size;
            foreach (string t in new[] { title, under }) {
                if (string.IsNullOrEmpty(t)) continue;
                bool isUnder = t == under;
                int s = isUnder ? size - 3 : size;
                if (isUnder) y--;
                List<Piece> p = Words(t, isUnder || max == 1 ? FontStyle.Regular : FontStyle.Bold);
                bool right = IsRight(p);
                List<List<Piece>> lines = Lines(f, p, s, w - 2, 0);
                int n = Math.Min(lines.Count, isUnder ? 1 : max);
                for (int i = 0; i < n; i++, y += step) {
                    if (i == n - 1 && lines.Count > n) {
                        Piece dots = new Piece();
                        dots.Text = "..."; dots.Kind = Script.Neutral; dots.W = f.Width("...", Script.Neutral, s, FontStyle.Regular);
                        float used = dots.W;
                        foreach (Piece q in lines[i]) used += q.W + Gap(f, q, s);
                        while (used > w - 2 && lines[i].Count > 1) { Piece q = lines[i][lines[i].Count - 1]; used -= q.W + Gap(f, q, s); lines[i].RemoveAt(lines[i].Count - 1); }
                        lines[i].Add(dots);
                    }
                    DrawLine(g, f, lines[i], s, 1, y, w - 2, right, false, 0);
                }
            }
            return Pack(b);
        }
    }

    public static byte[] Entry(Fonts f, uint a, uint order, string name, string title)
    {
        byte[] e = new byte[1024];
        Tool.Put32(e, 0, a);
        Tool.Put32(e, 4, order);
        Encoding.ASCII.GetBytes(name.PadRight(8), 0, 8, e, 8);
        byte[] p = Label(f, title, "", 208, 19, 14, 1);
        Buffer.BlockCopy(p, 0, e, 36, p.Length);
        return e;
    }
}

// The packing of book pages (see FORMAT.txt)
class Packer
{
    readonly int[] head = new int[65536], prev = new int[24000];

    public byte[] Pack(byte[] page)
    {
        const int back = 1024;
        byte[] d = new byte[page.Length + back];
        Buffer.BlockCopy(page, 0, d, back, page.Length);
        for (int i = 0; i < head.Length; i++) head[i] = -1;
        List<byte> r = new List<byte>(6000);
        int control = 0, bit = 8, p = 0;
        for (; p < back; p++) Remember(d, p);
        while (p < d.Length) {
            if (bit == 8) { control = r.Count; r.Add(0); bit = 0; }
            int best = 0, from = 0, most = Math.Min(34, d.Length - p);
            if (most >= 3)
                for (int q = head[Key(d, p)], tries = 48; q >= 0 && p - q <= back && tries > 0; q = prev[q], tries--) {
                    int n = 0;
                    while (n < most && d[q + n] == d[p + n]) n++;
                    if (n > best) { best = n; from = p - q; if (n == most) break; }
                }
            if (best >= 3) {
                int o = from - 1;
                r.Add((byte)o);
                r.Add((byte)((best - 3) << 3 | o >> 8));
            } else {
                r[control] |= (byte)(1 << bit);
                r.Add(d[p]);
                best = 1;
            }
            bit++;
            while (best-- > 0) Remember(d, p++);
        }
        return r.ToArray();
    }
    static int Key(byte[] d, int p) { return ((d[p] << 8 | d[p + 1]) ^ d[p + 2] * 0x9D) & 65535; }
    void Remember(byte[] d, int p)
    {
        if (p + 2 >= d.Length) return;
        int k = Key(d, p);
        prev[p] = head[k];
        head[k] = p;
    }
}

class Book
{
    public string Title = "", Author = "";
    public List<Paragraph> Text = new List<Paragraph>();
    public List<KeyValuePair<string, int>> Chapters = new List<KeyValuePair<string, int>>();    // title, place
    public byte[] Cover;
    public int Length;

    public void Add(Paragraph p)
    {
        if (p.Pieces.Count == 0 && p.Picture == null) return;
        p.Right = Text2.IsRight(p.Pieces);
        Text.Add(p);
    }
}

// ---- Reading EPUB and TXT ------------------------------------------------------

static class BookReader
{
    public static Book Read(string file)
    {
        Book b = Path.GetExtension(file).ToLowerInvariant() == ".epub" ? Epub(file) : Plain(file);
        if (b.Title.Trim() == "") b.Title = Path.GetFileNameWithoutExtension(file).Replace('_', ' ');
        if (!b.Text.Any(p => p.Pieces.Count > 0)) throw new Problem("there is no text in it (maybe it is protected or has only pictures)");
        if (b.Chapters.Count == 0) b.Chapters.Add(new KeyValuePair<string, int>("Start", 0));
        return b;
    }

    static string Decode(byte[] d)
    {
        if (d.Length > 2 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF) return Encoding.UTF8.GetString(d, 3, d.Length - 3);
        if (d.Length > 1 && d[0] == 0xFF && d[1] == 0xFE) return Encoding.Unicode.GetString(d, 2, d.Length - 2);
        if (d.Length > 1 && d[0] == 0xFE && d[1] == 0xFF) return Encoding.BigEndianUnicode.GetString(d, 2, d.Length - 2);
        try { return new UTF8Encoding(false, true).GetString(d); }
        catch (ArgumentException) { return Encoding.Default.GetString(d); }     // the PC's own old code page
    }

    static readonly Regex chapterLine = new Regex(@"^(chapter|capitolo|chapitre|part|parte|book|libro|prologue|prologo|epilogue|epilogo|\u0627\u0644\u0641\u0635\u0644|\u0627\u0644\u0628\u0627\u0628)\b.{0,60}$", RegexOptions.IgnoreCase);

    static Book Plain(string file)
    {
        Book b = new Book();
        string all = Decode(File.ReadAllBytes(file)).Replace("\r\n", "\n").Replace('\r', '\n').Replace("\f", "\n\n");
        Match m = Regex.Match(all.Substring(0, Math.Min(3000, all.Length)), @"^Title:[ \t]*(.+)$", RegexOptions.Multiline);
        if (m.Success) b.Title = m.Groups[1].Value.Trim();
        m = Regex.Match(all.Substring(0, Math.Min(3000, all.Length)), @"^Author:[ \t]*(.+)$", RegexOptions.Multiline);
        if (m.Success) b.Author = m.Groups[1].Value.Trim();
        // Files with short lines and empty lines between paragraphs, or one line per paragraph?
        string[] lines = all.Split('\n');
        int filled = lines.Count(l => l.Trim() != ""), empty = lines.Length - filled;
        bool wrapped = empty * 12 > filled && lines.Count(l => l.Length > 120) * 10 < filled;
        List<string> parts = wrapped ? Regex.Split(all, @"\n[ \t]*\n+").ToList() : lines.ToList();
        foreach (string part in parts) {
            string t = Regex.Replace(part, @"\s+", " ").Trim();
            if (t == "") continue;
            Paragraph p = new Paragraph();
            p.Place = b.Length;
            if (chapterLine.IsMatch(t)) {
                p.Head = 2; p.Middle = true; p.NewPage = true;
                b.Chapters.Add(new KeyValuePair<string, int>(t, p.Place));
            }
            Append(b, p, t, p.Head > 0 ? FontStyle.Bold : FontStyle.Regular, false);
            b.Add(p);
        }
        return b;
    }

    static void Append(Book b, Paragraph p, string t, FontStyle style, bool space)
    {
        int i = 0;
        while (i < t.Length) {
            if (t[i] == ' ') { space = true; i++; continue; }
            int j = t.IndexOf(' ', i);
            if (j < 0) j = t.Length;
            Letters.Split(t.Substring(i, j - i), style, b.Length, space && p.Pieces.Count > 0, p.Pieces);
            b.Length += j - i + 1;
            space = false;
            i = j;
        }
    }

    static string Attribute(string tag, string name)
    {
        Match m = Regex.Match(tag, @"[\s:]" + name + @"\s*=\s*(?:""([^""]*)""|'([^']*)')", RegexOptions.IgnoreCase);
        return m.Success ? WebUtility.HtmlDecode(m.Groups[1].Success ? m.Groups[1].Value : m.Groups[2].Value) : "";
    }

    static string Inside(string xml, string tag)
    {
        Match m = Regex.Match(xml, "<(?:\\w+:)?" + tag + @"\b[^>]*>(.*?)</(?:\w+:)?" + tag + ">", RegexOptions.Singleline | RegexOptions.IgnoreCase);
        return m.Success ? WebUtility.HtmlDecode(Regex.Replace(Regex.Replace(m.Groups[1].Value, "<[^>]*>", ""), @"\s+", " ")).Trim() : "";
    }

    static string Join(string from, string to)
    {
        to = Uri.UnescapeDataString(to.Split('#')[0]);
        string dir = from.Contains("/") ? from.Substring(0, from.LastIndexOf('/')) : "";
        List<string> parts = new List<string>();
        foreach (string s in (dir + "/" + to).Split('/'))
            if (s == "..") { if (parts.Count > 0) parts.RemoveAt(parts.Count - 1); }
            else if (s != "" && s != ".") parts.Add(s);
        return string.Join("/", parts);
    }

    static Book Epub(string file)
    {
        Book b = new Book();
        using (ZipArchive zip = ZipFile.OpenRead(file)) {
            Dictionary<string, ZipArchiveEntry> has = new Dictionary<string, ZipArchiveEntry>(StringComparer.OrdinalIgnoreCase);
            foreach (ZipArchiveEntry e in zip.Entries) has[e.FullName.Replace('\\', '/')] = e;
            if (has.ContainsKey("META-INF/encryption.xml") && has.ContainsKey("META-INF/rights.xml"))
                throw new Problem("it is copy protected by the shop, so it can't be converted");
            string opf = null;
            if (has.ContainsKey("META-INF/container.xml"))
                opf = Attribute(Regex.Match(Decode(Tool.ReadAll(has["META-INF/container.xml"])), @"<(?:\w+:)?rootfile\b[^>]*>").Value, "full-path");
            if (string.IsNullOrEmpty(opf) || !has.ContainsKey(opf)) opf = has.Keys.FirstOrDefault(k => k.EndsWith(".opf", StringComparison.OrdinalIgnoreCase));
            if (opf == null) throw new Problem("it is not a complete EPUB file");
            string x = Decode(Tool.ReadAll(has[opf]));
            b.Title = Inside(x, "title");
            b.Author = Inside(x, "creator");
            Dictionary<string, string> items = new Dictionary<string, string>(), props = new Dictionary<string, string>();
            foreach (Match m in Regex.Matches(x, @"<(?:\w+:)?item\b[^>]*>", RegexOptions.Singleline)) {
                string id = Attribute(m.Value, "id");
                items[id] = Join(opf, Attribute(m.Value, "href"));
                props[id] = Attribute(m.Value, "properties");
            }
            string cover = props.Where(p => p.Value.Contains("cover-image")).Select(p => p.Key).FirstOrDefault();
            if (cover == null)
                foreach (Match m in Regex.Matches(x, @"<(?:\w+:)?meta\b[^>]*>"))
                    if (Attribute(m.Value, "name") == "cover") cover = Attribute(m.Value, "content");
            if (cover != null && items.ContainsKey(cover) && has.ContainsKey(items[cover]) && Tool.IsPicture(items[cover]))
                b.Cover = Tool.ReadAll(has[items[cover]]);

            // Titles from the book's own list of contents
            Dictionary<string, string> names = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            string nav = props.Where(p => p.Value.Split(' ').Contains("nav")).Select(p => p.Key).FirstOrDefault();
            string ncx = items.Values.FirstOrDefault(v => v.EndsWith(".ncx", StringComparison.OrdinalIgnoreCase));
            if (nav != null && has.ContainsKey(items[nav])) {
                string t = Decode(Tool.ReadAll(has[items[nav]]));
                Match toc = Regex.Match(t, @"<nav\b[^>]*type\s*=\s*[""'][^""']*\btoc\b.*?</nav>", RegexOptions.Singleline);
                foreach (Match m in Regex.Matches(toc.Success ? toc.Value : t, @"<a\b[^>]*>(.*?)</a>", RegexOptions.Singleline))
                    Name(names, Join(items[nav], Attribute(m.Value.Substring(0, m.Value.IndexOf('>') + 1), "href")), m.Groups[1].Value);
            } else if (ncx != null && has.ContainsKey(ncx)) {
                foreach (Match m in Regex.Matches(Decode(Tool.ReadAll(has[ncx])), @"<text>(.*?)</text>.*?<content\b[^>]*>", RegexOptions.Singleline)) {
                    string c = m.Value.Substring(m.Value.LastIndexOf('<'));
                    Name(names, Join(ncx, Attribute(c, "src")), m.Groups[1].Value);
                }
            }
            foreach (Match m in Regex.Matches(x, @"<(?:\w+:)?itemref\b[^>]*>")) {
                string id = Attribute(m.Value, "idref");
                if (!items.ContainsKey(id) || !has.ContainsKey(items[id]) || id == nav || Tool.IsPicture(items[id])) continue;
                int from = b.Text.Count;
                Html(b, Decode(Tool.ReadAll(has[items[id]])), items[id], has);
                if (b.Text.Count == from) continue;
                b.Text[from].NewPage = true;
                string name;
                if (names.TryGetValue(items[id], out name)) b.Chapters.Add(new KeyValuePair<string, int>(name, b.Text[from].Place));
            }
        }
        return b;
    }

    static void Name(Dictionary<string, string> names, string file, string html)
    {
        string t = WebUtility.HtmlDecode(Regex.Replace(Regex.Replace(html, "<[^>]*>", ""), @"\s+", " ")).Trim();
        if (t != "" && !names.ContainsKey(file)) names[file] = t;
    }

    static readonly HashSet<string> blocks = new HashSet<string> { "p", "div", "section", "article", "h1", "h2", "h3", "h4", "h5", "h6", "li", "ul", "ol",
        "blockquote", "br", "hr", "tr", "table", "header", "footer", "figure", "figcaption", "dt", "dd", "dl", "pre", "body", "center", "hgroup", "aside" };

    static void Html(Book b, string t, string file, Dictionary<string, ZipArchiveEntry> has)
    {
        Match body = Regex.Match(t, @"<body\b[^>]*>(.*)</body>", RegexOptions.Singleline | RegexOptions.IgnoreCase);
        if (body.Success) t = body.Groups[1].Value;
        t = Regex.Replace(t, @"<!--.*?-->|<(script|style|svg:style)\b.*?</\1>|<rt\b.*?</rt>|<rp\b.*?</rp>", "", RegexOptions.Singleline | RegexOptions.IgnoreCase);
        Paragraph p = new Paragraph();
        p.Place = b.Length;
        int bold = 0, italic = 0, head = 0, quote = 0;
        bool space = false, gap = false;
        for (int i = 0; i < t.Length; ) {
            if (t[i] == '<') {
                int j = t.IndexOf('>', i);
                if (j < 0) break;
                string tag = t.Substring(i, j - i + 1);
                i = j + 1;
                Match m = Regex.Match(tag, @"^</?\s*(?:\w+:)?(\w+)");
                if (!m.Success) continue;
                string n = m.Groups[1].Value.ToLowerInvariant();
                bool end = tag[1] == '/', single = tag.EndsWith("/>");
                int d = end ? -1 : single ? 0 : 1;
                if (blocks.Contains(n)) {
                    if (p.Pieces.Count > 0) { p.Gap = gap; gap = false; b.Add(p); }
                    if (n == "hr") gap = true;
                    if (n.Length == 2 && n[0] == 'h' && char.IsDigit(n[1])) head = end || single ? 0 : n[1] - '0';
                    if (n == "blockquote") quote = Math.Max(0, quote + d);
                    p = new Paragraph();
                    p.Head = head; p.Middle = head > 0 || n == "center" && !end; p.Quote = quote > 0;
                    p.Flat = n == "br";
                    p.Place = b.Length;
                    space = false;
                } else if (n == "b" || n == "strong") bold = Math.Max(0, bold + d);
                else if (n == "i" || n == "em" || n == "cite") italic = Math.Max(0, italic + d);
                else if ((n == "img" || n == "image") && !end) {
                    string src = Attribute(tag, n == "img" ? "src" : "href");
                    string at = src == "" ? "" : Join(file, src);
                    if (at != "" && has.ContainsKey(at) && Tool.IsPicture(at)) {
                        if (p.Pieces.Count > 0) b.Add(p);
                        Paragraph q = new Paragraph();
                        q.Picture = Tool.ReadAll(has[at]);
                        q.Place = b.Length++;
                        b.Add(q);
                        p = new Paragraph();
                        p.Head = head; p.Middle = head > 0; p.Quote = quote > 0;
                        p.Place = b.Length;
                    }
                }
            } else {
                int j = t.IndexOf('<', i);
                if (j < 0) j = t.Length;
                string s = WebUtility.HtmlDecode(t.Substring(i, j - i)).Replace("\u00AD", "").Replace("\u200B", "").Replace("\u2060", "").Replace("\uFEFF", "");
                s = Regex.Replace(s, @"[\s\u00A0\u200A\u202F]+", " ");
                i = j;
                if (s == "") continue;
                FontStyle style = (bold > 0 || p.Head > 0 ? FontStyle.Bold : 0) | (italic > 0 ? FontStyle.Italic : 0);
                Append(b, p, s, style, space);
                space = s.EndsWith(" ");
            }
        }
        if (p.Pieces.Count > 0) { p.Gap = gap; b.Add(p); }
    }
}

// ---- Making a book file ------------------------------------------------------------

static class BookMaker
{
    const int W = 240, H = 296, SIDE = 9, TOP = 8;
    static readonly int[] sizes = { 15, 18, 22 };

    class Pages
    {
        public List<byte[]> Packed = new List<byte[]>();
        public List<int> Places = new List<int>();
    }

    public static void Make(Book b, string file, uint id)
    {
        Pages[] all = new Pages[3];
        Parallel.For(0, 3, Program.Speed, i => { all[i] = Layout(b, sizes[i]); });
        string temp = file + ".part";
        using (Fonts f = new Fonts())
        using (Blocks o = new Blocks(temp)) {
            byte[] head = new byte[512];
            o.Add(head);
            Encoding.ASCII.GetBytes("NKBK", 0, 4, head, 0);
            Tool.Put16(head, 4, 1);
            Tool.Put16(head, 6, b.Text.Count(p => p.Right) * 2 > b.Text.Count(p => p.Pieces.Count > 0) ? 1 : 0);
            Tool.Put32(head, 8, id);
            Tool.Put32(head, 12, (uint)b.Length);
            Tool.Put32(head, 16, o.Add(Cover(b)));
            Tool.Put32(head, 20, o.Add(Text2.Label(f, b.Title, b.Author, 160, 48, 14, 2)));
            Tool.Put32(head, 28, (uint)b.Chapters.Count);
            Tool.Put32(head, 24, o.Count);
            foreach (KeyValuePair<string, int> c in b.Chapters) o.Add(Text2.Entry(f, (uint)c.Value, 0, "", c.Key));
            for (int i = 0; i < 3; i++) {
                int n = all[i].Packed.Count;
                byte[] table = new byte[(n + 63) / 64 * 512];
                uint at = o.Add(table);
                for (int k = 0; k < n; k++) {
                    Tool.Put32(table, 8 * k, o.Add(all[i].Packed[k]));
                    Tool.Put32(table, 8 * k + 4, (uint)all[i].Places[k]);
                }
                o.Rewrite(at, table);
                Tool.Put32(head, 32 + 8 * i, (uint)n);
                Tool.Put32(head, 36 + 8 * i, at);
            }
            o.Rewrite(0, head);
        }
        Tool.Finish(temp, file);
        Console.WriteLine("  {0} pages (medium text), {1} chapters, {2:0.0} MB", all[1].Packed.Count, b.Chapters.Count, new FileInfo(file).Length / 1048576.0);
    }

    static byte[] Cover(Book b)
    {
        if (b.Cover != null)
            try { return MangaMaker.Thumb(Raster.Load(b.Cover)); } catch (Exception) { }
        Graphics g;
        using (Fonts f = new Fonts())
        using (Bitmap s = Text2.Sheet(48, 64, out g))
        using (g) {
            g.Clear(Color.FromArgb(70, 70, 70));
            g.FillRectangle(Brushes.White, 6, 10, 36, 1);
            g.FillRectangle(Brushes.White, 6, 53, 36, 1);
            string t = b.Title.Trim().Substring(0, 1).ToUpperInvariant();
            Script k = Letters.Of(t[0]);
            float w = f.Width(t, k, 30, FontStyle.Bold);
            g.DrawString(t, f.Get(k, 30, FontStyle.Bold), Brushes.White, (48 - w) / 2, 14, f.Format);
            return MangaMaker.Thumb(Raster.From(s));
        }
    }

    static Pages Layout(Book b, int size)
    {
        Pages r = new Pages();
        Packer packer = new Packer();
        int step = size + size * 2 / 5, bottom = H - 6;
        Graphics g;
        using (Fonts f = new Fonts())
        using (Bitmap sheet = Text2.Sheet(W, H, out g))
        using (g) {
            bool used = false;
            int y = TOP, place = 0;
            Action turn = delegate {
                if (!used) return;
                r.Packed.Add(packer.Pack(Text2.Pack(sheet)));
                r.Places.Add(place);
                g.Clear(Color.White);
                used = false;
                y = TOP;
            };
            bool afterHead = true;
            foreach (Paragraph p in b.Text) {
                if (p.NewPage) turn();
                if (p.Picture != null) {
                    Raster pic;
                    try { pic = Raster.Load(p.Picture).Grey(); } catch (Exception) { continue; }
                    if (pic.W < 24 || pic.H < 24) continue;
                    double z = Math.Min((double)(W - 8) / pic.W, (double)(H - 8) / pic.H);
                    z = Math.Min(z, 2.0);
                    int w = Math.Max(1, (int)(pic.W * z)), h = Math.Max(1, (int)(pic.H * z));
                    if (y + h + 4 > H) turn();
                    if (!used) { place = p.Place; used = true; if (h > H - 40) y = (H - h) / 2; }
                    pic = pic.Size(w, h);
                    pic.Stretch();
                    Dither4(pic);
                    using (Bitmap one = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
                        BitmapData d = one.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
                        byte[] line = new byte[w * 4];
                        for (int j = 0; j < h; j++) {
                            for (int i = 0; i < w; i++) { line[4 * i] = line[4 * i + 1] = line[4 * i + 2] = pic.D[j * w + i]; line[4 * i + 3] = 255; }
                            Marshal.Copy(line, 0, new IntPtr(d.Scan0.ToInt64() + (long)j * d.Stride), line.Length);
                        }
                        one.UnlockBits(d);
                        g.DrawImage(one, new Rectangle((W - w) / 2, y, w, h), 0, 0, w, h, GraphicsUnit.Pixel);
                    }
                    y += h + 6;
                    afterHead = true;
                    continue;
                }
                int s = p.Head == 0 ? size : p.Head <= 2 ? size + 4 : size + 1, st = p.Head == 0 ? step : s + s / 3;
                int side = p.Quote ? 10 : 0, wide = W - 2 * SIDE - side;
                bool blank = p.Gap || p.Head > 0;
                int indent = p.Head > 0 || p.Middle || p.Flat || afterHead || blank ? 0 : size;
                if (blank && used) y += step / 2 + 2;
                // each size needs its own copy: lines store widths in the pieces
                List<Piece> copy = p.Pieces.Select(q => new Piece { Text = q.Text, Kind = q.Kind, Dir = q.Dir, Style = q.Style, Place = q.Place, Space = q.Space, Break = q.Break }).ToList();
                List<List<Piece>> lines = Text2.Lines(f, copy, s, wide, indent);
                if (p.Head > 0 && used && y + st * lines.Count + 2 * step > bottom) turn();
                for (int i = 0; i < lines.Count; i++) {
                    if (y + st > bottom) turn();
                    if (!used) { used = true; place = lines[i].Min(q => q.Place); }
                    Text2.DrawLine(g, f, lines[i], s, SIDE + (p.Right ? 0 : side), y + s, wide, p.Right, p.Middle, i == 0 ? indent : 0);
                    y += st;
                }
                afterHead = p.Head > 0;
                if (p.Head > 0) y += step / 2;
            }
            turn();
        }
        r.Places[0] = 0;
        return r;
    }

    static void Dither4(Raster p)
    {
        int[] now = new int[p.W + 2], next = new int[p.W + 2];
        int[] shade = { 0, 100, 180, 255 };             // values that Text2.Pack puts into different steps
        for (int y = 0; y < p.H; y++) {
            for (int x = 0; x < p.W; x++) {
                int v = p.D[y * p.W + x] + now[x + 1] / 16, k = Math.Max(0, Math.Min(3, (v * 3 + 128) / 255)), e = v - k * 85;
                p.D[y * p.W + x] = (byte)shade[k];
                now[x + 2] += e * 7; next[x] += e * 3; next[x + 1] += e * 5; next[x + 2] += e;
            }
            int[] t = now; now = next; next = t;
            Array.Clear(next, 0, next.Length);
        }
    }
}

// ---- Making manga files ---------------------------------------------------------------

class Chapter
{
    public string Title, Key;
    public int Count;
    public Func<IEnumerable<byte[]>> Pictures;
}

class Series
{
    public string Title;
    public List<Chapter> Chapters = new List<Chapter>();
}

static class MangaReader
{
    static string Clean(string n) { return Regex.Replace(n.Replace('_', ' '), @"\s+", " ").Trim(); }

    static Chapter Files(string title, string key, List<string> files)
    {
        files.Sort(Tool.Natural);
        Chapter c = new Chapter();
        c.Title = title; c.Count = files.Count; c.Key = key;
        c.Pictures = () => files.Select(f => File.ReadAllBytes(f));
        return c;
    }

    // A folder: pictures in it are one chapter, folders and CBZ files in it are chapters
    public static Series Folder(string dir)
    {
        Series s = new Series();
        s.Title = Clean(Path.GetFileName(dir.TrimEnd('\\', '/')));
        Collect(dir, "", s);
        return s;
    }

    static void Collect(string dir, string before, Series s)
    {
        List<string> pictures = Directory.GetFiles(dir).Where(Tool.IsPicture).ToList();
        if (pictures.Count > 0)
            s.Chapters.Add(Files(before == "" ? "All pages" : before, pictures.Count + ":" + pictures.Sum(p => new FileInfo(p).Length), pictures));
        List<string> more = Directory.GetDirectories(dir).Concat(Directory.GetFiles(dir).Where(IsComic)).ToList();
        more.Sort((a, b) => Tool.Natural(Path.GetFileName(a), Path.GetFileName(b)));
        foreach (string m in more) {
            string name = Clean(File.Exists(m) ? Path.GetFileNameWithoutExtension(m) : Path.GetFileName(m));
            if (before != "") name = before + " " + name;
            if (File.Exists(m)) {
                try { Archive(m, name, s); }
                catch (Exception e) { Console.WriteLine("  SKIPPED {0}: {1}", Path.GetFileName(m), Program.Reason(e)); }
            } else Collect(m, name, s);
        }
    }

    public static bool IsComic(string f)
    {
        string e = Path.GetExtension(f).ToLowerInvariant();
        return e == ".cbz" || e == ".zip" || e == ".cbr" || e == ".rar" || e == ".cb7" || e == ".7z";
    }

    public static Series Single(string file)
    {
        Series s = new Series();
        s.Title = Clean(Path.GetFileNameWithoutExtension(file));
        Archive(file, "", s);
        return s;
    }

    static void Archive(string file, string name, Series s)
    {
        byte[] start = new byte[2];
        using (FileStream f = File.OpenRead(file)) f.Read(start, 0, 2);
        if (start[0] != 'P' || start[1] != 'K') { Other(file, name, s); return; }
        using (ZipArchive z = ZipFile.OpenRead(file)) {
            // folders inside the file are chapters of their own
            foreach (IGrouping<string, string> g in z.Entries.Select(e => e.FullName).Where(Tool.IsPicture)
                     .GroupBy(n => n.Contains("/") ? n.Substring(0, n.LastIndexOf('/')) : "").OrderBy(g => g.Key, Comparer<string>.Create(Tool.Natural))) {
                List<string> pages = g.ToList();
                pages.Sort(Tool.Natural);
                Chapter c = new Chapter();
                c.Title = g.Key;
                c.Count = pages.Count;
                c.Key = new FileInfo(file).Length + ":" + pages.Count;
                c.Pictures = () => FromZip(file, pages);
                s.Chapters.Add(c);
                c.Title = Clean(c.Title.Substring(c.Title.LastIndexOf('/') + 1));
                if (c.Title == "" || g.Count() == z.Entries.Count(e => Tool.IsPicture(e.FullName))) c.Title = name == "" ? "All pages" : name;
                else if (name != "") c.Title = name + " " + c.Title;
            }
        }
    }

    static IEnumerable<byte[]> FromZip(string file, List<string> pages)
    {
        using (ZipArchive z = ZipFile.OpenRead(file)) {
            Dictionary<string, ZipArchiveEntry> has = new Dictionary<string, ZipArchiveEntry>();
            foreach (ZipArchiveEntry e in z.Entries) has[e.FullName] = e;
            foreach (string p in pages) yield return Tool.ReadAll(has[p]);
        }
    }

    // CBR and CB7: the tar program that comes with Windows 10 and 11 can often open them
    static void Other(string file, string name, Series s)
    {
        string dir = Path.Combine(Program.Temp, Path.GetRandomFileName());
        Directory.CreateDirectory(dir);
        bool good = false;
        try {
            ProcessStartInfo i = new ProcessStartInfo("tar", "-xf \"" + file + "\" -C \"" + dir + "\"");
            i.UseShellExecute = false; i.CreateNoWindow = true; i.RedirectStandardError = true;
            using (Process p = Process.Start(i)) { p.StandardError.ReadToEnd(); p.WaitForExit(); good = p.ExitCode == 0; }
        } catch (System.ComponentModel.Win32Exception) { }
        if (!good) throw new Problem("this PC can't open it. Save it as CBZ, or unpack it to a folder, and try again");
        int before = s.Chapters.Count;
        Collect(dir, name, s);
        if (s.Chapters.Count == before) throw new Problem("no pictures in it");
    }
}

static class MangaMaker
{
    public static byte[] Thumb(Raster r)
    {
        r = r.Grey();
        int w = r.W, h = r.H;
        if (w * 4 > h * 3) w = h * 3 / 4; else h = w * 4 / 3;
        r = r.Cut((r.W - w) / 2, 0, Math.Max(1, w), Math.Max(1, h)).Size(48, 64);
        byte[] o = new byte[48 * 64 / 2];
        for (int i = 0; i < r.D.Length; i++) o[i / 2] |= (byte)(((r.D[i] * 15 + 127) / 255) << (i % 2 == 0 ? 4 : 0));
        return o;
    }

    class Level { public int W, H; public byte[] Tiles; }
    class Page { public Level[] Levels = new Level[3]; public int[] Palette; }

    // Two pages in one picture become two pages, the right one first. Long strips are cut in pages.
    static IEnumerable<Raster> Parts(Raster r)
    {
        if (r.W > r.H * 11 / 10) {
            int half = r.W / 2;
            yield return r.Cut(half, 0, r.W - half, r.H);
            yield return r.Cut(0, 0, half, r.H);
        } else if (r.H > r.W * 9 / 4) {
            int step = r.W * 4 / 3, n = Math.Max(1, (r.H + step / 3) / step);
            for (int i = 0; i < n; i++) {
                int a = (int)((long)r.H * i / n), b = (int)((long)r.H * (i + 1) / n);
                yield return r.Cut(0, a, r.W, b - a);
            }
        } else yield return r;
    }

    static Page Build(Raster r)
    {
        Page p = new Page();
        r = r.Trim();
        bool colour = r.Colourful();
        if (!colour) { r = r.Grey(); r.Stretch(); }
        double fit = Math.Min(240.0 / r.W, 320.0 / r.H);
        p.Levels[0] = new Level { W = Math.Max(1, (int)Math.Round(r.W * fit)), H = Math.Max(1, (int)Math.Round(r.H * fit)) };
        // Near is at most 2x2 screens and very near 3x3, each with a small overlap
        double shape = (double)r.W / r.H;
        p.Levels[1] = new Level { W = Math.Max(1, (int)Math.Min(460, 620 * shape)) };
        p.Levels[2] = new Level { W = Math.Max(1, (int)Math.Min(690, 930 * shape)) };
        if (r.W < p.Levels[2].W * 7 / 8) p.Levels[2].W = 0;     // the picture has no more detail than that
        byte[][] shades = null;
        for (int i = 0; i < 3; i++) {
            Level l = p.Levels[i];
            if (l.W == 0) continue;
            if (i > 0) l.H = Math.Max(1, (int)Math.Round((double)r.H * l.W / r.W));
            Raster s = r.Size(l.W, l.H);
            if (s == r) s = r.Cut(0, 0, r.W, r.H);
            if (l.W < r.W) s.Sharpen(i == 0 ? 0.6f : 0.35f);
            if (shades == null) {
                shades = colour ? Colours.Pick(s) : Enumerable.Range(0, 16).Select(v => new[] { (byte)(v * 17) }).ToArray();
                p.Palette = shades.Select(c => colour ? (c[2] >> 3) << 11 | (c[1] >> 2) << 5 | c[0] >> 3
                                                      : (c[0] >> 3) << 11 | (c[0] >> 2) << 5 | c[0] >> 3).ToArray();
            }
            l.Tiles = Cut(l, Colours.Dither(s, shades));
        }
        return p;
    }

    static byte[] Cut(Level l, byte[] dots)
    {
        int across = (l.W + 63) / 64, down = (l.H + 15) / 16;
        byte[] o = new byte[across * down * 512];
        for (int y = 0; y < l.H; y++)
            for (int x = 0; x < l.W; x++)
                o[((y >> 4) * across + (x >> 6)) * 512 + (y & 15) * 32 + ((x & 63) >> 1)] |= (byte)(dots[y * l.W + x] << ((x & 1) == 0 ? 4 : 0));
        return o;
    }

    static void MakeChapter(Chapter c, string file, ref byte[] cover, out int pages)
    {
        string temp = file + ".part";
        List<byte[]> index = new List<byte[]>();
        int bad = 0, max = Math.Max(2, Math.Min(6, Environment.ProcessorCount)), room = 0;
        // Pages come first in memory order, but their number is only known at the end
        string body = file + ".pages";
        using (Blocks o = new Blocks(body)) {
            List<byte[]> some = new List<byte[]>();
            Action<byte[]> note = null;
            byte[] first = cover;
            Action work = delegate {
                Page[][] done = new Page[some.Count][];
                Raster[] covers = new Raster[1];
                Parallel.For(0, some.Count, Program.Speed, i => {
                    try {
                        Raster r = Raster.Load(some[i]);
                        if (i == 0 && first == null) covers[0] = r;
                        done[i] = Parts(r).Select(Build).ToArray();
                    } catch (Exception) { done[i] = null; }
                });
                if (first == null && covers[0] != null) first = Thumb(covers[0]);
                foreach (Page[] group in done) {
                    if (group == null) { bad++; continue; }
                    foreach (Page p in group) {
                        byte[] e = new byte[64];
                        for (int i = 0; i < 3; i++) {
                            if (p.Levels[i].W == 0) continue;
                            Tool.Put16(e, 8 * i, p.Levels[i].W);
                            Tool.Put16(e, 8 * i + 2, p.Levels[i].H);
                            Tool.Put32(e, 8 * i + 4, o.Add(p.Levels[i].Tiles));
                        }
                        for (int i = 0; i < 16; i++) Tool.Put16(e, 24 + 2 * i, p.Palette[i]);
                        index.Add(e);
                    }
                }
                some.Clear();
                room++;
                Console.Write("\r  {0}: {1} pages   ", c.Title, index.Count);
            };
            note = d => { some.Add(d); if (some.Count == max) work(); };
            foreach (byte[] d in c.Pictures()) note(d);
            if (some.Count > 0) work();
            cover = first;
        }
        Console.WriteLine();
        if (bad > 0) Console.WriteLine("  {0} pictures could not be opened and are left out", bad);
        pages = index.Count;
        if (pages == 0) { File.Delete(body); throw new Problem("none of its pictures could be opened"); }
        using (Blocks o = new Blocks(temp)) {
            byte[] head = new byte[512];
            Encoding.ASCII.GetBytes("NKMG", 0, 4, head, 0);
            Tool.Put16(head, 4, 1);
            Tool.Put32(head, 8, (uint)pages);
            o.Add(head);
            byte[] table = new byte[(pages + 7) / 8 * 512];
            uint start = 1 + (uint)(table.Length / 512);
            for (int i = 0; i < pages; i++) {
                for (int k = 0; k < 3; k++)
                    if (index[i][8 * k] != 0 || index[i][8 * k + 1] != 0)
                        Tool.Put32(index[i], 8 * k + 4, BitConverter.ToUInt32(index[i], 8 * k + 4) + start);
                Buffer.BlockCopy(index[i], 0, table, 64 * i, 64);
            }
            o.Add(table);
            o.AddFile(body);
        }
        File.Delete(body);
        Tool.Finish(temp, file);
    }

    // Makes the series file and a file for every chapter that is new
    public static void Make(Series s, string folder, bool strip)
    {
        if (s.Chapters.Count == 0) throw new Problem("no pictures in it");
        uint id = Tool.Hash((strip ? "manhwa/" : "manga/") + s.Title);
        string name = Tool.ShortName(s.Title, id), dir = Path.Combine(folder, name), note = Path.Combine(dir, "MADE.TXT");
        string ending = strip ? ".NKW" : ".NKM";
        Directory.CreateDirectory(dir);
        // MADE.TXT keeps what each chapter was made from: number, pages, key. Chapter files are never renumbered,
        // because the phone finds them by their order in the folder.
        List<string[]> made = File.Exists(note) ? File.ReadAllLines(note).Select(l => l.Split('\t')).Where(l => l.Length == 3).ToList() : new List<string[]>();
        byte[] cover = null;
        string coverFile = Path.Combine(dir, "COVER.BIN");
        if (File.Exists(coverFile)) cover = File.ReadAllBytes(coverFile);
        List<byte[]> entries = new List<byte[]>();
        using (Fonts f = new Fonts()) {
            foreach (Chapter c in s.Chapters) {
                string key = c.Title.Replace('\t', ' ') + "|" + c.Key;
                string[] had = made.FirstOrDefault(m => m[2] == key && File.Exists(Path.Combine(dir, "C" + m[0].PadLeft(7, '0') + ending)));
                int number, pages;
                if (had != null) {
                    number = int.Parse(had[0]);
                    pages = int.Parse(had[1]);
                    Console.WriteLine("  {0}: already done", c.Title);
                } else {
                    number = made.Count == 0 ? 0 : made.Max(m => int.Parse(m[0])) + 1;
                    string to = Path.Combine(dir, "C" + number.ToString("0000000") + ending);
                    try { if (strip) StripMaker.Make(c, to, ref cover, out pages); else MakeChapter(c, to, ref cover, out pages); }
                    catch (Problem e) { Console.WriteLine("  SKIPPED {0}: {1}", c.Title, e.Message); continue; }
                    if (!File.Exists(coverFile) && cover != null) File.WriteAllBytes(coverFile, cover);
                    made.Add(new[] { number.ToString(), pages.ToString(), key });
                    File.WriteAllLines(note, made.Select(m => string.Join("\t", m)));
                }
                entries.Add(Text2.Entry(f, (uint)pages, (uint)number, "C" + number.ToString("0000000"), c.Title));
            }
            if (entries.Count == 0) throw new Problem("none of its chapters could be made");
            string file = Path.Combine(folder, name + ".NKS");
            using (Blocks o = new Blocks(file + ".part")) {
                byte[] head = new byte[512];
                o.Add(head);
                Encoding.ASCII.GetBytes("NKMS", 0, 4, head, 0);
                Tool.Put16(head, 4, 1);
                Tool.Put16(head, 6, strip ? 0 : 1);
                Tool.Put32(head, 8, id);
                Tool.Put32(head, 12, (uint)entries.Count);
                Tool.Put32(head, 16, o.Add(cover ?? new byte[1536]));
                Tool.Put32(head, 20, o.Add(Text2.Label(f, s.Title, entries.Count == 1 ? "" : entries.Count + " chapters", 160, 48, 14, 2)));
                Tool.Put32(head, 24, o.Count);
                Tool.Put32(head, 28, (uint)entries.Count);
                foreach (byte[] e in entries) o.Add(e);
                o.Rewrite(0, head);
            }
            Tool.Finish(file + ".part", file);
        }
    }
}

// ---- Making manhwa files: a part is one long picture ------------------------------------

static class StripMaker
{
    const int BAND = 64;            // rows that share 256 colours

    class Level
    {
        public int W, H, Rows;                      // Rows: waiting in Data
        public byte[] Data = new byte[0];
        public string File;
        public Blocks Out;
    }

    public static void Make(Chapter c, string file, ref byte[] cover, out int pages)
    {
        Level[] levels = { new Level { W = 240, File = file + ".a" }, new Level { W = 360, File = file + ".b" } };
        int bad = 0, count = 0;
        foreach (Level l in levels) l.Out = new Blocks(l.File);
        try {
            foreach (byte[] d in c.Pictures()) {
                Raster r;
                try { r = Shorten(Raster.Load(d)); } catch (Exception) { bad++; continue; }
                if (cover == null) cover = MangaMaker.Thumb(r);
                Parallel.ForEach(levels, Program.Speed, l => {
                    Raster s = r.Size(l.W, Math.Max(1, (int)Math.Round((double)r.H * l.W / r.W)));
                    if (s == r) s = r.Cut(0, 0, r.W, r.H);
                    if (l.W < r.W) s.Sharpen(l.W == 240 ? 0.5f : 0.35f);
                    byte[] all = new byte[l.Data.Length + s.D.Length];
                    Buffer.BlockCopy(l.Data, 0, all, 0, l.Data.Length);
                    Buffer.BlockCopy(s.D, 0, all, l.Data.Length, s.D.Length);
                    l.Data = all;
                    l.Rows += s.H;
                    l.H += s.H;
                    Flush(l, false);
                });
                Console.Write("\r  {0}: {1} pictures   ", c.Title, ++count);
            }
            Console.WriteLine();
            if (bad > 0) Console.WriteLine("  {0} pictures could not be opened and are left out", bad);
            if (count == 0) throw new Problem("none of its pictures could be opened");
            foreach (Level l in levels) Flush(l, true);
        } finally {
            foreach (Level l in levels) l.Out.Dispose();
            if (count == 0) foreach (Level l in levels) File.Delete(l.File);
        }
        string temp = file + ".part";
        using (Blocks o = new Blocks(temp)) {
            byte[] head = new byte[512];
            Encoding.ASCII.GetBytes("NKWT", 0, 4, head, 0);
            Tool.Put16(head, 4, 1);
            uint at = 1;
            for (int i = 0; i < 2; i++) {
                Tool.Put32(head, 8 + 12 * i, (uint)levels[i].W);
                Tool.Put32(head, 12 + 12 * i, (uint)levels[i].H);
                Tool.Put32(head, 16 + 12 * i, at);
                at += levels[i].Out.Count;
            }
            o.Add(head);
            foreach (Level l in levels) { o.AddFile(l.File); File.Delete(l.File); }
        }
        Tool.Finish(temp, file);
        pages = (levels[0].H + 319) / 320;
        Console.WriteLine("  {0} screens long, {1:0.0} MB", pages, new FileInfo(file).Length / 1048576.0);
    }

    // Long empty parts become shorter: less scrolling
    static Raster Shorten(Raster r)
    {
        int most = r.W * 2 / 5, n = r.W * 3, run = 0, to = 0;
        Raster s = new Raster(r.W, r.H, 3);
        for (int y = 0; y < r.H; y++) {
            int row = y * n, before = Math.Max(0, y - 1) * n;
            bool flat = true;
            for (int i = 0; i < n && flat; i++) flat = Math.Abs(r.D[row + i] - r.D[before + i % 3]) <= 8;
            run = flat ? run + 1 : 0;
            if (run <= most) Buffer.BlockCopy(r.D, row, s.D, to++ * n, n);
        }
        return to == r.H ? r : s.Cut(0, 0, r.W, to);
    }

    static void Flush(Level l, bool end)
    {
        int n = l.W * 3, from = 0;
        while (l.Rows >= BAND || end && l.Rows > 0) {
            byte[] band = new byte[n * BAND];
            int rows = Math.Min(BAND, l.Rows);
            Buffer.BlockCopy(l.Data, from, band, 0, rows * n);
            for (int y = rows; y < BAND; y++) Buffer.BlockCopy(band, (rows - 1) * n, band, y * n, n);
            l.Out.Add(Colours.Band(band, l.W, BAND));
            from += rows * n;
            l.Rows -= rows;
        }
        byte[] rest = new byte[l.Rows * n];
        Buffer.BlockCopy(l.Data, from, rest, 0, rest.Length);
        l.Data = rest;
    }
}

static class Colours
{
    // 16 colours for a picture: splits the box with the widest range in two, again and again
    public static byte[][] Pick(Raster r)
    {
        List<int[]> dots = new List<int[]>();
        int step = Math.Max(1, r.W * r.H / 12000);
        for (int i = 0; i < r.W * r.H; i += step) dots.Add(new int[] { r.D[3 * i], r.D[3 * i + 1], r.D[3 * i + 2] });
        List<List<int[]>> boxes = new List<List<int[]>> { dots };
        while (boxes.Count < 16) {
            int best = -1, axis = 0;
            double most = 0;
            for (int b = 0; b < boxes.Count; b++)
                for (int a = 0; a < 3; a++) {
                    if (boxes[b].Count < 2) continue;
                    double range = (boxes[b].Max(d => d[a]) - boxes[b].Min(d => d[a])) * Math.Pow(boxes[b].Count, 0.35);
                    if (range > most) { most = range; best = b; axis = a; }
                }
            if (best < 0) break;
            List<int[]> box = boxes[best].OrderBy(d => d[axis]).ToList();
            double mean = box.Average(d => d[axis]);
            int cut = box.FindIndex(d => d[axis] > mean);
            if (cut <= 0) cut = box.Count / 2;
            boxes[best] = box.GetRange(0, cut);
            boxes.Add(box.GetRange(cut, box.Count - cut));
        }
        List<byte[]> p = boxes.Select(b => new[] { (byte)b.Average(d => d[0]), (byte)b.Average(d => d[1]), (byte)b.Average(d => d[2]) }).ToList();
        while (p.Count < 16) p.Add(p[0]);
        return p.ToArray();
    }

    class Box { public int[] Keys; public int Axis, Range, Count; }

    static int Part(int key, int axis) { return axis == 0 ? key & 31 : axis == 1 ? key >> 5 & 31 : key >> 10; }

    static Box NewBox(int[] keys, int[] count)
    {
        Box b = new Box { Keys = keys };
        for (int a = 0; a < 3; a++) {
            int lo = 31, hi = 0;
            foreach (int k in keys) { int v = Part(k, a); if (v < lo) lo = v; if (v > hi) hi = v; }
            if (hi - lo > b.Range) { b.Range = hi - lo; b.Axis = a; }
        }
        foreach (int k in keys) b.Count += count[k];
        return b;
    }

    // One block with 256 colours (5-6-5), then a byte for each dot
    public static byte[] Band(byte[] d, int w, int h)
    {
        int dots = w * h;
        int[] count = new int[32768], b = new int[32768], g = new int[32768], r = new int[32768];
        for (int i = 0; i < dots; i++) {
            int k = d[3 * i] >> 3 | (d[3 * i + 1] >> 3) << 5 | (d[3 * i + 2] >> 3) << 10;
            count[k]++; b[k] += d[3 * i]; g[k] += d[3 * i + 1]; r[k] += d[3 * i + 2];
        }
        List<Box> boxes = new List<Box> { NewBox(Enumerable.Range(0, 32768).Where(k => count[k] > 0).ToArray(), count) };
        while (boxes.Count < 256) {
            int best = -1;
            double most = 0;
            for (int i = 0; i < boxes.Count; i++) {
                double v = boxes[i].Range * Math.Sqrt(boxes[i].Count);
                if (boxes[i].Range > 0 && v > most) { most = v; best = i; }
            }
            if (best < 0) break;
            Box x = boxes[best];
            int[] at = x.Keys.Select(k => Part(k, x.Axis)).ToArray();
            Array.Sort(at, x.Keys);
            // in the middle by number of dots, but never inside one value
            int sum = 0, cut = 0;
            while (cut < at.Length && sum * 2 < x.Count) sum += count[x.Keys[cut++]];
            while (cut < at.Length && cut > 0 && at[cut] == at[cut - 1]) cut++;
            if (cut >= at.Length) { cut = at.Length - 1; while (cut > 0 && at[cut] == at[cut - 1]) cut--; }
            boxes[best] = NewBox(x.Keys.Take(cut).ToArray(), count);
            boxes.Add(NewBox(x.Keys.Skip(cut).ToArray(), count));
        }
        byte[] o = new byte[512 + (dots + 511) / 512 * 512];
        int[] pb = new int[256], pg = new int[256], pr = new int[256];
        for (int i = 0; i < boxes.Count; i++) {
            long sb = 0, sg = 0, sr = 0;
            foreach (int k in boxes[i].Keys) { sb += b[k]; sg += g[k]; sr += r[k]; }
            int n = boxes[i].Count, cb = (int)(sb / n), cg = (int)(sg / n), cr = (int)(sr / n);
            cb = Math.Min(31, (cb * 31 + 127) / 255); cg = Math.Min(63, (cg * 63 + 127) / 255); cr = Math.Min(31, (cr * 31 + 127) / 255);
            Tool.Put16(o, 2 * i, cr << 11 | cg << 5 | cb);
            pb[i] = cb * 255 / 31; pg[i] = cg * 255 / 63; pr[i] = cr * 255 / 31;
        }
        short[] near = new short[32768];
        int[] now = new int[(w + 2) * 3], next = new int[(w + 2) * 3], q = new int[3];
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int i = y * w + x;
                // a little less error goes on, so flat colours stay quiet
                for (int c = 0; c < 3; c++) q[c] = Math.Max(0, Math.Min(255, d[3 * i + c] + now[(x + 1) * 3 + c] / 20));
                int k = q[0] >> 3 | (q[1] >> 3) << 5 | (q[2] >> 3) << 10, best = near[k] - 1;
                if (best < 0) {
                    int far = int.MaxValue, vb = (q[0] >> 3) * 255 / 31, vg = (q[1] >> 3) * 255 / 31, vr = (q[2] >> 3) * 255 / 31;
                    for (int p = 0; p < boxes.Count; p++) {
                        int eb = vb - pb[p], eg = vg - pg[p], er = vr - pr[p], e = 2 * eb * eb + 4 * eg * eg + 3 * er * er;
                        if (e < far) { far = e; best = p; }
                    }
                    near[k] = (short)(best + 1);
                }
                o[512 + i] = (byte)best;
                for (int c = 0; c < 3; c++) {
                    int e = q[c] - (c == 0 ? pb[best] : c == 1 ? pg[best] : pr[best]);
                    now[(x + 2) * 3 + c] += e * 7; next[x * 3 + c] += e * 3; next[(x + 1) * 3 + c] += e * 5; next[(x + 2) * 3 + c] += e;
                }
            }
            int[] t = now; now = next; next = t;
            Array.Clear(next, 0, next.Length);
        }
        return o;
    }

    public static byte[] Dither(Raster r, byte[][] shades)
    {
        int n = r.N, w = r.W;
        byte[] o = new byte[w * r.H];
        int[] now = new int[(w + 2) * n], next = new int[(w + 2) * n], v = new int[3];
        for (int y = 0; y < r.H; y++) {
            for (int x = 0; x < w; x++) {
                int best = 0;
                for (int c = 0; c < n; c++) v[c] = Math.Max(0, Math.Min(255, r.D[(y * w + x) * n + c] + now[(x + 1) * n + c] / 16));
                if (n == 1) best = (v[0] + 8) / 17;
                else {
                    int near = int.MaxValue;
                    for (int k = 0; k < 16; k++) {
                        int a = v[0] - shades[k][0], b = v[1] - shades[k][1], d = v[2] - shades[k][2], far = 2 * a * a + 4 * b * b + 3 * d * d;
                        if (far < near) { near = far; best = k; }
                    }
                }
                o[y * w + x] = (byte)best;
                for (int c = 0; c < n; c++) {
                    int e = v[c] - shades[best][c];
                    now[(x + 2) * n + c] += e * 7; next[x * n + c] += e * 3; next[(x + 1) * n + c] += e * 5; next[(x + 2) * n + c] += e;
                }
            }
            int[] t = now; now = next; next = t;
            Array.Clear(next, 0, next.Length);
        }
        return o;
    }
}

// ---- The program -------------------------------------------------------------------------

public static class Program
{
    public static string Temp;
    // The text drawing of other systems than Windows breaks when it is used twice at the same time
    public static readonly ParallelOptions Speed = new ParallelOptions {
        MaxDegreeOfParallelism = Environment.OSVersion.Platform == PlatformID.Win32NT ? Math.Max(2, Environment.ProcessorCount) : 1 };

    public static string Reason(Exception e)
    {
        while (e.InnerException != null) e = e.InnerException;
        if (e is InvalidDataException) return "the file is damaged or not complete";
        return e.Message;
    }

    // home: the folder with "Put books here" and "Put manga here". more: files dropped on the program.
    // card: root of the memory card, "" = look for it, "-" = none
    public static int Run(string home, string[] more, string card)
    {
        string books = Path.Combine(home, "Put books here"), manga = Path.Combine(home, "Put manga here"), manhwa = Path.Combine(home, "Put manhwa here");
        string apps = Path.Combine(Path.Combine(home, "For the card"), "APPS");
        string outBooks = Path.Combine(apps, "BOOKS"), outManga = Path.Combine(apps, "MANGA"), outManhwa = Path.Combine(apps, "MANHWA");
        foreach (string d in new[] { books, manga, manhwa, outBooks, outManga, outManhwa }) Directory.CreateDirectory(d);
        Temp = Path.Combine(Path.GetTempPath(), "phone-reader-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(Temp);
        int good = 0, bad = 0;
        try {
            List<string> bookFiles = Directory.GetFiles(books, "*", SearchOption.AllDirectories).ToList(), comics = new List<string>(), strips = new List<string>();
            Find(manga, comics);
            Find(manhwa, strips);
            foreach (string f in more ?? new string[0]) {
                if (Directory.Exists(f) || MangaReader.IsComic(f)) comics.Add(f);
                else bookFiles.Add(f);
            }
            bookFiles.Sort(Tool.Natural);
            comics.Sort(Tool.Natural);
            foreach (string f in bookFiles) {
                string e = Path.GetExtension(f).ToLowerInvariant(), n = Path.GetFileName(f);
                if (e != ".epub" && e != ".txt") {
                    if (e == ".pdf" || e == ".mobi" || e == ".azw3" || e == ".azw" || e == ".docx" || e == ".fb2") {
                        Console.WriteLine("SKIPPED {0}: please save it as EPUB first (the free program Calibre can do that)", n);
                        bad++;
                    }
                    continue;
                }
                try {
                    uint id = Tool.Hash("book/" + n + "/" + new FileInfo(f).Length);
                    string to = Path.Combine(outBooks, Tool.ShortName(Path.GetFileNameWithoutExtension(f), id) + ".NKB");
                    Console.WriteLine("Book: {0}", n);
                    if (File.Exists(to)) Console.WriteLine("  already done");
                    else BookMaker.Make(BookReader.Read(f), to, id);
                    good++;
                } catch (Exception x) { bad++; Console.WriteLine("  SKIPPED: {0}", Reason(x)); }
            }
            foreach (string f in comics.Concat(strips)) {
                bool strip = strips.Contains(f);
                Console.WriteLine("{0}: {1}", strip ? "Manhwa" : "Manga", Path.GetFileName(f));
                try {
                    MangaMaker.Make(Directory.Exists(f) ? MangaReader.Folder(f) : MangaReader.Single(f), strip ? outManhwa : outManga, strip);
                    good++;
                } catch (Exception x) { bad++; Console.WriteLine("  SKIPPED: {0}", Reason(x)); }
            }
        } finally {
            try { Directory.Delete(Temp, true); } catch (IOException) { }
        }
        Console.WriteLine();
        if (good + bad == 0) {
            Console.WriteLine("Nothing to do yet.");
            Console.WriteLine("Put .epub or .txt files in \"Put books here\", and a folder or .cbz file per comic in \"Put manga here\" or \"Put manhwa here\".");
            return 0;
        }
        Console.WriteLine("{0} ready, {1} skipped.", good, bad);
        if (good > 0) ToCard(Path.Combine(home, "For the card"), card);
        return bad > 0 ? 1 : 0;
    }

    static void Find(string folder, List<string> to)
    {
        to.AddRange(Directory.GetFiles(folder).Where(MangaReader.IsComic));
        to.AddRange(Directory.GetDirectories(folder));
        to.Sort(Tool.Natural);
        if (Directory.GetFiles(folder).Any(Tool.IsPicture))
            Console.WriteLine("Pictures lie loose in \"{0}\". Please put them in a folder with the name of the comic.", Path.GetFileName(folder));
    }

    static void ToCard(string from, string card)
    {
        if (card == "") {
            card = null;
            foreach (DriveInfo d in DriveInfo.GetDrives())
                try {
                    if (d.DriveType == DriveType.Removable && d.IsReady && Directory.Exists(Path.Combine(d.RootDirectory.FullName, "APPS"))) card = d.RootDirectory.FullName;
                } catch (IOException) { }
        }
        if (card == null || card == "-") {
            Console.WriteLine("The memory card is not connected. Connect the phone as mass storage and start this again,");
            Console.WriteLine("or copy the folder APPS from \"For the card\" to the card yourself.");
            return;
        }
        Console.WriteLine("Copying to the card in {0} ... (new files only)", card);
        // Files are copied in the order of their names: the phone relies on it for chapters.
        foreach (string f in Directory.GetFiles(from, "*", SearchOption.AllDirectories).OrderBy(x => x, StringComparer.Ordinal)) {
            string e = Path.GetExtension(f).ToUpperInvariant();
            if (e != ".NKB" && e != ".NKS" && e != ".NKM" && e != ".NKW") continue;
            string to = Path.Combine(card, f.Substring(from.Length).TrimStart('\\', '/'));
            FileInfo a = new FileInfo(f), b = new FileInfo(to);
            if (b.Exists && b.Length == a.Length && b.LastWriteTimeUtc >= a.LastWriteTimeUtc.AddSeconds(-3)) continue;
            Directory.CreateDirectory(Path.GetDirectoryName(to));
            Console.WriteLine("  {0} ({1:0.0} MB)", Path.GetFileName(f), a.Length / 1048576.0);
            try {
                long free = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(to))).AvailableFreeSpace;
                if (free < a.Length + (1 << 20)) { Console.WriteLine("THE CARD IS FULL. This file and the ones after it are not on the card."); return; }
                string temp = Path.ChangeExtension(to, ".TMP");
                File.Copy(f, temp, true);
                Tool.Finish(temp, to);
            } catch (IOException x) { Console.WriteLine("COPYING STOPPED: {0}", x.Message); return; }
        }
        Console.WriteLine("The card is up to date. Remove it safely in Windows before you unplug the phone.");
    }

    public static int Main(string[] a)
    {
        return Run(a[0], a.Skip(2).ToArray(), a[1]);
    }
}
}
