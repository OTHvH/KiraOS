// Photos and films for the phone, packed as in a JPEG picture. The phone unpacks them with FILM.BIN from its card
// (source: film.c), and here the same sums are done, so we know every dot that the phone has afterwards.
using System;

namespace PhoneBrowser
{
    public static class Film
    {
        const int Wide = 240, Across = 15;
        static readonly byte[] Zigzag = {
            0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
            35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };
        static readonly byte[][] Fine = { new byte[] {
            16, 11, 12, 14, 12, 10, 16, 14, 13, 14, 18, 17, 16, 19, 24, 40, 26, 24, 22, 22, 24, 49, 35, 37, 29, 40, 58, 51, 61, 60, 57, 51,
            56, 55, 64, 72, 92, 78, 64, 68, 87, 69, 55, 56, 80, 109, 81, 87, 95, 98, 103, 104, 103, 62, 77, 113, 121, 112, 100, 120, 92, 101, 103, 99 }, new byte[] {
            17, 18, 18, 24, 21, 24, 47, 26, 26, 47, 99, 66, 56, 66, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
            99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99 } };
        // How many codes have 1, 2, .. 16 bits, then what they stand for
        static readonly byte[][] Tables = {
            new byte[] { 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
            new byte[] { 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
            new byte[] { 0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,81,97,7,34,113,20,50,129,145,161,8,35,66,177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,131,132,133,134,135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250 },
            new byte[] { 0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,119,0,1,2,3,17,4,5,33,49,6,18,65,81,7,97,113,19,34,50,129,8,20,66,145,161,177,193,9,35,51,82,240,21,98,114,209,10,22,36,52,225,37,241,23,24,25,26,38,39,40,41,42,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,130,131,132,133,134,135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,226,227,228,229,230,231,232,233,234,242,243,244,245,246,247,248,249,250 } };
        static readonly int[][] Code = new int[4][], Bits = new int[4][];
        static readonly double[] Cos = new double[64];
        static Film()
        {
            for (int t = 0; t < 4; t++)
            {
                Code[t] = new int[256]; Bits[t] = new int[256]; int c = 0, k = 16;
                for (int n = 1; n <= 16; n++, c <<= 1) for (int i = 0; i < Tables[t][n - 1]; i++, c++, k++) { Code[t][Tables[t][k]] = c; Bits[t][Tables[t][k]] = n; }
            }
            for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) Cos[u * 8 + x] = Math.Cos((2 * x + 1) * u * Math.PI / 16) * (u == 0 ? Math.Sqrt(0.125) : 0.5);
        }

        class Out
        {
            public byte[] B = new byte[16384]; public int N; ulong have; int n;
            public void Put(int v, int bits) { have = have << bits | (uint)(v & (1 << bits) - 1); n += bits; while (n >= 8) { n -= 8; if (N == B.Length) Array.Resize(ref B, 2 * N); B[N++] = (byte)(have >> n); } }
            public void End() { if (n > 0) Put(0x7F, 8 - n); }
        }
        static int F(double x) { return (int)(x * 2048 + .5); }
        static readonly int A1 = F(.541196100), A2 = F(1.847759065), A3 = F(.765366865), A4 = F(1.175875602), A5 = F(.298631336), A6 = F(2.053119869), A7 = F(3.072711026),
            A8 = F(1.501321110), A9 = F(.899976223), B1 = F(2.562915447), B2 = F(1.961570560), B3 = F(.390180644);
        static void Line(int[] p, int o, int s, int round, int shift)      // as line() in film.c
        {
            int z = (p[o + 2 * s] + p[o + 6 * s]) * A1, c = z - p[o + 6 * s] * A2, d = z + p[o + 2 * s] * A3, a = p[o] + p[o + 4 * s] << 11, b = p[o] - p[o + 4 * s] << 11;
            int t0 = a + d + round, t3 = a - d + round, t1 = b + c + round, t2 = b - c + round;
            a = p[o + 7 * s]; b = p[o + 5 * s]; c = p[o + 3 * s]; d = p[o + s];
            int e = a + d, f = b + c, g = a + c, h = b + d; z = (g + h) * A4;
            a *= A5; b *= A6; c *= A7; d *= A8; e = -e * A9; f = -f * B1; g = z - g * B2; h = z - h * B3;
            a += e + g; b += f + h; c += f + g; d += e + h;
            p[o] = t0 + d >> shift; p[o + 7 * s] = t0 - d >> shift; p[o + s] = t1 + c >> shift; p[o + 6 * s] = t1 - c >> shift;
            p[o + 2 * s] = t2 + b >> shift; p[o + 5 * s] = t2 - b >> shift; p[o + 3 * s] = t3 + a >> shift; p[o + 4 * s] = t3 - a >> shift;
        }
        static int Clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
        static int Size(int v) { if (v < 0) v = -v; int n = 0; while (v > 0) { v >>= 1; n++; } return n; }

        // Packs these tiles of 16 by 16 dots, all in the row of tiles 'row' and the next one. q = how good, 1 to 100. What the phone then has there goes into 'got'.
        public static byte[] Make(ushort[] want, int row, int rows, bool[] tiles, int q, ushort[] got)
        {
            Out o = new Out(); byte[] map = new byte[5]; map[0] = (byte)row; int scale = q < 50 ? 5000 / q : 200 - 2 * q; int[][] step = { new int[64], new int[64] };
            for (int i = 0; i < 2; i++) for (int j = 0; j < 64; j++) step[i][j] = Math.Max(1, Math.Min(255, (Fine[i][j] * scale + 50) / 100));
            int[] last = new int[3], p = new int[64]; double[][] s = new double[6][]; for (int i = 0; i < 6; i++) s[i] = new double[64]; double[] m = new double[64]; int[][] dots = new int[6][]; for (int i = 0; i < 6; i++) dots[i] = new int[64];
            for (int n0 = 0; n0 < 30 && row + n0 / Across < rows / 16; n0++)
            {
                int t = row * Across + n0; if (!tiles[t]) continue; map[1 + n0 / 8] |= (byte)(1 << n0 % 8); int at = t / Across * 16 * Wide + t % Across * 16;
                Array.Clear(s[4], 0, 64); Array.Clear(s[5], 0, 64);
                for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
                {
                    int c = want[at + y * Wide + x]; double r = (c >> 11) * 255.0 / 31, g = (c >> 5 & 63) * 255.0 / 63, b = (c & 31) * 255.0 / 31; int k = (y >> 1) * 8 + (x >> 1);
                    s[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)] = .299 * r + .587 * g + .114 * b - 128;
                    s[4][k] += (-.168736 * r - .331264 * g + .5 * b) / 4; s[5][k] += (.5 * r - .418688 * g - .081312 * b) / 4;
                }
                for (int i = 0; i < 6; i++)
                {
                    int which = i > 3 ? 1 : 0, one = i < 4 ? 0 : i - 3, zeros = 0; double[] a = s[i]; int[] st = step[which]; int dcT = which, acT = 2 + which;
                    for (int y = 0; y < 8; y++) for (int u = 0; u < 8; u++) { double v = 0; for (int x = 0; x < 8; x++) v += a[y * 8 + x] * Cos[u * 8 + x]; m[y * 8 + u] = v; }
                    for (int k = 0; k < 64; k++)
                    {
                        int z = Zigzag[k], u = z & 7, w = z >> 3; double v = 0; for (int y = 0; y < 8; y++) v += m[y * 8 + u] * Cos[w * 8 + y];
                        v /= st[k]; int n = k == 0 ? (int)Math.Round(v) : (int)(v + (v < 0 ? -.42 : .42)); n = Math.Max(-1023, Math.Min(1023, n)); p[z] = n;
                        if (k == 0) { int d = n - last[one], l = Size(d); last[one] = n; o.Put(Code[dcT][l], Bits[dcT][l]); if (l > 0) o.Put(d < 0 ? d + (1 << l) - 1 : d, l); }
                        else if (n == 0) zeros++;
                        else
                        {
                            for (; zeros > 15; zeros -= 16) o.Put(Code[acT][0xF0], Bits[acT][0xF0]);
                            int l = Size(n), c = zeros << 4 | l; o.Put(Code[acT][c], Bits[acT][c]); o.Put(n < 0 ? n + (1 << l) - 1 : n, l); zeros = 0;
                        }
                        p[z] = n * st[k];
                    }
                    if (zeros > 0) o.Put(Code[acT][0], Bits[acT][0]);
                    for (int j = 0; j < 8; j++) Line(p, j, 8, 1 << 8, 9);
                    for (int j = 0; j < 8; j++) Line(p, 8 * j, 1, 1 << 15, 16);
                    for (int j = 0; j < 64; j++) dots[i][j] = Clip(p[j] + 128);
                }
                for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
                {
                    int l = dots[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)], k = (y >> 1) * 8 + (x >> 1), u = dots[4][k] - 128, v = dots[5][k] - 128;
                    int r = Clip(l + (v * 359 + 128 >> 8)), g = Clip(l - (u * 88 + v * 183 + 128 >> 8)), b = Clip(l + (u * 454 + 128 >> 8));
                    got[at + y * Wide + x] = (ushort)(r * 249 + 1014 >> 11 << 11 | g * 253 + 505 >> 10 << 5 | b * 249 + 1014 >> 11);
                }
            }
            o.End(); byte[] all = new byte[9 + o.N]; all[0] = (byte)'J'; all[1] = (byte)q; all[2] = (byte)(5 + o.N); all[3] = (byte)(5 + o.N >> 8);
            Array.Copy(map, 0, all, 4, 5); Array.Copy(o.B, 0, all, 9, o.N); return all;
        }
    }
}
