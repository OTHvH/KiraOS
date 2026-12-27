// The Bluetooth link to WEB on the phone. Nothing here depends on the browser.
// To move the program to another system, only BluetoothOpener has to be replaced.
using System;
using System.Collections.Generic;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Threading;

namespace PhoneBrowser
{
    public interface IOpener
    {
        string Name { get; }
        Socket Open();                  // throws when the phone can't be reached
    }

    public class TcpOpener : IOpener    // for tests with a pretend phone
    {
        readonly int port;
        public TcpOpener(int port) { this.port = port; }
        public string Name { get { return "pretend phone"; } }
        public Socket Open()
        {
            Socket s = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
            s.Connect(IPAddress.Loopback, port);
            return s;
        }
    }

    // Waits for the phone, which calls by itself.
    public interface IWaiter
    {
        Socket Next(int ms);            // null when nobody called in that time
        string News();                  // something for the log, or null
        void Close();
    }

    public class TcpWaiter : IWaiter    // for tests with a pretend phone
    {
        readonly TcpListener l;
        public TcpWaiter(int port) { l = new TcpListener(IPAddress.Loopback, port); l.Start(); }
        public Socket Next(int ms) { return l.Server.Poll(ms * 1000, SelectMode.SelectRead) ? l.AcceptSocket() : null; }
        public string News() { return null; }
        public void Close() { l.Stop(); }
    }

    public class BluetoothWaiter : IWaiter
    {
        // The phone tries these numbers one after the other; we take the first that is free here.
        static readonly int[] Numbers = { 23, 26, 29 };
        Socket socket; string news, seen = ""; int looked;

        [DllImport("bthprops.cpl")] static extern bool BluetoothIsConnectable(IntPtr radio);
        [DllImport("bthprops.cpl")] static extern bool BluetoothEnableIncomingConnections(IntPtr radio, bool on);

        void Open()
        {
            Exception last = null;
            bool can = BluetoothIsConnectable(IntPtr.Zero);
            if (!can) { BluetoothEnableIncomingConnections(IntPtr.Zero, true); can = BluetoothIsConnectable(IntPtr.Zero); }
            foreach (int n in Numbers)
            {
                Socket s = null;
                try
                {
                    s = new Socket((AddressFamily)32, SocketType.Stream, (ProtocolType)3);
                    s.Bind(new BluetoothOpener.EndPointBt(0, Guid.Empty, n)); s.Listen(2);
                    socket = s; news = "waiting on number " + n + ", can be called: " + can; return;
                }
                catch (Exception e) { last = e; if (s != null) s.Close(); }
            }
            throw last;
        }

        public Socket Next(int ms)
        {
            if (socket == null) Open();
            try { return socket.Poll(ms * 1000, SelectMode.SelectRead) ? socket.Accept() : null; }
            catch { Close(); throw; }
        }

        // What Windows itself knows about the phone, when that changes
        public string News()
        {
            if (news != null) { string t = news; news = null; return t; }
            if (Environment.TickCount - looked < 3000) return null;
            looked = Environment.TickCount; string now = "";
            foreach (Device d in BluetoothOpener.Paired()) if (BluetoothOpener.IsNokia(d)) now += " paired" + (d.Connected ? " and linked" : ", no link");
            if (now == "") now = " not paired";
            if (now == seen) return null;
            seen = now; return "Nokia:" + now;
        }
        public void Close() { if (socket != null) { try { socket.Close(); } catch { } socket = null; } }
    }

    public class Device { public string Name; public ulong Address; public bool Connected; }

    public class BluetoothOpener : IOpener
    {
        public string Name { get { return "the Nokia"; } }
        public static bool IsNokia(Device d) { return d.Name != null && d.Name.IndexOf("Nokia", StringComparison.OrdinalIgnoreCase) >= 0; }

        public class EndPointBt : EndPoint
        {
            readonly ulong address; readonly Guid service; readonly int number;
            public EndPointBt(ulong a, Guid g, int n) { address = a; service = g; number = n; }
            public override EndPoint Create(SocketAddress s) { return new EndPointBt(0, Guid.Empty, 0); }
            public override AddressFamily AddressFamily { get { return (AddressFamily)32; } }
            public override SocketAddress Serialize()
            {
                SocketAddress s = new SocketAddress((AddressFamily)32, 30);
                for (int i = 0; i < 8; i++) s[2 + i] = (byte)(address >> 8 * i);
                byte[] g = service.ToByteArray();
                for (int i = 0; i < 16; i++) s[10 + i] = g[i];
                for (int i = 0; i < 4; i++) s[26 + i] = (byte)(number >> 8 * i);
                return s;
            }
        }

