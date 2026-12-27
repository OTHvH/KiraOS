// The program itself: what the phone's keys do, what the phone shows.
using System;
using System.Collections.Generic;
using System.IO;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

namespace PhoneBrowser
{
    public class Program
    {
        enum K { Up, Right, Down, Left, Ok, LSoft, RSoft, Menu, Back, Call, End, VolUp, VolDown, Side, N0 = 16, N1, N9 = 25, Star, Hash }
        static readonly double[] PhoneZoom = { 0.5, 2.0 / 3, 0.8, 1, 4.0 / 3 }, WideZoom = { 0.3, 0.5, 0.8, 1, 1.25 };
        static readonly string[] Letters = { " 0", ".,?!'@-/:1", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9" };
        const string Signs = "@./:-_,?!'\"()&%+=#*;$<>[]{}\\|~^";

        readonly string folder; readonly IOpener opener; readonly IWaiter waiter; readonly string exe, more; readonly StreamWriter log;
        readonly AutoResetEvent signal = new AutoResetEvent(false);
        Browser web; PhoneLink link; Mirror mirror; string look = "", last = "", lastTitle = "";
        // page
        string view = ""; bool wide; int zoomPhone = 2, zoomWide = 2, vw, vh, vx, vy; double scale; double px = 120, py = 136;
        volatile Frame page; volatile bool shooting; int shotAt, askedAt, lively, stateAt; volatile string state; volatile bool asking;
        string title = "", url = "", dialog, message = ""; int messageUntil; bool loading, editable, typing, onStart;
        int clickedAt; readonly Dictionary<string, bool> layouts = new Dictionary<string, bool>();
        // keys
        readonly int[] heldSince = new int[4]; readonly bool[] held = new bool[4]; int movedAt, scrollAt; bool hover;
        int multiKey = -1, multiAt, multiN, mode; bool quit; public bool TimePictures;
        string shownTop, shownBottom;

        public Program(string folder, IWaiter waiter, IOpener opener, string exe, string more, StreamWriter log)
        { this.folder = folder; this.waiter = waiter; this.opener = opener; this.exe = exe; this.more = more; this.log = log; }

        // Every site with its own icon on the phone keeps its own tab, and we remember here how it was left.
        class Place { public string Title = "", Url = ""; public bool Wide, OnStart; public int ZoomPhone = 2, ZoomWide = 2, Vx, Vy; public double Px = 120, Py = 136; }
        const string Main = "main", Google = "google", WhatsApp = "whatsapp", YouTube = "youtube", Gmail = "gmail", Instagram = "instagram";
        static readonly string[] Icons = { Main, Google, WhatsApp, YouTube, Gmail, Instagram };       // which icon on the phone opens which tab
        static readonly string[] Homes = { "", "https://www.google.com/", "", "https://m.youtube.com/", "https://mail.google.com/mail/u/0/", "https://www.instagram.com/" };
        // Tabs that keep to themselves: another address opened there stays there
        bool Apart { get { return place != Main && place != WhatsApp; } }
        string WhatsAppAddress { get { return TimePictures ? "http://127.0.0.1:8099/nk-whatsapp-test.html" : "https://web.whatsapp.com/"; } }
        readonly Dictionary<string, Place> places = new Dictionary<string, Place>(); string place = "";
        // True when that tab is new and still empty
        bool Switch(string name)
        {
            if (name != place && turned != 0) Turn(0);
            if (place != "")
            {
                Place o = new Place(); o.Title = title; o.Url = url; o.Wide = wide; o.OnStart = onStart; o.ZoomPhone = zoomPhone; o.ZoomWide = zoomWide; o.Vx = vx; o.Vy = vy; o.Px = px; o.Py = py;
                places[place] = o;
            }
            if (name == place) return false;
            Place n; bool fresh = !places.TryGetValue(name, out n); if (fresh) { n = new Place(); if (name == WhatsApp) n.ZoomPhone = 1; }
            place = name; page = null; lock (coming) coming.Clear(); painted = null; state = null; shooting = asking = false; dialog = null; typing = false; editable = false; multiKey = -1; bend = 1; lock (mouse) { mouseOut = 0; mouseRound++; }
            view = ""; title = n.Title; url = n.Url; wide = n.Wide; onStart = n.OnStart; zoomPhone = n.ZoomPhone; zoomWide = n.ZoomWide; vx = n.Vx; vy = n.Vy; px = n.Px; py = n.Py; loading = false;
            if (web.Use(name)) fresh = true;
            Dark(); Layout(wide); stateAt = Now + 100; Busy(1500);
            return fresh;
        }
        void Forget() { places.Clear(); place = ""; url = title = ""; }
        bool IsWhatsApp(string u) { return Host(u) == "web.whatsapp.com" || TimePictures && u.IndexOf("nk-whatsapp-test") > 0; }

        static int Now { get { return Environment.TickCount; } }
        void Note(string t) { lock (log) { log.WriteLine(DateTime.Now.ToString("HH:mm:ss") + " " + t); log.Flush(); } }
        static void Say(string t) { Console.WriteLine("  " + t); }
        void Wake() { signal.Set(); }

        [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint f);
        static void Awake(bool on) { try { SetThreadExecutionState(on ? 0x80000001u : 0x80000000u); } catch { } }

        // A click into a console window would stop the program until a key is pressed; not here.
        [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);
        [DllImport("kernel32.dll")] static extern bool GetConsoleMode(IntPtr h, out uint m);
        [DllImport("kernel32.dll")] static extern bool SetConsoleMode(IntPtr h, uint m);
        public static void NoFreezing()
        {
            try { IntPtr h = GetStdHandle(-10); uint m; if (GetConsoleMode(h, out m)) SetConsoleMode(h, (m & ~0x40u) | 0x80u); } catch { }
        }

        // ---- the way through the whole program ----
        public void Run(int rounds)
        {
            Say("Starting the hidden browser on this PC ...");
            Open();
            Note("browser " + web.Major);
            try
            {
                Help();
                while (rounds != 0)
                {
                    string why;
                    Socket s = Wait();
                    if (!web.Alive) { Note("browser again"); web.Stop(); Open(); }
                    if (s == null) continue;
                    if (!Greeted(s, out why)) { Note(why); continue; }
                    Say("CONNECTED. Use the Nokia now."); Note("connected"); Awake(true);
                    try { Talk(); } finally { Awake(false); }
                    Note("over: " + link.End + (quit ? " (closed on the phone)" : "")); rounds--;
                    Say(quit ? "Browser was closed on the Nokia. Open it again whenever you like, it connects by itself."
                             : "The link is gone. The Nokia connects again by itself.");
                }
            }
            finally { waiter.Close(); web.Stop(); if (ads != null) ads.Close(); }
        }

        void Open()
        {
            web = new Browser(Wake); web.Play = Part("play.js"); web.Script = Part("nokia.js") + "\n" + Part("whatsapp.js"); web.OwnScript = Part("sound.js") + "\n" + Part("clean.js");
            if (ads == null) { try { ads = new Ads(Path.Combine(folder, "program", "ads.txt")); } catch (Exception e) { Note("no ad blocker: " + e.Message); } }
            if (ads != null) web.Rules = ads.Address;
            try { Directory.CreateDirectory(ToSend); } catch { }
            web.Start(exe, Path.Combine(folder, "browser-data"), more); Forget();
        }

        Ads ads; string ToSend { get { return Path.Combine(folder, "files to send"); } }
        string Part(string n) { return File.ReadAllText(Path.Combine(folder, "program", n)); }

        static void Help()
        {
            Say("");
            Say("READY. This window waits for the Nokia. Now, on the Nokia:");
            Say("   1. Bluetooth on.");
            Say("   2. Open Browser in the menu. It connects by itself, in about 10 seconds.");
            Say("");
            Say("Windows may write \"not connected\" or \"paired\" at the Nokia. That is normal.");
            Say("To open a website on the Nokia: type its address or a search here and press Enter.");
            Say("Leave this window open. Closing it is the end.");
            Say("");
        }

        // What is typed in this window: a website or a search for the Nokia. null = Enter was not pressed yet.
        string line = "", wish = "";
        string PcLine()
        {
            if (TimePictures)
            {
                string f = Path.Combine(folder, "results", "typed.tmp"); if (!File.Exists(f)) return null;
                string t = File.ReadAllText(f); File.Delete(f); return t;
            }
            if (Console.IsInputRedirected) return null;
            while (Console.KeyAvailable)
            {
                ConsoleKeyInfo k = Console.ReadKey(true);
                if (k.Key == ConsoleKey.Enter) { string t = line; line = ""; if (t != "") Console.WriteLine(); return t; }
                if (k.Key == ConsoleKey.Backspace) { if (line != "") { line = line.Substring(0, line.Length - 1); Console.Write("\b \b"); } }
                else if (k.Key == ConsoleKey.Escape) { Console.WriteLine(); line = ""; }
                else if (k.KeyChar >= ' ' && line.Length < 2000) { if (line == "") Console.Write("  > "); line += k.KeyChar; Console.Write(k.KeyChar); }
            }
            return null;
        }

        // Until the phone calls. With Enter alone, the PC calls the phone, as a second way.
        Socket Wait()
        {
            bool told = false, hint = false; int from = Now;
            while (true)
            {
                Socket s = null;
                try { s = waiter.Next(300); if (told) { told = false; Say("Bluetooth of this PC is on again."); } }
                catch (Exception e)
                {
                    if (!told) { told = true; Note("cannot wait: " + e.Message); Say("Bluetooth of this PC does not answer. Is it on in Windows?"); }
                    Thread.Sleep(2000);
                }
                if (s != null) { Note("the phone calls"); return s; }
                string n = null; try { n = waiter.News(); } catch (Exception e) { n = null; if (!told) { told = true; Note("news: " + e.Message); } }
                if (n != null) Note(n);
                if (!web.Alive) return null;
                if (opener == null || Console.IsInputRedirected) continue;
                if (!hint && Now - from > 60000)
                {
                    hint = true; Say("Nothing yet. Is Browser open on the Nokia, and does it write \"Calling the PC\"?");
                    Say("If yes: press Enter here, then this PC calls the Nokia.");
                }
                string t = PcLine(); if (t == null) continue;
                if (t.Trim() != "") { wish = t; Say("The Nokia opens it as soon as Browser is open there."); from = Now; continue; }
                Say("Calling the Nokia ..."); Note("we call");
                try { return opener.Open(); }
                catch (Exception e) { Note("no link: " + e.Message); Say("The Nokia did not answer. This window goes on waiting."); from = Now; hint = false; }
            }
        }

        // The phone has to speak first; if it does not, that is not our app, and we say nothing.
        bool Greeted(Socket s, out string why)
        {
            why = ""; link = new PhoneLink(s, Wake);
            int t = Now; while (link.Alive && !link.Hello && Now - t < 5000) Thread.Sleep(20);
            if (link.Hello) return true;
            why = "no greeting, " + link.End; link.Close("no greeting"); return false;
        }

        void Talk()
        {
            if (turned != 0) { foreach (Browser.Spot p in web.Spots()) web.Run(p, "window.nkEmpty&&nkEmpty()", null); turned = 0; film = null; Layout(wide); }
            mirror = new Mirror(272); queue = null; painted = null; first = false; sharp = true; shownX = -1; blank = link.Blank; shownTop = shownBottom = null; quit = false; typing = false; dialog = null; multiKey = -1;
            for (int i = 0; i < 4; i++) held[i] = false;
            int count = Now; long bytes = link.BytesOut; page = null; shooting = asking = false; lock (mouse) { mouseOut = 0; mouseRound++; }
            string l = ""; foreach (ushort c in link.Look) l += ((c >> 11) * 255 / 31).ToString("x2") + ((c >> 5 & 63) * 255 / 63).ToString("x2") + ((c & 31) * 255 / 31).ToString("x2");
            look = l; Note("app " + link.Site + (link.Old ? ", old" : ""));
            if (link.Old)
            {
                Pack o = new Pack(); o.Line(0, "This Browser is too old"); o.Line(1, "Install the new phone menu"); o.Byte('E'); link.Send(o.B, o.N);
                Say("The Browser on the Nokia is an older one. Put the new phone menu on it first."); int t = Now; while (link.Alive && Now - t < 60000) { link.Ask(500); KeyEvent e; if (link.Key(out e)) break; Thread.Sleep(50); }
                quit = true;
            }
            else if (link.Site == 2) Go(WhatsAppAddress);
            else if (link.Site > 0 && link.Site < Icons.Length) { if (Switch(Icons[link.Site]) || url == "") Go(TimePictures && link.Site > 1 ? "http://127.0.0.1:8099/" + (link.Site == 3 ? "sound.html" : "two.html") : Homes[link.Site]); }
            else Start(false);
            ReadRecent(); tipped = false; link.Heard = Heard; web.Sound.Before = Sorted; micOn = false; call.End(); clickLater = 0; lock (coming) coming.Clear();
            if (wish != "") { Go(wish); wish = ""; }
            while (link.Alive && !quit && web.Alive)
            {
                KeyEvent e; while (link.Key(out e)) Key(e);
                Events(); Move(); Multi(false); Look(); Hear(); Soft(); Sideways(); Paint();
                if (atEnd) { atEnd = false; Leave(); }
                if (clickLater != 0 && Now - clickLater >= 0) { clickLater = 0; Click(); }
                if (micOn && link.MicState == 2 && call.Turns > 0 && tries < 8) { if (Now - turnAt > 400) { tries++; Speak(); } }
                else if (micOn && link.MicState == 2) { Note("the phone does not record"); Tell("The microphone is busy"); MicOff(true); }
                if (!link.Old) { string t = PcLine(); if (t != null && t.Trim() != "") { dialog = null; Go(t); Say("The Nokia opens it."); } }
                link.Ask(queue != null || link.Waiting > 500 ? 20 : Now - lively < 0 || Moving() ? 35 : 90);
                if (Now - count > 15000) { long b = link.BytesOut; if (b - bytes > 20000) { Note((b - bytes) / 15 + " bytes a second" + (web.Sound.Pieces > 0 ? ", sound " + web.Sound.Pieces + " pieces, " + web.Sound.Late + " late" : "") + (ads != null && ads.Stopped > 0 ? ", " + ads.Stopped + " ads stopped" : "") + (rounds15 > 0 ? ", " + rounds15 + " large pictures, " + ms15 / rounds15 + " ms each" : "")); rounds15 = ms15 = 0; web.Sound.Pieces = web.Sound.Late = 0; if (ads != null) ads.Stopped = 0; } bytes = b; count = Now; }
                signal.WaitOne(15);
            }
            if (quit && link.Alive) { Pack o = new Pack(); o.Byte('X'); link.Send(o.B, o.N); int t = Now; while (link.Alive && link.Waiting > 0 && Now - t < 6000) { link.Ask(40); Thread.Sleep(15); } }
            if (micOn) MicOff(true);
            SaveRecent();
            link.Close("done");
            if (TimePictures) { byte[] b = new byte[2 * mirror.Now.Length]; Buffer.BlockCopy(mirror.Now, 0, b, 0, b.Length); File.WriteAllBytes(Path.Combine(folder, "results", "mirror.bin"), b); }
        }

        // ---- pages ----
        void Dark()
        {
            int b = link.Look[0]; bool dark = (b >> 11) * 2 + (b >> 5 & 63) * 2 + (b & 31) < 140;
            web.Send("Emulation.setEmulatedMedia", "{\"features\":[{\"name\":\"prefers-color-scheme\",\"value\":\"" + (dark ? "dark" : "light") + "\"},{\"name\":\"prefers-reduced-motion\",\"value\":\"reduce\"}]}");
        }
        static string N(double v) { return v.ToString("0.####", System.Globalization.CultureInfo.InvariantCulture); }
        static string Host(string u) { Uri r; return Uri.TryCreate(u, UriKind.Absolute, out r) ? r.Host : ""; }

        void Layout(bool w)
        {
            wide = w; scale = w ? WideZoom[zoomWide] : PhoneZoom[zoomPhone];
            int cw = w ? Math.Max(800, (int)Math.Ceiling(SW / scale)) : (int)Math.Round(SW / scale), ch = w ? Math.Max(600, (int)Math.Ceiling(SH / scale)) : (int)Math.Round(SH / scale);
            vw = Math.Max(SW, (int)Math.Round(cw * scale)); vh = Math.Max(SH, (int)Math.Round(ch * scale));
            vx = Math.Max(0, Math.Min(vx, vw - SW)); vy = Math.Max(0, Math.Min(vy, vh - SH));
            // the browser puts the old size back at the end of a picture that it is taking
            for (int t = Now; shooting && Now - t < 500; ) Thread.Sleep(3);
            cssW = cw; cssH = ch; shot++; shooting = false;
            web.Send("Emulation.setDeviceMetricsOverride", "{\"width\":" + cw + ",\"height\":" + ch + ",\"deviceScaleFactor\":" + N(soft ? 1 : scale) + ",\"mobile\":false}");
            string ua = w || place == WhatsApp ? web.Agent : "Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/" + web.Major + ".0.0.0 Mobile Safari/537.36";
            web.Send("Emulation.setUserAgentOverride", "{\"userAgent\":" + Json.Quote(ua) + "}");
            Busy(1500);
        }
        int cssW, cssH, againAt = Environment.TickCount - 60000; volatile bool wrongSize;
        void Busy(int ms) { int t = Now + ms; if (t - lively > 0) lively = t; }

        string StartAddress(bool focus)
        {
            List<string> notes; string b = Rows2(Favourites(out notes));
            string data = "{\"look\":\"" + look + "\",\"list\":" + b + ",\"last\":[" + Json.Quote(lastTitle) + "," + Json.Quote(last) + "],\"recent\":" + Rows2(recent) + ",\"focus\":" + (focus ? "true" : "false") + "}";
            return new Uri(Path.Combine(folder, "program", "home.html")).AbsoluteUri + "?" + Now + "#" + Uri.EscapeDataString(data);
        }
        // ---- the start page: favourites (the first nine have a number key) and the last websites ----
        string FavouritesFile { get { return Path.Combine(folder, "favourites.txt"); } }
        List<string[]> Favourites(out List<string> notes)       // notes = the lines that are none
        {
            List<string[]> l = new List<string[]>(); notes = new List<string>(); if (!File.Exists(FavouritesFile)) return l;
            foreach (string line in File.ReadAllLines(FavouritesFile))
            {
                int i = line.IndexOf('=');
                if (line.StartsWith("#") || i < 1) { if (line.Trim() != "") notes.Add(line); } else l.Add(new string[] { line.Substring(0, i).Trim(), line.Substring(i + 1).Trim() });
            }
            return l;
        }
        void Save(List<string[]> l, List<string> notes)
        {
            if (File.Exists(FavouritesFile)) File.Copy(FavouritesFile, Path.Combine(folder, "favourites-before.txt"), true);
            StringBuilder b = new StringBuilder(); foreach (string n in notes) b.Append(n + "\r\n"); foreach (string[] f in l) b.Append(f[0] + " = " + f[1] + "\r\n");
            File.WriteAllText(FavouritesFile, b.ToString());
        }
        static string Rows2(List<string[]> l)
        {
            StringBuilder b = new StringBuilder("["); foreach (string[] f in l) b.Append(b.Length > 1 ? "," : "").Append("[" + Json.Quote(f[0]) + "," + Json.Quote(f[1]) + "]"); return b.Append(']').ToString();
        }
        readonly List<string[]> recent = new List<string[]>(); bool recentRead, recentNew;
        void ReadRecent()
        {
            if (recentRead) return; recentRead = true;
            try { foreach (string line in File.ReadAllLines(Path.Combine(folder, "recent.txt"))) { int i = line.IndexOf(" = "); if (i > 0 && !line.StartsWith("#")) recent.Add(new string[] { line.Substring(0, i), line.Substring(i + 3) }); } } catch { }
        }
        void SaveRecent()
        {
            if (!recentNew) return; recentNew = false; StringBuilder b = new StringBuilder("# The last websites, for the Recent list on the Nokia. Delete this file to forget them.\r\n");
            foreach (string[] f in recent) b.Append(f[0] + " = " + f[1] + "\r\n");
            try { File.WriteAllText(Path.Combine(folder, "recent.txt"), b.ToString()); } catch { }
        }
        static string Short(string t, string u) { t = Pack.Plain(t).Replace("=", "-").Trim(); if (t.Length > 24) t = t.Substring(0, 24).Trim(); return t == "" || t.StartsWith("#") ? Host(u) : t; }
        void Visited(string t, string u)        // each website once, with the page that was open last
        {
            if (Skipped(u) || Host(u).StartsWith("accounts.")) return;
            string n = Short(t, u); if (recent.Count > 0 && recent[0][1] == u && recent[0][0] == n) return;
            recent.RemoveAll(delegate(string[] f) { return Host(f[1]) == Host(u); }); recent.Insert(0, new string[] { n, u }); if (recent.Count > 12) recent.RemoveRange(12, recent.Count - 12); recentNew = true;
        }
        // The Nokia's keys on the start page. True when the key was for it.
        bool editing; int rowKey = -1, rowAt, rowFrom;
        void OnPage(string script) { web.Send("Runtime.evaluate", "{\"expression\":" + Json.Quote("window.nkMove&&" + script) + "}"); Busy(900); }
        void Row(int k) { OnPage("nkMove(" + (k == 1 ? "1,0" : k == 3 ? "-1,0" : k == 0 ? "0,-1" : "0,1") + ")"); }
        void Edit(bool on) { editing = on; OnPage("nkEdit(" + (on ? "true" : "false") + ")"); }
        bool StartKey(K k)
        {
            if (k == K.Ok || k == (K)21 && !editing) { if (!editing) { OnPage("nkOpen()"); clickedAt = Now; stateAt = Now + 100; } return true; }
            if (k == K.Star) { Edit(!editing); return true; }
            if (editing && (k == K.RSoft || k == K.Back)) { Edit(false); return true; }
            bool number = k > K.N0 && k <= K.N9;
            if (!editing) { if (number) web.Send("Runtime.evaluate", "{\"expression\":\"window.pick&&pick(" + (k - K.N0) + ")\"}"); return number || k == K.Hash; }
            if (!number && k != K.Hash) return k != K.LSoft && k != K.Menu && k != K.N0;
            List<object> c = Json.Read(web.Value("window.nkChosen?nkChosen():''", 700) ?? "") as List<object>; if (c == null || c.Count < 3) return true;
            string name = Short((string)c[0], (string)c[1]), u = (string)c[1]; bool there = (string)c[2] == "0";
            List<string> notes; List<string[]> l = Favourites(out notes); int at = l.FindIndex(delegate(string[] f) { return f[1] == u; }), to;
            if (k == K.Hash)
            {
                if (!there) { recent.RemoveAll(delegate(string[] f) { return f[1] == u; }); recentNew = true; to = -1; }
                else { if (at < 0) return true; l.RemoveAt(at); Save(l, notes); to = Math.Min(at, l.Count - 1); }
                Tell("Removed: " + name);
            }
            else
            {   // the two change places; what had this key before is not lost
                to = Math.Min(k - K.N1, at < 0 ? l.Count : l.Count - 1); string[] f = at < 0 ? new string[] { name, u } : l[at];
                if (at >= 0) { l[at] = l[to]; l[to] = f; } else if (to == l.Count) l.Add(f); else { l.Add(l[to]); l[to] = f; }
                Save(l, notes); Tell("Key " + (to + 1) + ": " + name);
            }
            OnPage("nkSet(" + Rows2(l) + "," + Rows2(recent) + "," + to + ")"); return true;
        }

        void Start(bool focus)
        {
            ReadRecent(); SaveRecent(); editing = false; rowKey = -1;
            if (url.StartsWith("http") && !Apart) { last = url; lastTitle = title; }
            Switch(Main); if (turned != 0) Turn(0);
            vx = vy = 0; px = 120; py = 136; Layout(false); onStart = true; title = "Start"; url = ""; typing = false; loading = false;
            web.Send("Page.navigate", "{\"url\":" + Json.Quote(StartAddress(focus)) + "}"); clickedAt = focus ? Now : 0; Left(); Busy(2500); stateAt = Now + 150;
        }
        // A picture that was asked for just before the page changed never comes.
        void Left() { shooting = false; shotAt = Now; shot++; }
        public static string Address(string t)
        {
            t = t.Trim();
            if (t.StartsWith("http://") || t.StartsWith("https://")) return t;
            if (t.IndexOf(' ') < 0 && t.IndexOf('.') > 0 && t.IndexOf('.') < t.Length - 1 && t.IndexOf(':') < 0) return "https://" + t;
            return "https://duckduckgo.com/?q=" + Uri.EscapeDataString(t);
        }
        void Go(string t)
        {
            t = Address(t); if (t.EndsWith("?q=")) return;
            if (IsWhatsApp(t))
            {   // it has to be open only once, and it stays as it is
                bool fresh = Switch(WhatsApp); if (!fresh && IsWhatsApp(url)) return;
            }
            else if (!Apart) Switch(Main);
            bool w; if (!layouts.TryGetValue(Host(t), out w)) w = false;
            vx = vy = 0; Layout(w); onStart = false; typing = false; title = Host(t); loading = true; url = t;
            web.Send("Page.navigate", "{\"url\":" + Json.Quote(t) + "}"); Left(); Busy(6000); stateAt = Now + 300;
        }

        const string Ask = "(function(){var e=document.activeElement;while(e&&e.shadowRoot&&e.shadowRoot.activeElement)e=e.shadowRoot.activeElement;" +
            "var t=e?e.tagName:'',k=!!e&&!e.readOnly&&(t=='TEXTAREA'||e.isContentEditable||t=='INPUT'&&!/^(button|submit|reset|checkbox|radio|range|color|file|image|hidden)$/.test(e.type));" +
            "return JSON.stringify([document.title,location.href,document.readyState!='complete',k,window.nkView?nkView():''])})()";

        // Asks for a new picture and for the state of the page, without waiting for them.
        void Look()
        {
            bool busy = lively - Now > 0;
            if (wrongSize) { wrongSize = false; if (Now - againAt > 1000) { againAt = Now; if (TimePictures) Note("size again"); Layout(wide); } }
            if (dialog != null) return;
            if (shooting && Now - shotAt > 1500) shooting = false;
            if (!MouseBusy() && !shooting && (queue == null || page == painted) && Now - shotAt >= (busy ? 90 : loading ? 250 : 600))
            {
                int from = Now, round = ++shot, side = turned, sw = soft ? vw : 0, sh = vh, fw = soft ? cssW : vw, fh = soft ? cssH : vh; string at = place; shooting = true; shotAt = from;
                web.Send("Page.captureScreenshot", "{\"format\":\"png\",\"optimizeForSpeed\":true}", true, delegate(object o)
                {
                    try { string d = (string)Json.Get(o, "data"); if (d != null) { Frame f = Png.Read(Convert.FromBase64String(d)); if (round == shot && (Math.Abs(f.W - fw) > 2 || Math.Abs(f.H - fh) > 2)) wrongSize = true; if (sw > 0) f = f.Size(sw, sh); if (at == place && side == turned) Came(f); } }
                    catch (Exception x) { Note("picture: " + x.Message); }
                    if (round == shot) shooting = false;
                    if (TimePictures) Note("picture " + (Now - from) + " ms"); Wake();
                });
            }
            if (Now - stateAt >= 0)
            {
                stateAt = Now + (busy ? 250 : 900);
                if (!asking || Now - askedAt > 2500)
                {
                    asking = true; askedAt = Now; string at = place;
                    web.Send("Runtime.evaluate", "{\"expression\":" + Json.Quote(Ask) + "}", true, delegate(object o)
                    { if (at != place) return; state = (string)Json.Get(o, "result", "value"); asking = false; Wake(); });
                }
            }
            string s = state;
            if (s == null) return;
            if (TimePictures) Note("state " + s);
            state = null; List<object> l = Json.Read(s) as List<object>; if (l == null || l.Count < 4) return;
            string u = (string)l[1]; if (u == "about:blank") return;
            if (backAt2 != 0 && Now - backAt2 > 700) { backAt2 = 0; if (u.StartsWith("chrome-error:") || ads != null && ads.Has(Host(u))) { History(-1); return; } }
            bool started = u.StartsWith("file:"), was = editable;
            view = l.Count > 4 ? l[4] as string ?? "" : ""; editable = (bool)l[3]; loading = (bool)l[2];
            if (!started && u.StartsWith("http"))
            {
                onStart = false; title = ((string)l[0]).Trim(); if (title == "") title = Host(u);
                bool w; if (Host(u) != Host(url) && layouts.TryGetValue(Host(u), out w) && w != wide) { vx = vy = 0; Layout(w); web.Send("Page.reload", "{}"); }
                url = u; if (!loading && place == Main) Visited(title, u);
            }
            else if (started) { onStart = true; title = "Start"; url = ""; }
            else title = "Not found";
            if (loading || web.Sound.Playing) Busy(600);
            if (!editable) { if (typing) { Multi(true); typing = false; } }
            else if (!typing && clickedAt != 0 && Now - clickedAt < 3000) { typing = true; clickedAt = 0; }
        }

        void Events()
        {
            BrowserEvent e;
            while ((e = web.Event()) != null)
            {
                bool here = e.Session == null || e.Session == web.Session;
                if (!here && e.Method == "Page.javascriptDialogOpening") { web.SendTo(e.Session, "Page.handleJavaScriptDialog", "{\"accept\":true}", true, null); continue; }
                if (!here && e.Method != "Inspector.targetCrashed") continue;
                if (e.Method == "Runtime.bindingCalled")
                {
                    string name = (string)Json.Get(e.Data, "name"), what = (string)Json.Get(e.Data, "payload") ?? "";
                    if (what == "popup" && !onStart && (name == "phoneNote" || name == "phoneGo")) Tell("Pop-up stopped");
                    else if (name == "phoneNote" && what.StartsWith("file ")) SendFile(what.Substring(5));
                    else if (name == "phoneMic" && place == WhatsApp) { if (what == "1") MicOn(); else MicOff(false); }
                    else if (name == "phoneGo" && (onStart || place == WhatsApp)) Go(what);
                }
                else if (e.Method == "Page.javascriptDialogOpening")
                {
                    string kind = (string)Json.Get(e.Data, "type");
                    if (kind == "beforeunload") web.Send("Page.handleJavaScriptDialog", "{\"accept\":true}");
                    else { dialog = Pack.Plain((string)Json.Get(e.Data, "message") ?? ""); if (dialog == "") dialog = "The page asks: go on?"; }
                }
                else if (e.Method == "Target.targetCreated" && (string)Json.Get(e.Data, "targetInfo", "type") == "page" && !web.Ours((string)Json.Get(e.Data, "targetInfo", "targetId")))
                {   // a second window after all: take its address, close it
                    string id = (string)Json.Get(e.Data, "targetInfo", "targetId"), u = (string)Json.Get(e.Data, "targetInfo", "url") ?? "";
                    web.Send("Target.closeTarget", "{\"targetId\":" + Json.Quote(id) + "}", false, null);
                    if (u.StartsWith("http") && Host(u) == Host(url)) Go(u); else if (u.StartsWith("http")) Tell("Pop-up stopped");
                }
                else if (e.Method == "Page.fileChooserOpened") Choose(e.Data);
                else if (e.Method == "Page.frameNavigated") Arrived2((string)Json.Get(e.Data, "frame", "unreachableUrl") ?? (string)Json.Get(e.Data, "frame", "url") ?? "");
                else if (e.Method == "Inspector.targetCrashed") { Note("page crashed"); web.Alive = false; }
            }
        }

        // ---- keys ----
        void Tell(string t) { message = t; messageUntil = Now + 1800; }
        bool Moving() { return held[0] || held[1] || held[2] || held[3]; }

        // After taking a picture the browser may count the places on the page in another size, and a
        // click would land beside its target. So we look where the mouse arrives, and correct that.
        double bend = 1; int mouseOut, mouseAt, mouseRound; readonly object mouse = new object();
        const string Arrived = "(function(){if(!window.nkM){window.nkM=[];addEventListener('mousemove',function(e){window.nkM=[e.clientX,e.clientY]},true)}var r=window.nkM.join(' ');window.nkM=[];return r})()";
        static double D(string t) { return double.Parse(t, System.Globalization.CultureInfo.InvariantCulture); }
        void Aim(double x, double y)
        {
            int t = Now, none = 0; while (shooting && Now - t < 400) Thread.Sleep(3);
            web.Value(Arrived, 300);
            for (int i = 0; i < 12; i++)
            {
                web.Try("Input.dispatchMouseEvent", "{\"type\":\"mouseMoved\",\"x\":" + N(x * bend + i % 2) + ",\"y\":" + N(y * bend) + "}", 300);
                string[] q = (web.Value(Arrived, 300) ?? "").Split(' ');
                if (q.Length != 2) { if (++none == 3) return; bend = none == 1 ? 1 : scale; continue; }     // over a frame, or outside
                double u = D(q[0]), v = D(q[1]);
                if (Math.Abs(u - x) < 3 && Math.Abs(v - y) < 3) return;
                double k = x > y ? u / Math.Max(1, x) : v / Math.Max(1, y);
                if (k > 0.05) bend = Math.Max(0.2, Math.Min(5, bend / k));
            }
        }
        void Mouse(string type, double x, double y, string rest)
        {
            int round; lock (mouse) { mouseOut++; round = mouseRound; }
            mouseAt = Now;
            web.Send("Input.dispatchMouseEvent", "{\"type\":\"" + type + "\",\"x\":" + N(x * bend) + ",\"y\":" + N(y * bend) + rest + "}", true,
                delegate(object o) { lock (mouse) if (round == mouseRound) mouseOut--; Wake(); });
        }
        bool MouseBusy()
        {
            lock (mouse)
            {
                if (mouseOut > 0 && Now - mouseAt > 1500) { mouseOut = 0; mouseRound++; }   // the page went away under it
                return mouseOut > 0;
            }
        }
        // Clicks what is under the pointer, or the nearest thing to click close by. Drop-down
        // lists would open outside the picture, so they are shown as a list in the page.
        const string Near = @"(function(X,Y,S){function ok(e){for(var n=0;e&&e.nodeType==1&&n<6;n++,e=e.parentElement)if(e.matches('a[href],button,input,textarea,select,summary,label,[role=button],[role=link],[role=option],[onclick],[contenteditable=true]')||getComputedStyle(e).cursor=='pointer')return e;return null}var x=X,y=Y,h=null,r,a;for(r=0;r<20&&!h;r+=5)for(a=0;a<(r?8:1);a++){x=X+r*S*Math.cos(a*.7854);y=Y+r*S*Math.sin(a*.7854);h=ok(document.elementFromPoint(x,y));if(h)break}if(!h){x=X;y=Y}if(h&&h.tagName=='SELECT'&&!h.multiple&&!h.disabled){var d=document.createElement('div');d.id='nkList';d.style.cssText='position:fixed;inset:0;z-index:2147483647;overflow:auto;background:#fff;color:#111;font:17px/1.3 sans-serif;padding:6px';[].forEach.call(h.options,function(o){if(o.disabled)return;var q=document.createElement('div');q.textContent=o.text;q.style.cssText='padding:10px 8px;border-bottom:1px solid #ccc;cursor:pointer'+(o.selected?';font-weight:700;background:#dde':'');q.onclick=function(e){e.stopPropagation();d.remove();h.value=o.value;h.selectedIndex=o.index;h.dispatchEvent(new Event('input',{bubbles:true}));h.dispatchEvent(new Event('change',{bubbles:true}))};d.append(q)});document.body.append(d);return ''}return x+' '+y})";
        void Click()
        {
            double x = (vx + px) / scale, y = (vy + py) / scale, a = x, b = y; int t = Now;
            while (shooting && Now - t < 400) Thread.Sleep(3);
            string r = web.Value(Near + "(" + N(x) + "," + N(y) + "," + N(1 / scale) + ")", 800);
            if (r != "")
            {
                string[] p = (r ?? "").Split(' ');
                if (p.Length == 2) { a = D(p[0]); b = D(p[1]); }
                Aim(a, b);
                if (TimePictures) Note("click " + N(a) + " " + N(b) + ", bend " + N(bend) + ", " + (Now - t) + " ms");
                Mouse("mousePressed", a, b, ",\"button\":\"left\",\"buttons\":1,\"clickCount\":1");
                Mouse("mouseReleased", a, b, ",\"button\":\"left\",\"clickCount\":1");
            }
            clickedAt = Now; stateAt = Now + 150; Busy(2500);
        }
        void Wheel(double dx, double dy)
        {
            double x = (vx + px) / scale, y = (vy + py) / scale; Aim(x, y);
            Mouse("mouseWheel", x, y, ",\"deltaX\":" + N(dx) + ",\"deltaY\":" + N(dy)); Busy(900);
        }
        void Press(string key, int code, string text)
        {
            string c = "\"key\":\"" + key + "\",\"code\":\"" + key + "\",\"windowsVirtualKeyCode\":" + code;
            web.Send("Input.dispatchKeyEvent", "{\"type\":\"" + (text != null ? "keyDown" : "rawKeyDown") + "\"," + c + (text != null ? ",\"text\":" + Json.Quote(text) : "") + "}");
            web.Send("Input.dispatchKeyEvent", "{\"type\":\"keyUp\"," + c + "}"); Busy(1500);
        }

        void Key(KeyEvent e)
        {
            if (turned != 0 && e.Code < 4) e.Code = (byte)((e.Code + (turned == 1 ? 3 : 1)) % 4);      // as one sees it
            K k = (K)e.Code; keyAt = Now;
            if (film != null && dialog == null)
            {
                if (!e.Down) return;
                if (k == K.Left || k == K.Right) { web.Run(film, "nkSeek(" + (k == K.Left ? -10 : 10) + ")", null); Busy(2500); return; }
                if (k == K.Ok || k == (K)21) { web.Run(film, "nkPlay()", null); Busy(2500); return; }
                if (k == K.Star) { Turn(3 - turned); return; }
                if (k == K.Hash || k == K.Back || k == K.RSoft) { Turn(0); return; }
                if (e.Code < 4 || k > K.N0 && k <= K.N9) return;
            }
            if (e.Code < 4)
            {
                if (dialog != null) return;
                if (onStart && !(typing && (k == K.Left || k == K.Right)))
                {
                    if (!e.Down) { if (rowKey == e.Code) rowKey = -1; return; }
                    if (typing) { Multi(true); typing = false; clickedAt = 0; }
                    Row(e.Code); rowKey = e.Code; rowFrom = Now; rowAt = Now + 450; return;
                }
                if (typing && (k == K.Left || k == K.Right))
                {
                    if (e.Down) { Multi(true); Press(k == K.Left ? "ArrowLeft" : "ArrowRight", k == K.Left ? 37 : 39, null); }
                    return;
                }
                if (e.Down)
                {
                    if (typing) { Multi(true); typing = false; clickedAt = 0; }
                    held[e.Code] = true; heldSince[e.Code] = movedAt = Now; scrollAt = 0; Step(e.Code, 4);
                }
                else if (held[e.Code]) { held[e.Code] = false; if (!Moving()) hover = true; }
                return;
            }
            if (!e.Down) return;
            if (dialog != null)
            {
                if (k != K.Ok && k != K.RSoft && k != K.Back) return;
                web.Send("Page.handleJavaScriptDialog", "{\"accept\":" + (k == K.Ok ? "true" : "false") + "}"); dialog = null; shooting = false; Busy(1500); return;
            }
            if (typing)
            {
                if (k >= K.N0 && k <= K.N9) { Digit(e.Code - 16); return; }
                if (k == K.Star) { Cycle(100, Signs); return; }
                if (k == K.Hash) { Multi(true); mode = (mode + 1) % 3; return; }
                if (k == K.Ok) { Multi(true); Press("Enter", 13, "\r"); stateAt = Now + 200; clickedAt = Now; return; }
                if (k == K.RSoft) { if (multiKey >= 0) multiKey = -1; else Press("Backspace", 8, null); return; }
                if (k == K.Back) { Multi(true); typing = false; clickedAt = 0; return; }
                Multi(true);
            }
            int page = (int)(200 / scale);
            if (onStart && StartKey(k)) return;
            switch (k)
            {
                case K.Ok: case (K)21:
                    // while the Nokia records: what was said last is still on its way
                    if (micOn && !call.Live) { if (clickLater == 0) clickLater = (Now + 1300) | 1; } else Click();
                    break;
                case K.LSoft:
                    if (place == WhatsApp && view == "chat") { if (web.Value("window.nkWrite?nkWrite():'0'", 700) == "1") { typing = editable = true; stateAt = Now + 200; Busy(900); } }
                    else Start(place != WhatsApp);
                    break;
                case K.Menu: case K.N0: Start(false); break;
                case K.RSoft: case K.Back: case (K)20:
                    if (turned != 0 && k != (K)20) { Turn(0); break; }
                    if (onStart) quit = true; else Back(); break;
                case (K)22: History(1); break;
                case (K)18: Wheel(0, -page); break;
                case (K)24: Wheel(0, page); break;
                case (K)17: Zoom(-1); break;
                case (K)19: Zoom(1); break;
                case (K)23: web.Send("Page.reload", "{}"); Busy(3000); Tell("Loading again"); break;
                case K.N9:
                    if (onStart) break;
                    layouts[Host(url)] = !wide; vx = vy = 0; Layout(!wide); web.Send("Page.reload", "{}"); Busy(4000); Tell(wide ? "Computer page" : "Phone page"); break;
                case K.Star: if (micOn) { call.Me(Now); break; } if (turned != 0) Turn(3 - turned); else Favourite(); break;
                case K.Hash: if (!onStart) Turn(turned == 0 ? 1 : 0); break;
            }
        }
        void Zoom(int d)
        {
            double cx = (vx + px) / scale, cy = (vy + py) / scale;
            if (wide) zoomWide = Math.Max(0, Math.Min(4, zoomWide + d)); else zoomPhone = Math.Max(0, Math.Min(4, zoomPhone + d));
            Layout(wide); page = null;
            if (wide) { vx = Clamp((int)(cx * scale - px), vw - SW); vy = Clamp((int)(cy * scale - py), vh - SH); }
            Tell("Size " + Math.Round(scale * 100) + "%");
        }
        static int Clamp(int v, int max) { return Math.Max(0, Math.Min(max, v)); }
        volatile bool atEnd; int shot;
        void Back()
        {
            typing = false;
            if (web.Value(CloseList, 300) == "1") return;
            if (place != WhatsApp) { History(-1); return; }
            string s = web.Value("window.nkBack?nkBack():'0'", 700); if (s == "0") Leave(); else if (s == "E") Press("Escape", 27, null);
            Busy(900);
        }
        // Back on the first page: out of an app with its own icon, else to the start page
        const string CloseList = "(function(){var d=document.getElementById('nkList');if(d)d.remove();return d?'1':''})()";
        void Leave() { if (link.Site > 0 && link.Site < Icons.Length && place == Icons[link.Site]) quit = true; else Start(false); }
        void History(int d)
        {
            typing = false; Busy(600);
            web.Send("Page.getNavigationHistory", "{}", true, delegate(object o)
            {
                List<object> l = Json.Get(o, "entries") as List<object>; object c = Json.Get(o, "currentIndex");
                if (l == null || c == null) return; string first = Json.Get(l[0], "url") as string;
                int i = (int)(double)c + d; while (d < 0 && i > 0 && Skipped((string)Json.Get(l[i], "url") ?? "")) i--;
                if (d < 0 && (i < 0 || i == 0 && first == "about:blank")) { atEnd = true; Wake(); return; }
                if (i >= 0 && i < l.Count) web.Send("Page.navigateToHistoryEntry", "{\"entryId\":" + N((double)Json.Get(l[i], "id")) + "}");
            });
            vx = vy = 0; Busy(4000); stateAt = Now + 200;
        }
        void Favourite()
        {
            if (!url.StartsWith("http")) return;
            string f = FavouritesFile, old = File.Exists(f) ? File.ReadAllText(f) : "";
            if (old.IndexOf("= " + url + "\r") >= 0 || old.EndsWith("= " + url)) { Tell("Already a favourite"); return; }
            string n = Short(title, url); List<string> notes; int key = Favourites(out notes).Count + 1;
            File.AppendAllText(f, (old.Length > 0 && !old.EndsWith("\n") ? "\r\n" : "") + n + " = " + url + "\r\n"); Tell(key < 10 ? "Favourite, key " + key : "Added to favourites");
        }

        // several letters on one key; the letter goes to the page when it is certain
        void Digit(int n)
        {
            if (mode == 2) { Multi(true); Put(n.ToString()); return; }
            Cycle(n, Letters[n]);
        }
        void Cycle(int key, string set)
        {
            if (multiKey == key && Now - multiAt < 900) multiN = (multiN + 1) % set.Length;
            else { Multi(true); multiKey = key; multiN = 0; }
            multiAt = Now;
        }
        string Letter()
        {
            string t = (multiKey == 100 ? Signs : Letters[multiKey])[multiN].ToString(); return mode == 1 ? t.ToUpperInvariant() : t;
        }
        void Multi(bool now)
        {
            if (multiKey < 0 || !now && Now - multiAt < 900) return;
            string t = Letter(); multiKey = -1; Put(t);
        }
        void Put(string t) { web.Send("Input.insertText", "{\"text\":" + Json.Quote(t) + "}"); Busy(1200); }

        // ---- pages that get in the way ----
        static bool Test(string u) { return Host(u).IndexOf("google.") >= 0 && u.IndexOf("/sorry/") > 0; }
        bool Skipped(string u) { return u == "about:blank" || Test(u) || ads != null && ads.Has(Host(u)); }
        int backAt = Environment.TickCount - 60000, backAt2;
        void Arrived2(string u)
        {
            if (Test(u))
            {   // Google wants to know if this is a person. That can't be done well on the phone, so the same search goes elsewhere.
                string q = Uri.UnescapeDataString(Query(u, "continue")); q = Query(q, "q"); Note("Google asks for a test");
                Say("Google asks for a test (\"I'm not a robot\"). The Nokia searches with DuckDuckGo instead.");
                Say("To do the test: close this window, open SIGN IN.cmd, and search something on Google there.");
                Go("https://duckduckgo.com/" + (q == "" ? "" : "?q=" + q)); Tell("Google asks for a test: other search");
            }
            else if (ads != null && ads.Has(Host(u)) && Now - backAt > 1500) { backAt = Now; backAt2 = Now | 1; Tell("Advertising stopped"); History(-1); }
        }
        static string Query(string u, string name)
        {
            int i = u.IndexOf('?'); if (i < 0) return "";
            foreach (string p in u.Substring(i + 1).Split('#')[0].Split('&')) if (p.StartsWith(name + "=")) return p.Substring(name.Length + 1);
            return "";
        }

        // ---- files for a page: those in the folder "files to send" on the PC ----
        int chooser; string[] offered = new string[0];
        void Choose(object data)
        {
            object n = Json.Get(data, "backendNodeId"); if (n == null) return;
            chooser = (int)(double)n; List<FileInfo> f = new List<FileInfo>();
            try { f.AddRange(new DirectoryInfo(ToSend).GetFiles()); } catch { }
            f.RemoveAll(delegate(FileInfo a) { return (a.Attributes & (FileAttributes.Hidden | FileAttributes.System)) != 0; });
            f.Sort(delegate(FileInfo a, FileInfo b) { return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc); }); if (f.Count > 40) f.RemoveRange(40, f.Count - 40);
            offered = f.ConvertAll(delegate(FileInfo a) { return a.FullName; }).ToArray(); StringBuilder t = new StringBuilder("[");
            foreach (FileInfo a in f) t.Append(t.Length > 1 ? "," : "").Append(Json.Quote(a.Name));
            if (f.Count == 0) { Tell("No files on the PC to send"); Say("To send a file from the Nokia, put it here first: " + ToSend); return; }
            web.Send("Runtime.evaluate", "{\"expression\":" + Json.Quote("dispatchEvent(new CustomEvent('nkFiles',{detail:" + Json.Quote(t + "]") + "}))") + "}");
            Tell("Choose a file from the PC"); Busy(1500);
        }
        void SendFile(string number)
        {
            int i; if (!int.TryParse(number, out i) || i < 0 || i >= offered.Length || chooser == 0) return;
            web.Send("DOM.setFileInputFiles", "{\"files\":[" + Json.Quote(offered[i]) + "],\"backendNodeId\":" + chooser + "}"); chooser = 0; Busy(3000);
        }

