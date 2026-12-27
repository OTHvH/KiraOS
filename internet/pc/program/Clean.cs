// Makes what the Nokia's microphone hears cleaner, while it comes in: less hiss, no rumble, softer
// knocks (fingers and keys on the case), less of the whistling edge of the case at 3.7 kHz.
// Tuned on two messages recorded with the real phone. The sound comes out about 0.1 s later.
using System;

namespace PhoneBrowser
{
    public class Clean
    {
        const int N = 512, H = 256, Bins = N / 2 + 1, B = 80, Ahead = 12, Behind = 12;   // B = 5 ms
        // filters
        double h1, h2, hy1, hy2, p1, p2, q1, q2; readonly double ha, hb1, hb2, b0, b1, b2, a1, a2;
        // knocks: pieces of 5 ms that wait until we know what follows
        readonly float[] block = new float[B]; int inBlock;
        readonly float[][] line = new float[Ahead + 1][]; readonly double[] level = new double[Ahead + 1 + Behind]; double gain = 1;
        // hiss
        readonly double[] window = new double[N], cos = new double[N / 2], sin = new double[N / 2];
        readonly double[] input = new double[N], tail = new double[N]; int filled = N - H;
        readonly double[] smooth = new double[Bins], low = new double[Bins], lowNext = new double[Bins], before = new double[Bins], noise = new double[Bins];
        int frames; const int Window = 90;                       // 1.4 s
        static readonly double Floor = Math.Pow(10, -15 / 20.0);

        public Clean()
        {
            double w = 2 * Math.PI * 110 / 16000, al = Math.Sin(w) / (2 * 0.7071), c = Math.Cos(w), a0 = 1 + al;
            ha = (1 + c) / 2 / a0; hb1 = -2 * c / a0; hb2 = (1 - al) / a0;
            w = 2 * Math.PI * 3700 / 16000; double A = Math.Pow(10, -5 / 40.0); al = Math.Sin(w) / (2 * 1.8); c = Math.Cos(w); a0 = 1 + al / A;
            b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = -2 * c / a0; a2 = (1 - al / A) / a0;
            for (int i = 0; i < N; i++) window[i] = Math.Sin(Math.PI * (i + 0.5) / N);
            for (int i = 0; i < N / 2; i++) { cos[i] = Math.Cos(2 * Math.PI * i / N); sin[i] = -Math.Sin(2 * Math.PI * i / N); }
            Reset();
        }
        public void Reset()
        {
            h1 = h2 = hy1 = hy2 = p1 = p2 = q1 = q2 = 0; inBlock = 0; gain = 1; filled = N - H; frames = 0;
            for (int i = 0; i <= Ahead; i++) line[i] = new float[B];
            for (int i = 0; i < level.Length; i++) level[i] = 1e-6;
            Array.Clear(input, 0, N); Array.Clear(tail, 0, N);
            // what this microphone's hiss is like, until it has been measured
            for (int k = 0; k < Bins; k++) { noise[k] = low[k] = smooth[k] = Usual(k) / 2.2; lowNext[k] = 1e9; before[k] = 0; }
        }

        static double Usual(int k) { return N * 0.5 * (k > 165 ? 1e-6 : 3e-6); }

        // 16-bit numbers, low byte first, in and out
        public byte[] Take(byte[] pcm)
        {
            byte[] o = new byte[(pcm.Length / 2 / H + 2) * H * 2]; int n = 0;
            for (int i = 0; i + 1 < pcm.Length; i += 2)
            {
                double x = (short)(pcm[i] | pcm[i + 1] << 8) / 32768.0;
                double y = ha * (x - 2 * h1 + h2) - hb1 * hy1 - hb2 * hy2; h2 = h1; h1 = x; hy2 = hy1; hy1 = y;
                double z = b0 * y + b1 * p1 + b2 * p2 - a1 * q1 - a2 * q2; p2 = p1; p1 = y; q2 = q1; q1 = z;
                block[inBlock++] = (float)z; if (inBlock < B) continue;
                inBlock = 0; float[] r = Knock();
                for (int j = 0; j < B; j++)
                {
                    input[filled++] = r[j]; if (filled < N) continue;
                    Hiss(); filled = N - H;
                    for (int k = 0; k < H; k++)
                    {
                        int v = (int)Math.Round(Math.Max(-1, Math.Min(1, tail[k])) * 32767); o[n++] = (byte)v; o[n++] = (byte)(v >> 8);
                    }
                    Array.Copy(tail, H, tail, 0, N - H); Array.Clear(tail, N - H, H); Array.Copy(input, H, input, 0, N - H);
                }
            }
            if (n == 0) return null;
            byte[] q = new byte[n]; Array.Copy(o, q, n); return q;
        }

