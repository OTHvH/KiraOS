// Bluetooth test: finds the phone, asks which services it offers, and tries its
// file transfer (OBEX FTP). Written for the C# 5 compiler that is part of Windows.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace PhoneBt
{
    public class BtEndPoint : EndPoint
    {
        public ulong Address; public Guid Service; public uint Channel;
        public BtEndPoint(ulong a, Guid s, uint c) { Address = a; Service = s; Channel = c; }
        public override AddressFamily AddressFamily { get { return (AddressFamily)32; } }
        // SOCKADDR_BTH: family 2, address 8, service 16, port 4 bytes, without gaps
        public override SocketAddress Serialize()
        {
            var s = new SocketAddress((AddressFamily)32, 30);
            byte[] a = BitConverter.GetBytes(Address), g = Service.ToByteArray(), p = BitConverter.GetBytes(Channel);
            for (int i = 0; i < 8; i++) s[2 + i] = a[i];
            for (int i = 0; i < 16; i++) s[10 + i] = g[i];
            for (int i = 0; i < 4; i++) s[26 + i] = p[i];
            return s;
        }
        public override EndPoint Create(SocketAddress s) { return new BtEndPoint(0, Guid.Empty, 0); }
    }

    public class Device { public ulong Address; public string Name; public bool Paired; }

    static class Win
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        public struct Info
        {
            public int Size; public ulong Address; public uint Class;
            public int Connected, Remembered, Authenticated;
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 32)] public byte[] Times;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 248)] public string Name;
        }
        [StructLayout(LayoutKind.Sequential)]
        public struct Search
        {
            public int Size, Authenticated, Remembered, Unknown, Connected, Inquiry; public byte Timeout; public IntPtr Radio;
        }
        [StructLayout(LayoutKind.Sequential)] public struct Radio { public int Size; }
        [DllImport("bthprops.cpl", SetLastError = true)] public static extern IntPtr BluetoothFindFirstRadio(ref Radio p, out IntPtr radio);
        [DllImport("bthprops.cpl")] public static extern bool BluetoothFindRadioClose(IntPtr h);
        [DllImport("bthprops.cpl", SetLastError = true, CharSet = CharSet.Unicode)] public static extern IntPtr BluetoothFindFirstDevice(ref Search s, ref Info i);
        [DllImport("bthprops.cpl", SetLastError = true, CharSet = CharSet.Unicode)] public static extern bool BluetoothFindNextDevice(IntPtr h, ref Info i);
        [DllImport("bthprops.cpl")] public static extern bool BluetoothFindDeviceClose(IntPtr h);
        [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
    }

    public class ObexError : Exception { public int Code; public ObexError(int c, string what) : base(what + ": the phone answered 0x" + c.ToString("X2")) { Code = c; } }

    // The file transfer language of Bluetooth phones, the PC's side.
    public class Obex
    {
        readonly Stream s; readonly Action abort; uint id; bool hasId; int max = 255;
        public int WaitSeconds = 30;
        public Obex(Stream stream, Action closeIt) { s = stream; abort = closeIt; }

        void Fill(byte[] b, int at, int n)
        {
            while (n > 0) { int k = s.Read(b, at, n); if (k <= 0) throw new IOException("The phone closed the link."); at += k; n -= k; }
        }
        // One request and its answer. A timer closes the link if the phone stays silent.
        byte[] Ask(int code, byte[] rest, out int answer)
        {
            int n = rest.Length + 3; var p = new byte[n];
            p[0] = (byte)code; p[1] = (byte)(n >> 8); p[2] = (byte)n; Buffer.BlockCopy(rest, 0, p, 3, rest.Length);
            using (new Timer(delegate { abort(); }, null, WaitSeconds * 1000, Timeout.Infinite))
            {
                s.Write(p, 0, n); s.Flush();
                var h = new byte[3]; Fill(h, 0, 3);
                int len = (h[1] << 8 | h[2]) - 3; if (len < 0) throw new IOException("The phone's answer makes no sense.");
                var b = new byte[len]; Fill(b, 0, len); answer = h[0]; return b;
            }
        }
        static byte[] Join(params byte[][] parts) { var m = new MemoryStream(); foreach (var p in parts) m.Write(p, 0, p.Length); return m.ToArray(); }
        static byte[] Header(int id, byte[] d) { int n = d.Length + 3; return Join(new byte[] { (byte)id, (byte)(n >> 8), (byte)n }, d); }
        static byte[] Number(int id, uint v) { return new byte[] { (byte)id, (byte)(v >> 24), (byte)(v >> 16), (byte)(v >> 8), (byte)v }; }
        static byte[] Name(string n) { return Header(0x01, n == "" ? new byte[0] : Encoding.BigEndianUnicode.GetBytes(n + "\0")); }
        byte[] Id() { return hasId ? Number(0xCB, id) : new byte[0]; }
        static void Parse(byte[] b, int at, Action<int, byte[]> f)
        {
            while (at < b.Length)
            {
                int h = b[at], n, k;
                if (h >> 6 < 2) { if (at + 3 > b.Length) return; n = b[at + 1] << 8 | b[at + 2]; k = 3; }
                else if (h >> 6 == 2) { n = 2; k = 1; } else { n = 5; k = 1; }
                if (n < k || at + n > b.Length) return;
                var d = new byte[n - k]; Buffer.BlockCopy(b, at + k, d, 0, n - k); f(h, d); at += n;
            }
        }
        public void Connect()
        {
            byte[] target = { 0xF9, 0xEC, 0x7B, 0xC4, 0x95, 0x3C, 0x11, 0xD2, 0x98, 0x4E, 0x52, 0x54, 0x00, 0xDC, 0x9E, 0x09 };
            int a; var r = Ask(0x80, Join(new byte[] { 0x10, 0x00, 0x20, 0x00 }, Header(0x46, target)), out a);
            if (a != 0xA0) throw new ObexError(a, "Opening the file transfer");
            if (r.Length >= 4) { max = r[2] << 8 | r[3]; if (max < 255) max = 255; if (max > 0x2000) max = 0x2000; }
            Parse(r, 4, delegate(int h, byte[] d) { if (h == 0xCB) { id = (uint)(d[0] << 24 | d[1] << 16 | d[2] << 8 | d[3]); hasId = true; } });
        }
        public int PacketSize { get { return max; } }
        byte[] Get(byte[] headers, string what)
        {
            var o = new MemoryStream(); int a; byte[] q = Join(Id(), headers);
            while (true)
            {
                var r = Ask(0x83, q, out a);
                if (a != 0x90 && a != 0xA0) throw new ObexError(a, what);
                Parse(r, 0, delegate(int h, byte[] d) { if (h == 0x48 || h == 0x49) o.Write(d, 0, d.Length); });
                if (a == 0xA0) return o.ToArray();
                if (o.Length > 4000000) throw new IOException("The phone keeps sending.");
                q = Id();
            }
        }
        public string List() { return Encoding.UTF8.GetString(Get(Join(Name(""), Header(0x42, Encoding.ASCII.GetBytes("x-obex/folder-listing\0"))), "Listing")); }
        public byte[] Read(string name) { return Get(Name(name), "Reading"); }
        public void Folder(string name) // "" = the first folder
        {
            int a; Ask(0x85, Join(new byte[] { 2, 0 }, Id(), Name(name)), out a);
            if (a != 0xA0) throw new ObexError(a, "Opening a folder");
        }
        public void Write(string name, byte[] data)
        {
            int a, at = 0; byte[] h = Join(Id(), Name(name), Number(0xC3, (uint)data.Length));
            while (true)
            {
                int n = Math.Min(data.Length - at, max - 3 - h.Length - 3); var part = new byte[n]; Buffer.BlockCopy(data, at, part, 0, n); at += n;
                bool last = at == data.Length;
                Ask(last ? 0x82 : 0x02, Join(h, Header(last ? 0x49 : 0x48, part)), out a);
                if (a != (last ? 0xA0 : 0x90)) throw new ObexError(a, "Writing");
                if (last) return;
                h = Id();
            }
        }
        public void Delete(string name) { int a; Ask(0x82, Join(Id(), Name(name)), out a); if (a != 0xA0) throw new ObexError(a, "Deleting"); }
        public void Bye() { int a; Ask(0x81, Id(), out a); }
    }

    public static class Program
    {
        const string Tmp = "BTTEST.TMP";
        static StreamWriter log; static bool pretend;
        static void Note(string t) { log.WriteLine(DateTime.Now.ToString("HH:mm:ss.fff ") + t); log.Flush(); }
        static void Say(string t, ConsoleColor c) { Console.ForegroundColor = c; Console.WriteLine(t); Console.ResetColor(); Note(t); }
        static void Say(string t) { Say(t, ConsoleColor.Gray); }
        static string Line() { return pretend ? "" : (Console.ReadLine() ?? "").Trim(); }

        static bool HasRadio()
        {
            var p = new Win.Radio(); p.Size = Marshal.SizeOf(typeof(Win.Radio)); IntPtr r, h = Win.BluetoothFindFirstRadio(ref p, out r);
            if (h == IntPtr.Zero) { Note("radio error " + Marshal.GetLastWin32Error()); return false; }
            Win.CloseHandle(r); Win.BluetoothFindRadioClose(h); return true;
        }
        static List<Device> Devices()
        {
            var l = new List<Device>(); var s = new Win.Search(); s.Size = Marshal.SizeOf(typeof(Win.Search));
            s.Authenticated = 1; s.Remembered = 1; s.Connected = 1;
            var i = new Win.Info(); i.Size = Marshal.SizeOf(typeof(Win.Info)); IntPtr h = Win.BluetoothFindFirstDevice(ref s, ref i);
            if (h == IntPtr.Zero) { Note("no devices, code " + Marshal.GetLastWin32Error()); return l; }
            do
            {
                // class of device, bits 8 to 12: 2 = phone
                if (i.Authenticated != 0) l.Add(new Device { Address = i.Address, Name = i.Name + ((i.Class >> 8 & 31) == 2 ? "   (a phone)" : ""), Paired = true });
                i = new Win.Info(); i.Size = Marshal.SizeOf(typeof(Win.Info));
            } while (Win.BluetoothFindNextDevice(h, ref i));
            Win.BluetoothFindDeviceClose(h); return l;
        }
        static Socket Open(EndPoint e, int seconds)
        {
            var k = pretend ? new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp)
                            : new Socket((AddressFamily)32, SocketType.Stream, (ProtocolType)3);
            bool late = false;
            using (new Timer(delegate { late = true; k.Close(); }, null, seconds * 1000, Timeout.Infinite))
            {
                try { k.Connect(e); return k; }
                catch (Exception x) { k.Close(); if (late) throw new IOException("no answer in " + seconds + " seconds"); throw x; }
            }
        }
        static Guid Id16(int n) { return new Guid(n, 0, 0x1000, 0x80, 0, 0, 0x80, 0x5F, 0x9B, 0x34, 0xFB); }
        static string Why(Exception x)
        {
            var s = x as SocketException; if (s == null) return x.Message;
            return "code " + s.ErrorCode + ", " + s.Message;
        }
        static List<string> Names(string xml, string kind)
        {
            var l = new List<string>();
            foreach (Match m in Regex.Matches(xml, "<" + kind + "\\b[^>]*?\\bname\\s*=\\s*\"([^\"]*)\"", RegexOptions.IgnoreCase)) l.Add(WebUtility.HtmlDecode(m.Groups[1].Value));
            return l;
        }
        // Goes to the folder that holds our APPS folder; at most three deep.
        static bool FindApps(Obex o, List<string> path, int deep)
        {
            o.Folder(""); foreach (var p in path) o.Folder(p);
            string x = o.List(); var f = Names(x, "folder");
            // names of pictures and other files are private: only their number goes into the log
            Note("folder /" + string.Join("/", path.ToArray()) + ": folders [" + string.Join(", ", f.ToArray()) + "], " + Names(x, "file").Count + " files");
            foreach (var n in f) if (n.ToUpperInvariant() == "APPS") { path.Add(n); o.Folder(n); return true; }
            if (deep == 3) return false;
            foreach (var n in f)
            {
                if (n == "." || n == "..") continue;
                var q = new List<string>(path); q.Add(n);
                try { if (FindApps(o, q, deep + 1)) { path.Clear(); path.AddRange(q); return true; } }
                catch (ObexError e) { Note(e.Message); }
            }
            return false;
        }
        static void Transfer(EndPoint e)
        {
            Say(""); Say("Opening the phone's file transfer.");
            Say("LOOK AT THE PHONE: if it asks something, choose Yes.", ConsoleColor.Yellow);
            using (var k = Open(e, 60))
            {
                k.NoDelaySafe(); var o = new Obex(new NetworkStream(k), delegate { k.Close(); });
                o.WaitSeconds = 60; o.Connect(); o.WaitSeconds = 30;
                Say("File transfer: OPEN", ConsoleColor.Green); Note("packet size " + o.PacketSize);
                var path = new List<string>();
                if (!FindApps(o, path, 0)) { Say("The phone shares its files, but not the memory card's APPS folder.", ConsoleColor.Yellow); o.Bye(); return; }
                Say("The memory card's APPS folder: FOUND", ConsoleColor.Green); Note("at /" + string.Join("/", path.ToArray()));
                foreach (var n in Names(o.List(), "file")) if (n.ToUpperInvariant() == Tmp) o.Delete(n); // left by an earlier test
                var d = new byte[60000]; new Random(1).NextBytes(d);
                bool made = false;
                try
                {
                    var t = Stopwatch.StartNew(); made = true; o.Write(Tmp, d); double w = t.Elapsed.TotalSeconds;
                    t.Restart(); var b = o.Read(Tmp); double r = t.Elapsed.TotalSeconds;
                    bool same = b.Length == d.Length; for (int i = 0; same && i < d.Length; i++) same = b[i] == d[i];
                    Say("PC to phone: " + (60 / w).ToString("0") + " KB a second.  Phone to PC: " + (60 / r).ToString("0") + " KB a second.  " + (same ? "Every byte is right." : "THE BYTES DIFFER."), same ? ConsoleColor.Green : ConsoleColor.Red);
                    o.Write(Tmp, new byte[100]); t.Restart(); for (int i = 0; i < 10; i++) o.Read(Tmp);
                    Say("A small question and answer: " + t.ElapsedMilliseconds / 10 + " milliseconds.", ConsoleColor.Green);
                }
                finally { if (made) try { o.Delete(Tmp); Say("The test file is deleted again."); } catch (Exception x) { Say("The test file APPS\\" + Tmp + " may still be on the card. It does no harm. (" + Why(x) + ")"); } }
                o.Bye();
            }
        }
        static void NoDelaySafe(this Socket s) { try { s.NoDelay = true; } catch (Exception) { } }

        public static int Run(string logFile, string test)
        {
            pretend = test != ""; int done = 0;
            using (log = new StreamWriter(logFile, true, new UTF8Encoding(false)))
            {
                try
                {
                    if (pretend) { Transfer(new IPEndPoint(IPAddress.Loopback, int.Parse(test))); return 0; }
                    Say("Bluetooth test. Nothing is installed, on the PC or on the phone."); Say("");
                    if (!HasRadio())
                    {
                        Say("This PC has no Bluetooth that is switched on.", ConsoleColor.Red);
                        Say("Look in Windows Settings, 'Bluetooth & devices'. If there is no Bluetooth switch at all,");
                        Say("the PC needs a small USB Bluetooth adapter. Then start this test again."); return 1;
                    }
                    Say("Bluetooth on this PC: YES", ConsoleColor.Green);
                    List<Device> l;
                    while (true)
                    {
                        l = Devices(); Say("");
                        for (int i = 0; i < l.Count; i++) { Console.WriteLine("  " + (i + 1) + "  " + l[i].Name); }
                        Note(l.Count + " paired devices");
                        Say(l.Count == 0 ? "No phone is paired with this PC yet." : "Type the number of the Nokia and press Enter.", ConsoleColor.Yellow);
                        Say("If it is not in the list: switch Bluetooth on in the phone and make it visible, then in Windows");
                        Say("Settings choose 'Add device', 'Bluetooth'. When it is paired, press Enter here for a new list.");
                        int c; if (int.TryParse(Line(), out c) && c >= 1 && c <= l.Count) { l = l.GetRange(c - 1, 1); break; }
                    }
                    ulong a = l[0].Address; Note("chosen: " + l[0].Name);
                    Say(""); Say("Asking the phone what it offers. This can take a minute.");
                    int[] ids = { 0x1106, 0x1105, 0x1101, 0x1103, 0x111F }; string[] what = { "File transfer", "Receiving files", "Serial link", "Dial-up internet", "Headset" };
                    bool ftp = false;
                    for (int i = 0; i < ids.Length; i++)
                    {
                        try { Open(new BtEndPoint(a, Id16(ids[i]), 0), 40).Close(); Say("  " + what[i] + ": yes", ConsoleColor.Green); if (i == 0) ftp = true; }
                        catch (Exception x) { Say("  " + what[i] + ": no   (" + Why(x) + ")"); }
                        Thread.Sleep(1500);
                    }
                    if (ftp) Transfer(new BtEndPoint(a, Id16(0x1106), 0));
                }
                catch (Exception x) { Say("It stopped: " + Why(x), ConsoleColor.Red); Note(x.ToString()); done = 2; }
                Say(""); Say("Finished. The answers are in the folder results.", ConsoleColor.Cyan);
            }
            return done;
        }
    }
}