        // ---- the Nokia's microphone ----
        readonly Mic mic = new Mic(); readonly Clean clean = new Clean(); volatile bool micOn; int clickLater, micSince;
        void MicOn()
        {
            if (micOn) return;
            if (!link.HasMic) { web.Send("Runtime.evaluate", "{\"expression\":\"window.nkMic&&nkMic('')\"}"); Tell("Install the new phone menu"); return; }
            mic.Reset(); clean.Reset(); link.MicState = 0; link.Mic = true; call.Begin(Now); playsNow = false; micOn = true; micSince = Now; Speak(); Tell("Speak now");
            Thread t = new Thread((ThreadStart)delegate { while (micOn && link.Alive) { link.Ask(35); Thread.Sleep(8); } }); t.IsBackground = true; t.Start();
        }
        // A call: the Nokia plays or records, never both. See Call.cs.
        readonly Call call = new Call(); bool playsNow; volatile bool again; int turnAt, tries;
        List<byte[]> Sorted(byte[] pcm, bool live)      // on the browser's own thread
        {
            if (!micOn || !live) { List<byte[]> l = new List<byte[]>(); if (!micOn) l.Add(pcm); return l; }
            return call.Take(pcm, Now, link.Quick && link.MicState != 4 ? 950 : 1950);
        }
        void Speak() { link.MicState = 0; turnAt = Now; link.Send(new byte[] { (byte)'M', 1 }, 2); }
        void Turns()
        {
            if (!micOn) return;
            call.Look(Now); bool l = call.Listening; if (l == playsNow) return;
            playsNow = l; tries = 0;
            if (l) { link.MicState = 0; turnAt = Now; link.Send(new byte[] { (byte)'M', 2 }, 2); } else { web.Sound.Clear(); Speak(); }
        }
        void MicOff(bool tell)
        {
            if (!micOn) return;
            micOn = false; bool was = call.Live; int turns = call.Turns; call.End(); link.Mic = false; if (was) web.Sound.Clear(); if (link.Alive) link.Send(new byte[] { (byte)'M', 0 }, 2);
            Note("microphone: " + (Now - micSince) / 1000 + " s, " + mic.Pieces + " pieces, loudest " + mic.Loudest + (was ? ", a call, " + turns + " times the other side was heard" : ""));
            if (tell) web.Send("Runtime.evaluate", "{\"expression\":\"window.nkMic&&nkMic('')\"}");
        }
        void Heard(byte[] b, int from, int n)       // on the link's own thread
        {
            if (!micOn) return;
            if (link.MicState != 1) { again = true; return; }
            if (again) { again = false; mic.Begin(); }
            if (n <= 0) return;
            byte[] pcm = mic.Take(b, from, n); if (pcm != null) { call.Mine(pcm, Now); pcm = clean.Take(pcm); }
            if (pcm != null) web.Send("Runtime.evaluate", "{\"expression\":\"window.nkMic&&nkMic('" + Convert.ToBase64String(pcm) + "')\"}");
        }