        // A knock is loud and short, with quiet 20 to 60 ms before and after it. Speech lasts longer.
        float[] Knock()
        {
            double e = 0; foreach (float v in block) e += v * v;
            Array.Copy(line, 1, line, 0, Ahead); line[Ahead] = (float[])block.Clone();
            Array.Copy(level, 1, level, 0, level.Length - 1); level[level.Length - 1] = e / B;
            // level[Behind] belongs to line[0], which goes out now
            double here = Math.Max(level[Behind], Math.Max(level[Behind - 1], level[Behind + 1])), b = 0, a = 0;
            // the loudest just before and after, apart from the knock itself
            int s = Behind, t = Behind; double edge = Math.Max(here / 30, 1e-5);
            while (s > 0 && level[s - 1] > edge && Behind - s < 9) s--;
            while (t < level.Length - 1 && level[t + 1] > edge && t - Behind < 9) t++;
            for (int i = Math.Max(0, s - 4); i < s; i++) b = Math.Max(b, level[i]);
            for (int i = t + 1; i <= Math.Min(level.Length - 1, t + 4); i++) a = Math.Max(a, level[i]);
            bool alone = t - s < 9 && s > 0 && t < level.Length - 1;
            double limit = Math.Max(4e-5, 3 * Math.Max(a, b)), want = alone && here > limit ? Math.Sqrt(limit / here) : 1;
            float[] r = line[0]; double from = gain; gain = want;
            for (int i = 0; i < B; i++) r[i] *= (float)(from + (want - from) * (i + 1) / B);
            return r;
        }

        void Hiss()
        {
            double[] re = new double[N], im = new double[N];
            for (int i = 0; i < N; i++) re[i] = input[i] * window[i];
            Fourier(re, im); frames++; bool turn = frames % (Window / 2) == 0;
            double[] g = new double[Bins];
            for (int k = 0; k < Bins; k++)
            {
                double p = re[k] * re[k] + im[k] * im[k];
                smooth[k] = 0.8 * smooth[k] + 0.2 * p;
                low[k] = Math.Min(low[k], smooth[k]); lowNext[k] = Math.Min(lowNext[k], smooth[k]);
                if (turn) { low[k] = lowNext[k]; lowNext[k] = smooth[k]; }
                // the quietest of the last second is hiss; the average hiss is somewhat above that. Never more than
                // the hiss can be, so a long vowel or a noisy street is not taken for it.
                noise[k] = Math.Max(Usual(k) / 2, Math.Min(2.2 * low[k], N * 0.5 * 4e-5));
                double post = p / (noise[k] + 1e-12), prior = 0.94 * before[k] / (noise[k] + 1e-12) + 0.06 * Math.Max(post - 1, 0);
                g[k] = Math.Max(Floor, prior / (1 + prior)); before[k] = g[k] * g[k] * p;
            }
            for (int k = 0; k < Bins; k++)
            {
                double v = (g[Math.Max(0, k - 1)] + 2 * g[k] + g[Math.Min(Bins - 1, k + 1)]) / 4;
                re[k] *= v; im[k] *= v; if (k > 0 && k < N / 2) { re[N - k] = re[k]; im[N - k] = -im[k]; }
            }
            for (int i = 0; i < N; i++) im[i] = -im[i];
            Fourier(re, im);
            for (int i = 0; i < N; i++) tail[i] += re[i] / N * window[i];
        }

        void Fourier(double[] re, double[] im)
        {
            for (int i = 1, j = 0; i < N; i++)
            {
                int bit = N >> 1; for (; (j & bit) != 0; bit >>= 1) j ^= bit; j ^= bit;
                if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
            }
            for (int n = 2; n <= N; n <<= 1)
                for (int i = 0; i < N; i += n)
                    for (int k = 0, s = 0; k < n / 2; k++, s += N / n)
                    {
                        int a = i + k, b = a + n / 2; double x = re[b] * cos[s] - im[b] * sin[s], y = re[b] * sin[s] + im[b] * cos[s];
                        re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
                    }
        }
    }
}