        // The other way: we call the phone, on its channel for files. First by the name of that
        // service; Windows sometimes refuses that at once, then by its number.
        public Socket Open()
        {
            List<Device> n = Paired().FindAll(IsNokia);
            if (n.Count == 0) throw new Exception("no Nokia among the paired devices");
            Exception last = null;
            foreach (Device d in n)
            {
                try { return Call(new EndPointBt(d.Address, new Guid("00001105-0000-1000-8000-00805F9B34FB"), 0)); }
                catch (Exception e) { last = e; }
                SocketException q = last as SocketException;
                if (q == null || q.ErrorCode != 10022) continue;
                try { return Call(new EndPointBt(d.Address, Guid.Empty, 5)); }
                catch (Exception e) { last = e; }
            }
            throw last;
        }
        static Socket Call(EndPoint to)
        {
            Socket s = new Socket((AddressFamily)32, SocketType.Stream, (ProtocolType)3);
            try
            {
                IAsyncResult r = s.BeginConnect(to, null, null);
                if (!r.AsyncWaitHandle.WaitOne(20000)) throw new Exception("the phone did not answer");
                s.EndConnect(r);
                return s;
            }
            catch { s.Close(); throw; }
        }

        [StructLayout(LayoutKind.Sequential)]
        struct Time { public ushort a, b, c, d, e, f, g, h; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct Info
        {
            public int Size; public ulong Address; public uint Class;
            public int Connected, Remembered, Authenticated; public Time Seen, Used;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 248)] public string Name;
        }
        [StructLayout(LayoutKind.Sequential)]
        struct Search
        {
            public int Size, Authenticated, Remembered, Unknown, Connected, Inquiry;
            public byte Timeout; public IntPtr Radio;
        }
        [DllImport("bthprops.cpl", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern IntPtr BluetoothFindFirstDevice(ref Search s, ref Info i);
        [DllImport("bthprops.cpl", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool BluetoothFindNextDevice(IntPtr h, ref Info i);
        [DllImport("bthprops.cpl")] static extern bool BluetoothFindDeviceClose(IntPtr h);

        public static List<Device> Paired()
        {
            List<Device> l = new List<Device>();
            Search s = new Search(); s.Size = Marshal.SizeOf(typeof(Search)); s.Authenticated = 1; s.Remembered = 1; s.Connected = 1;
            Info i = new Info(); i.Size = Marshal.SizeOf(typeof(Info));
            IntPtr h = BluetoothFindFirstDevice(ref s, ref i);
            if (h == IntPtr.Zero) return l;
            do
            {
                if (i.Authenticated != 0) { Device d = new Device(); d.Name = i.Name; d.Address = i.Address; d.Connected = i.Connected != 0; l.Add(d); }
            } while (BluetoothFindNextDevice(h, ref i));
            BluetoothFindDeviceClose(h);
            return l;
        }
    }

    public struct KeyEvent { public int Code; public bool Down; }

    public class PhoneLink
    {
        public const int Room = 8192, Piece = 900;
        readonly Socket socket;
        readonly object gate = new object(), writing = new object();
        readonly Queue<KeyEvent> keys = new Queue<KeyEvent>();
        readonly Action wake;
        uint taken, sent;
        int keyCount = -1, asked, lastAsk;
        volatile bool alive = true, hello;
        public ushort[] Look = new ushort[8];
        public volatile bool Old;                        // an app from before whole pictures
        public volatile bool Sound;                      // this app can play the sound of the page
        public volatile bool Whole;                      // it can use its whole screen for a picture
        public volatile bool HasMic, Mic;                // it can send the sound of its microphone; we want that now
        public volatile bool Films;                      // it can unpack photos and films, see Film.cs
        public volatile bool Quick;                      // in a call it plays with only a short delay
        public volatile int MicState;                    // 1 = it records, 2 = it can't, 3 = it plays instead, 4 = that, but with a long delay
        public Action<byte[], int, int> Heard;           // gets that sound, on another thread
        public volatile int Site, Blank;                 // which icon was opened; counts when the phone's picture began anew
        public long BytesOut;
        public string End = "";
        public volatile int Answered;                    // tick of the last answer

        public PhoneLink(Socket s, Action wake)
        {
            socket = s; this.wake = wake; Answered = Environment.TickCount;
            s.SendTimeout = 15000;
            Thread t = new Thread(Listen); t.IsBackground = true; t.Start();
        }
        public bool Alive { get { return alive; } }
        public bool Hello { get { return hello; } }
        public int Waiting { get { lock (gate) return (int)(sent - taken); } }

        public void Close(string why)
        {
            if (alive) { End = why; alive = false; }
            try { socket.Close(); } catch { }
            wake();
        }

        void Listen()
        {
            byte[] b = new byte[2048]; byte[] a = new byte[2100]; int n = 0;
            try
            {
                while (alive)
                {
                    int k = socket.Receive(b);
                    if (k == 0) { Close("closed by the phone"); return; }
                    for (int i = 0; i < k; i++)
                    {
                        a[n++] = b[i];
                        if (a[0] != 0xA5 && a[0] != 0xA6) { n = 0; continue; }
                        if (n < 32) continue;
                        if ((a[30] == 1 || (a[30] & 7) >= 2 && (a[30] & 7) <= 7) && (a[31] & 0xFE) == 0x5A)
                        {
                            int more = a[0] == 0xA5 ? 0 : n < 35 ? 3 : 3 + (a[33] | a[34] << 8);
                            if (more > 2000) { n = 0; continue; }
                            if (n < 32 + more || a[0] == 0xA6 && n < 35) continue;
                            Answer(a); n = 0;
                            if (more > 0) { MicState = a[32]; Action<byte[], int, int> f = Heard; if (f != null) f(a, 35, more - 3); }
                        }
                        else
                        {   // out of step: look for the next beginning
                            int j = 1; while (j < 32 && a[j] != 0xA5 && a[j] != 0xA6) j++;
                            Array.Copy(a, j, a, 0, 32 - j); n = 32 - j;
                        }
                    }
                }
            }
            catch (Exception e) { Close(e.Message); }
        }

        void Answer(byte[] a)
        {
            lock (gate)
            {
                uint t = BitConverter.ToUInt32(a, 1);
                if (sent - t <= Room) taken = t;
                int c = a[5];
                if (keyCount < 0) keyCount = c;
                int fresh = (c - keyCount) & 255;
                if (fresh > 8) fresh = 8;
                for (int i = fresh; i > 0; i--)
                {
                    byte v = a[6 + ((c - i) & 7)];
                    KeyEvent e = new KeyEvent(); e.Code = v & 0x7F; e.Down = v < 0x80; keys.Enqueue(e);
                }
                keyCount = c;
                for (int i = 0; i < 8; i++) Look[i] = BitConverter.ToUInt16(a, 14 + 2 * i);
                Old = a[30] == 1; Sound = (a[30] & 7) >= 3; HasMic = (a[30] & 7) >= 4; Whole = (a[30] & 7) >= 5; Quick = (a[30] & 7) >= 6; Films = (a[30] & 7) == 7; Site = (a[30] >> 3 & 3) | (a[31] & 1) << 2; Blank = a[30] >> 5;
                asked = 0; hello = true; Answered = Environment.TickCount;
            }
            wake();
        }

        public bool Key(out KeyEvent e)
        {
            lock (gate)
            {
                if (keys.Count > 0) { e = keys.Dequeue(); return true; }
                e = new KeyEvent(); return false;
            }
        }

        void Write(byte[] b)
        {
            try
            {
                int o = 0;
                lock (writing) while (o < b.Length) o += socket.Send(b, o, b.Length - o, SocketFlags.None);
                BytesOut += b.Length;
            }
            catch (Exception e) { Close(e.Message); }
        }

        // Asks for the state. Often while something is going on, seldom when all is quiet.
        public void Ask(int every)
        {
            int now = Environment.TickCount;
            lock (gate)
            {
                if (now - lastAsk < (asked != 0 ? 600 : every)) return;
                asked = 1; lastAsk = now;
            }
            Write(new byte[] { (byte)(Mic ? 3 : 2), 0, 0 });
            if (now - Answered > 12000) Close("no answer any more");
        }

        // Sends screen bytes, waiting for room when needed.
        public void Send(byte[] d, int n)
        {
            for (int o = 0; o < n && alive;)
            {
                int k = Math.Min(Piece, n - o);
                while (alive && Waiting + k > Room) { Ask(30); Thread.Sleep(4); }
                byte[] f = new byte[3 + k];
                f[0] = 1; f[1] = (byte)k; f[2] = (byte)(k >> 8); Array.Copy(d, o, f, 3, k);
                lock (gate) sent += (uint)k;
                Write(f); o += k;
            }
        }
    }
}