        // the pointer: slow at first, faster while the key is held; at the edge the page moves
        void Move()
        {
            if (rowKey >= 0 && Now - rowAt > 0) { if (!onStart || Now - rowFrom > 15000 || rowKey % 2 == 1) rowKey = -1; else { rowAt = Now + 170; Row(rowKey); } }
            if (!Moving()) { if (hover) { hover = false; Aim((vx + px) / scale, (vy + py) / scale); Busy(500); } return; }
            int t = Now, d = Math.Min(100, t - movedAt); movedAt = t;
            for (int i = 0; i < 4; i++)
                if (held[i])
                {
                    int since = t - heldSince[i];
                    if (since > 15000) { held[i] = false; continue; }   // the letting go got lost
                    if (since > 180) Step(i, d * Math.Min(300, 70 + (since - 180) * 0.35) / 1000);
                }
        }
        void Step(int k, double n)
        {
            int dx = k == 1 ? 1 : k == 3 ? -1 : 0, dy = k == 2 ? 1 : k == 0 ? -1 : 0;
            px += dx * n; py += dy * n;
            // wide pages: the window goes along
            while (px > SW - 30 && dx > 0 && vx < vw - SW) { vx++; px--; }
            while (px < 30 && dx < 0 && vx > 0) { vx--; px++; }
            while (py > SH - 36 && dy > 0 && vy < vh - SH) { vy++; py--; }
            while (py < 36 && dy < 0 && vy > 0) { vy--; py++; }
            bool edge = px < 0 || px > SW - 8 || py < 0 || py > SH - 10;
            px = Math.Max(0, Math.Min(SW - 8, px)); py = Math.Max(0, Math.Min(SH - 10, py));
            if (edge && Now - scrollAt > 110) { scrollAt = Now; Wheel(dx * 45 / scale, dy * 45 / scale); }
        }

