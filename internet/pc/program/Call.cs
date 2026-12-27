// A call in WhatsApp. The Nokia can't record and play at the same time (its own software refuses), so this
// decides who is heard: the other person whenever they speak, else the Nokia's microphone is on.
// No windows, no link in here: it gets the sound of the call and the time, and gives what to do.
using System;
using System.Collections.Generic;

namespace PhoneBrowser
{
    public class Call
    {
        public const int Piece = 64;                    // ms in one piece of sound
        const int Before = 5, Rest = 800, Tail = 256;   // pieces kept from before we knew; silence that ends it; silence that still goes along
        readonly object gate = new object();
        readonly List<byte[]> kept = new List<byte[]>();
        double quiet; int voices, voiceAt, endAt, mineUntil, loudAt; bool on, listening, live;
        public int Turns;

        public void Begin(int now) { lock (gate) { kept.Clear(); quiet = 60; voices = 0; on = true; listening = live = false; Turns = 0; mineUntil = loudAt = voiceAt = now - 60000; } }
        public void End() { lock (gate) { on = false; kept.Clear(); } }
        public bool On { get { return on; } }
        public bool Live { get { return on && live; } }                 // it is a call, not only a voice message
        public bool Listening { get { return on && listening; } }

        static double Loud(byte[] b)
        {
            double s = 0; int n = b.Length / 2; if (n == 0) return 0;
            for (int i = 0; i < n; i++) { double v = (short)(b[2 * i] | b[2 * i + 1] << 8); s += v * v; }
            return Math.Sqrt(s / n);
        }

        // What the Nokia's microphone hears. While somebody speaks into it, a short noise from the other side does not interrupt.
        public void Mine(byte[] pcm, int now) { if (Loud(pcm) > 1200) lock (gate) loudAt = now; }

        // The Nokia's owner wants to speak now, whatever the other side does.
        public void Me(int now) { lock (gate) { if (!on) return; mineUntil = now + 6000; listening = false; voices = 0; kept.Clear(); } }

        // A piece of the call's sound: gives the pieces that the phone has to play now, or null.
        // late = how long the phone takes until a piece is heard.
        public List<byte[]> Take(byte[] pcm, int now, int late)
        {
            lock (gate)
            {
                live = true; double v = Loud(pcm); bool voice = v > Math.Max(220, quiet * 2.5);
                quiet = v < quiet ? Math.Max(20, v) : Math.Min(3000, quiet * 1.012);     // a noise that goes on is no voice after a while
                if (voice) voiceAt = now;
                if (listening)
                {
                    if (now - voiceAt > Tail) return null;
                    endAt = Math.Max(endAt, now + late) + Piece;
                    return new List<byte[]> { pcm };
                }
                kept.Add(pcm); if (kept.Count > Before) kept.RemoveAt(0);
                voices = voice ? voices + 2 : Math.Max(0, voices - 1);
                if (now - mineUntil < 0 || voices < (now - loudAt < 500 ? 14 : 6)) return null;
                listening = true; voices = 0; Turns++; List<byte[]> l = new List<byte[]>(kept); kept.Clear();
                endAt = now + late + l.Count * Piece; return l;
            }
        }

        // To be asked often: true once the other person has finished and everything was heard.
        public void Look(int now) { lock (gate) if (on && listening && now - voiceAt > Rest && now - endAt > 0) { listening = false; voices = 0; kept.Clear(); } }
    }
}
