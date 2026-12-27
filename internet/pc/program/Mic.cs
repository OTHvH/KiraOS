// The Nokia's microphone: what its recorder makes (IMA ADPCM as in a .wav file, pieces of 256 bytes with
// 505 numbers, 16000 a second) becomes plain sound again.
using System;

namespace PhoneBrowser
{
    public class Mic
    {
        readonly byte[] piece = new byte[256]; int n;
        public int Pieces, Loudest;
        public void Begin() { n = 0; }          // the phone begins to record again
        public void Reset() { n = Pieces = Loudest = 0; }

        // Gives 16-bit numbers, low byte first, or null when no piece is complete yet.
        public byte[] Take(byte[] b, int from, int count)
        {
            byte[] o = new byte[2 * 505 * ((n + count) / 256)]; int k = 0;
            for (int i = 0; i < count; i++)
            {
                piece[n++] = b[from + i]; if (n < 256) continue;
                n = 0; Pieces++;
                int v = (short)(piece[0] | piece[1] << 8), s = Math.Min(88, (int)piece[2]);
                o[k++] = (byte)v; o[k++] = (byte)(v >> 8);
                for (int j = 8; j < 512; j++)
                {
                    int c = piece[j / 2] >> 4 * (j & 1) & 15, d = Sound.Steps[s] * (2 * (c & 7) + 1) >> 3;
                    v = Math.Max(-32768, Math.Min(32767, v + (c > 7 ? -d : d))); s = Math.Max(0, Math.Min(88, s + Sound.Turn[c & 7]));
                    if (Math.Abs(v) > Loudest) Loudest = Math.Abs(v);
                    o[k++] = (byte)v; o[k++] = (byte)(v >> 8);
                }
            }
            return k > 0 ? o : null;
        }
    }
}