        // ---- the picture sideways, over the phone's whole screen ----
        // turned: 0 = upright, 1 = the phone lies on its left side (its keys at the right hand), 2 = on its right side
        // Frames from another site come out in a wrong size when the browser makes the page smaller or larger. When a
        // video is in one, the browser draws the page in its real size, and we make the picture smaller.
        bool soft; string softFor = ""; int softAt;
        void Soft()
        {
            if (soft && Host(url) != softFor) { soft = false; Layout(wide); Left(); }
            if (soft || onStart || place == WhatsApp || Now - softAt < 700) return;
            softAt = Now;
            bool yes; lock (outside) { yes = outside.Count > 0 && outside[0] == Host(url); outside.Clear(); }
            if (yes) { soft = true; softFor = Host(url); Layout(wide); Left(); return; }
            string host = Host(url);
            foreach (Browser.Spot p in web.Spots())
                if (p.Session != web.Session) web.Run(p, "window.nkVideo?nkVideo(false):''", delegate(string v) { if (v != null && v != "" && v != "0") lock (outside) outside.Add(host); });
        }
        readonly List<string> outside = new List<string>();
        volatile int turned; bool tipped; int filmAt, asks; Browser.Spot film; readonly Dictionary<Browser.Spot, string> found = new Dictionary<Browser.Spot, string>();
        int Rows { get { return turned != 0 && link != null && link.Whole ? 320 : 272; } }
        int SW { get { return turned != 0 ? Rows : 240; } }
        int SH { get { return turned != 0 ? 240 : 272; } }
        void Turn(int to)
        {
            if (to == turned) return;
            bool stays = to != 0 && turned != 0;
            if (!stays) { foreach (Browser.Spot p in web.Spots()) web.Run(p, "window.nkEmpty&&nkEmpty()", null); film = null; }
            turned = to; asks = 0; filmAt = Now + 150; lock (found) found.Clear();
            for (int i = 0; i < 4; i++) held[i] = false;
            if (link.Whole) link.Send(new byte[] { (byte)'F', (byte)to }, 2);
            mirror = new Mirror(Rows); queue = null; painted = null; page = null; first = false; measuring = false; sharp = true; shownX = -1; shownTop = shownBottom = null;
            lock (coming) coming.Clear();
            if (!stays) { px = SW / 2; py = SH / 2; Layout(wide); }
            Left(); Busy(2500); keyAt = Now;
        }
        // Looks for the video, in all frames of the page, and gives it the whole screen. At first also one that
        // stands still, later one that begins to play.
        void Sideways()
        {
            if (turned == 0)
            {
                if (!tipped && web.Sound.Playing && !onStart && !typing && place != WhatsApp && Now - web.Sound.Since > 500) { tipped = true; message = "# = picture sideways"; messageUntil = Now + 5000; }
                return;
            }
            if (typing || dialog != null || onStart) { Turn(0); return; }
            if (Now - filmAt < 0) return;
            filmAt = Now + (asks == 0 ? 250 : 900);
            if (asks > 0)
            {
                Browser.Spot best = null, full = null; double top = 0;
                lock (found) { foreach (KeyValuePair<Browser.Spot, string> f in found) { string v = f.Value ?? ""; if (v.StartsWith("F")) full = f.Key; else if (v != "" && D(v) > top) { top = D(v); best = f.Key; } } found.Clear(); }
                bool was = film != null; film = full;
                if (full == null && best != null) { web.Run(best, "nkFill()", null); Busy(2500); }
                if ((film != null) != was) shownX = -1;
            }
            string ask = "window.nkVideo?nkVideo(" + (asks < 2 ? "false" : "true") + "):''"; asks++;
            foreach (Browser.Spot p in web.Spots()) { Browser.Spot q = p; web.Run(q, ask, delegate(string v) { lock (found) found[q] = v; }); }
        }

