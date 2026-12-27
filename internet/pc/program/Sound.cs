// The sound of a page, made small for the phone: IMA ADPCM, 16000 numbers a second, 4 bits each.
using System;
using System.Collections.Generic;

namespace PhoneBrowser
{
    public class Sound
    {
        public static readonly int[] Steps = {
            7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
            118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
            1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
            6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
        public static readonly int[] Turn = { -1, -1, -1, -1, 2, 4, 6, 8 };
        readonly Queue<byte[]> ready = new Queue<byte[]>();
        int value, step;
        public volatile int Last = Environment.TickCount - 60000;      // when the last piece came
        public volatile int Since;                      // when the sound began that goes on now
        public int Pieces, Late;

        // One piece for the phone: 'A', bytes that follow, the value and step to begin with, then two numbers in each byte.
        // Before = who else wants to have a look at it first; gives what is left to play. live = as in a call.
        public Func<byte[], bool, List<byte[]>> Before;
        public void Take(byte[] pcm, bool live)
        {
            Func<byte[], bool, List<byte[]>> f = Before; if (f == null) { Put(pcm); return; }
            List<byte[]> l = f(pcm, live); if (l != null) foreach (byte[] b in l) Put(b);
        }
        void Put(byte[] pcm)
        {
            int n = pcm.Length / 4; byte[] o = new byte[6 + n];
            lock (ready)
            {
                o[0] = (byte)'A'; o[1] = (byte)n; o[2] = (byte)(n >> 8); o[3] = (byte)value; o[4] = (byte)(value >> 8); o[5] = (byte)step;
                for (int i = 0; i < 2 * n; i++)
                {
                    int d = (short)(pcm[2 * i] | pcm[2 * i + 1] << 8) - value, sign = d < 0 ? 8 : 0, size = Steps[step];
                    int m = Math.Min(7, Math.Abs(d) * 4 / size), q = size * (2 * m + 1) >> 3;
                    value = Math.Max(-32768, Math.Min(32767, value + (sign != 0 ? -q : q)));
                    step = Math.Max(0, Math.Min(88, step + Turn[m]));
                    o[6 + i / 2] |= (byte)((m | sign) << 4 * (i & 1));
                }
                ready.Enqueue(o); if (!Playing) Since = Environment.TickCount; Last = Environment.TickCount; Pieces++;
                while (ready.Count > 12) { ready.Dequeue(); Late++; }   // the link is too slow: rather a gap than a long delay
            }
        }
        public byte[] Next() { lock (ready) return ready.Count > 0 ? ready.Dequeue() : null; }
        public void Clear() { lock (ready) ready.Clear(); }
        public bool Playing { get { return Environment.TickCount - Last < 1000; } }
    }
}