        // ---- the phone's screen ----
const int Hidden = 255, Fill = 7000;
        List<byte[]> queue; int queued, startAt, doneAt; long startBytes; bool sharp = true, measuring, first; int rounds15, ms15; Frame painted; int paintedX, paintedY, shownX, shownY, blank; double speed = 45;     // bytes a ms

        // The phone plays sound about 1.7 seconds late, pictures 0.3. So pictures of a video wait for their sound,
        // but not right after a key, when one wants to see what it did.
        const int Later = 1950; int keyAt = Environment.TickCount - 60000; readonly List<KeyValuePair<int, Frame>> coming = new List<KeyValuePair<int, Frame>>();
        void Came(Frame f) { lock (coming) coming.Add(new KeyValuePair<int, Frame>(Now, f)); }
        void Choose()
        {
            int wait = web.Sound.Playing && link.Sound && !micOn && Now - web.Sound.Since > 1000 && Now - keyAt > 2500 && !typing ? Later : 0;
            lock (coming)
            {
                int n = 0; while (n < coming.Count && Now - coming[n].Key >= wait) n++;
                if (n > 0) { page = coming[n - 1].Value; coming.RemoveRange(0, n); }
                if (coming.Count > 90) coming.RemoveRange(0, coming.Count - 90);
            }
        }
        // The sound goes before pictures: a late picture is no harm, late sound is a gap.
        bool Hear()
        {
            byte[] b; Turns(); while (link.Alive && (b = web.Sound.Next()) != null) { Turns(); if (link.Sound && (!micOn || playsNow)) link.Send(b, b.Length); }
            return true;
        }
        void Paint()
        {
            Choose();
            if (link.Blank != blank) { blank = link.Blank; mirror.Forget(); queue = null; painted = null; shownX = -1; shownTop = shownBottom = null; }
            Pack o = new Pack();
            string top = loading ? "Loading  " + title : title, left = editing && onStart ? "" : place != WhatsApp ? "Address" : view == "chat" ? "Write" : "Start", right = onStart ? (editing ? "Done" : "Close") : "Back";
            if (dialog != null) { top = dialog; left = "OK = yes"; right = "No"; }
            else if (typing)
            {
                top = (mode == 0 ? "abc" : mode == 1 ? "ABC" : "123") + (multiKey >= 0 ? "   [ " + (Letter() == " " ? "space" : Letter()) + " ]" : "   0 space  * signs  # abc");
                right = "Delete";
            }
            else if (micOn) top = !call.Live ? "Recording ... speak now" : call.Listening ? "They speak    * = you" : "Speak now";
            else if (messageUntil - Now > 0) top = message;
            bool strips = turned == 0 || !link.Whole;
            if (strips && top != shownTop) { o.Line(0, shownTop = top); }
            string bottom = left + "\n" + right;
            if (strips && bottom != shownBottom) { shownBottom = bottom; o.Line(1, ""); o.Line(2, left); o.Line(3, right); }
            // the phone draws the pointer, so it moves also while a picture is on its way
            int x = typing || onStart || dialog != null || !first || film != null ? Hidden : turned == 0 ? (int)px : turned == 1 ? 239 - (int)py : (int)py, y = turned == 0 ? (int)py : turned == 1 ? (int)px : Rows - 1 - (int)px;
            if ((x != shownX || y != shownY) && (link.Waiting < 1500 || queue != null && link.Waiting < Fill)) { shownX = x; shownY = y; o.Byte('P'); o.Byte(x); o.Two(y); }
            if (o.N > 0) link.Send(o.B, o.N);

            int room = link.Waiting;
            if (measuring && queue == null && room < 400)
            {
                measuring = false; double n = link.BytesOut - startBytes, t = Math.Max(1, Now - startAt);
                if (TimePictures) Note("sent " + n + " in " + t + " ms");
                if (n > 6000) { rounds15++; ms15 += (int)t; }
                if (n > 2500) speed = speed * 0.6 + Math.Max(8, Math.Min(150, n / t)) * 0.4;
            }
            if (queue == null)
            {
                Frame f = page;
                if (f != null && (f != painted || vx != paintedX || vy != paintedY) && room < 2500)
                {
                    painted = f; paintedX = vx; paintedY = vy;
                    ushort[] want = new ushort[Mirror.W * mirror.H]; int w = Math.Min(SW, f.W - vx), h = Math.Min(SH, f.H - vy), z = Rows;
                    if (turned == 0) { for (int j = 0; j < h; j++) if (w > 0) Array.Copy(f.P, (vy + j) * f.W + vx, want, j * 240, w); }
                    else for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) want[turned == 1 ? i * 240 + 239 - j : (z - 1 - i) * 240 + j] = f.P[(vy + j) * f.W + vx + i];
                    int from = Now;
                    mirror.Films = link.Films;
                    List<byte[]> l = mirror.Next(want, (int)Math.Max(9000, Math.Min(30000, (web.Sound.Playing && link.Sound ? speed - 8 : speed) * 330)), Now);
                    if (l.Count > 0)
                    {
                        queue = l; queued = 0; sharp = !mirror.Rough; startAt = Now; startBytes = link.BytesOut; measuring = room < 400;
                        if (mirror.Tiles > 5) Busy(700);            // something moves: look again soon
                        if (TimePictures) { int n = 0; foreach (byte[] b in l) n += b.Length; Note("new picture, tiles " + mirror.Tiles + ", bytes " + n + ", packed " + mirror.Packed + (sharp ? "" : ", coarse") + ", made in " + (Now - from) + " ms"); }
                    }
                }
                else if (!sharp && room < 2500 && Now - doneAt > 300)
                {   // quiet: the coarse parts exactly, shown when all of them are there
                    List<byte[]> l = mirror.Sharpen(2500, Now);
                    foreach (byte[] b in l) link.Send(b, b.Length);
                    if (!mirror.Rough) { sharp = true; link.Send(new byte[] { (byte)'E' }, 1); }
                }
            }
            while (queue != null && link.Alive && Hear() && link.Waiting + Math.Min(4000, queue.Count > queued ? queue[queued].Length : 0) <= Fill)
            {
                if (queued < queue.Count) { byte[] b = queue[queued++]; link.Send(b, b.Length); continue; }
                link.Send(new byte[] { (byte)'E' }, 1); queue = null; doneAt = Now; first = true;
            }
        }
    }
}
