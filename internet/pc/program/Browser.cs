// The hidden browser on the PC (Edge or Chrome), steered over its own DevTools link.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net.WebSockets;
using System.Text;
using System.Threading;

namespace PhoneBrowser
{
    // Just enough JSON: objects are Dictionary<string,object>, lists List<object>, numbers double.
    public class Json
    {
        readonly string s; int i;
        Json(string t) { s = t; }
        public static object Read(string t) { return new Json(t).Value(); }
        void Gap() { while (i < s.Length && s[i] <= ' ') i++; }
        object Value()
        {
            Gap(); char c = s[i];
            if (c == '{')
            {
                Dictionary<string, object> d = new Dictionary<string, object>(); i++; Gap();
                if (s[i] == '}') { i++; return d; }
                for (; ; ) { Gap(); string k = Text(); Gap(); i++; d[k] = Value(); Gap(); if (s[i++] == '}') return d; }
            }
            if (c == '[')
            {
                List<object> l = new List<object>(); i++; Gap();
                if (s[i] == ']') { i++; return l; }
                for (; ; ) { l.Add(Value()); Gap(); if (s[i++] == ']') return l; }
            }
            if (c == '"') return Text();
            if (c == 't') { i += 4; return true; }
            if (c == 'f') { i += 5; return false; }
            if (c == 'n') { i += 4; return null; }
            int a = i; while (i < s.Length && "+-.eE0123456789".IndexOf(s[i]) >= 0) i++;
            if (a == i) throw new Exception("bad JSON");
            return double.Parse(s.Substring(a, i - a), CultureInfo.InvariantCulture);
        }
        string Text()
        {
            i++; int a = i; int q = s.IndexOf('"', i), b = s.IndexOf('\\', i, q - i);
            if (b < 0) { i = q + 1; return s.Substring(a, q - a); }
            StringBuilder t = new StringBuilder();
            for (; ; )
            {
                char c = s[i++];
                if (c == '"') return t.ToString();
                if (c != '\\') { t.Append(c); continue; }
                c = s[i++];
                if (c == 'u') { t.Append((char)int.Parse(s.Substring(i, 4), NumberStyles.HexNumber)); i += 4; }
                else t.Append(c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c);
            }
        }
        public static string Quote(string t)
        {
            StringBuilder b = new StringBuilder("\"");
            foreach (char c in t)
                if (c == '"' || c == '\\') b.Append('\\').Append(c);
                else if (c < ' ' || c == '\u2028' || c == '\u2029' || c == '<') b.Append("\\u").Append(((int)c).ToString("x4"));
                else b.Append(c);
            return b.Append('"').ToString();
        }
        public static object Get(object o, params string[] path)
        {
            foreach (string k in path)
            {
                Dictionary<string, object> d = o as Dictionary<string, object>;
                if (d == null || !d.TryGetValue(k, out o)) return null;
            }
            return o;
        }
    }

    public class BrowserEvent { public string Method, Session; public object Data; }

    public class Browser
    {
        Process process; ClientWebSocket ws; int next = 1; string session, target;
        readonly object gate = new object(), sending = new object();
        readonly Dictionary<int, Action<object>> waiting = new Dictionary<int, Action<object>>();
        readonly Queue<BrowserEvent> events = new Queue<BrowserEvent>();
        readonly Action wake;
        public volatile bool Alive;
        public string Agent = "", Major = "120";

        public Browser(Action wake) { this.wake = wake; }

        public static string Find()
        {
            string[] roots = { Environment.GetEnvironmentVariable("ProgramFiles(x86)"), Environment.GetEnvironmentVariable("ProgramFiles"),
                               Environment.GetEnvironmentVariable("LocalAppData") };
            string[] names = { @"Microsoft\Edge\Application\msedge.exe", @"Google\Chrome\Application\chrome.exe",
                               @"BraveSoftware\Brave-Browser\Application\brave.exe" };
            foreach (string n in names)
                foreach (string r in roots)
                    if (!string.IsNullOrEmpty(r) && File.Exists(Path.Combine(r, n))) return Path.Combine(r, n);
            return null;
        }

        // For signing in on the PC: the same browser and the same profile, with a normal window.
        public static Process Visible(string exe, string profile, string url)
        {
            CloseOld(Path.Combine(profile, "DevToolsActivePort"));
            ProcessStartInfo p = new ProcessStartInfo(exe, "--user-data-dir=\"" + profile + "\" --no-first-run --no-default-browser-check --disable-background-mode \"" + url + "\"");
            p.UseShellExecute = false; return Process.Start(p);
        }

        // A hidden browser of an earlier start is still there when the window was just closed.
        static void CloseOld(string port)
        {
            try
            {
                string[] t = File.ReadAllLines(port);
                using (ClientWebSocket w = new ClientWebSocket())
                {
                    w.Options.Proxy = null;
                    if (!w.ConnectAsync(new Uri("ws://127.0.0.1:" + t[0].Trim() + t[1].Trim()), CancellationToken.None).Wait(3000)) return;
                    w.SendAsync(new ArraySegment<byte>(Encoding.UTF8.GetBytes("{\"id\":1,\"method\":\"Browser.close\"}")), WebSocketMessageType.Text, true, CancellationToken.None).Wait(3000);
                    byte[] b = new byte[4096]; w.ReceiveAsync(new ArraySegment<byte>(b), CancellationToken.None).Wait(3000);
                }
                Thread.Sleep(2500);
            }
            catch { }
        }

        public void Start(string exe, string profile, string more)
        {
            Directory.CreateDirectory(profile);
            string port = Path.Combine(profile, "DevToolsActivePort");
            CloseOld(port);
            if (File.Exists(port)) File.Delete(port);
            ProcessStartInfo p = new ProcessStartInfo(exe, "--headless=new --remote-debugging-port=0 --user-data-dir=\"" + profile +
                "\" --no-first-run --no-default-browser-check --disable-background-mode --mute-audio --autoplay-policy=no-user-gesture-required --hide-scrollbars --disable-smooth-scrolling" +
                " --window-size=800,900 " + (Rules != "" ? "--proxy-pac-url=" + Rules + " " : "") + more + " about:blank");
            p.UseShellExecute = false; p.CreateNoWindow = true; p.RedirectStandardError = true; p.RedirectStandardOutput = true;
            process = Process.Start(p);
            process.ErrorDataReceived += delegate { }; process.OutputDataReceived += delegate { };
            process.BeginErrorReadLine(); process.BeginOutputReadLine();
            string[] l = null;
            for (int i = 0; i < 300 && l == null; i++)
            {
                Thread.Sleep(100);
                try { if (File.Exists(port)) { string[] t = File.ReadAllLines(port); if (t.Length >= 2) l = t; } } catch (IOException) { }
                if (l == null && process.HasExited) throw new Exception("the hidden browser closed again (code " + process.ExitCode + "). Is a sign-in window of it still open?");
            }
            if (l == null) throw new Exception("the hidden browser did not start");
            ws = new ClientWebSocket(); ws.Options.Proxy = null;
            if (!ws.ConnectAsync(new Uri("ws://127.0.0.1:" + l[0].Trim() + l[1].Trim()), CancellationToken.None).Wait(15000)) throw new Exception("no link to the hidden browser");
            Alive = true;
            Thread r = new Thread(Listen); r.IsBackground = true; r.Start();

            object v = Call("Browser.getVersion", "{}", false);
            Agent = ((string)Json.Get(v, "userAgent") ?? "").Replace("HeadlessChrome", "Chrome");
            int a = Agent.IndexOf("Chrome/"); if (a >= 0) Major = Agent.Substring(a + 7).Split('.')[0];
            foreach (object t in (List<object>)Json.Get(Call("Target.getTargets", "{}", false), "targetInfos"))
                if ((string)Json.Get(t, "type") == "page") { first = (string)Json.Get(t, "targetId"); break; }
            Call("Target.setDiscoverTargets", "{\"discover\":true}", false);
            Call("Browser.setDownloadBehavior", "{\"behavior\":\"deny\"}", false);
        }

        // Every site with its own icon on the phone has its own tab, so it is still there the next time.
        string first; readonly Dictionary<string, string[]> tabs = new Dictionary<string, string[]>();
        // Goes on in this tab. True when it is a new one.
        public bool Use(string name)
        {
            string[] t; bool fresh = false;
            lock (tabs) tabs.TryGetValue(name, out t);
            if (t == null)
            {
                string id = first; first = null; fresh = true;
                lock (tabs)
                {   // the program must not take it for a window that a page has opened
                    if (id == null) id = (string)Json.Get(Call("Target.createTarget", "{\"url\":\"about:blank\"}", false), "targetId");
                    tabs[name] = t = new string[] { id, null };
                }
                t[1] = (string)Json.Get(Call("Target.attachToTarget", "{\"targetId\":" + Json.Quote(id) + ",\"flatten\":true}", false), "sessionId");
            }
            target = t[0]; session = t[1];
            if (!fresh) { Send("Page.bringToFront", "{}"); return false; }
            Call("Page.enable", "{}", true); Call("Runtime.enable", "{}", true); Call("Page.bringToFront", "{}", true);
            Call("Runtime.addBinding", "{\"name\":\"phoneGo\"}", true);
            Call("Page.setInterceptFileChooserDialog", "{\"enabled\":true}", true);
            if (name == "whatsapp") Call("Runtime.addBinding", "{\"name\":\"phoneMic\"}", true);
            Prepare(session, name, false);
            return true;
        }
        // For a tab, and for frames from another site in it, which have a session of their own
        void Prepare(string to, string name, bool frame)
        {
            string now = frame ? "\"runImmediately\":true," : "";          // such a frame may have begun already
            // apart from the page's own scripts
            SendTo(to, "Runtime.addBinding", "{\"name\":\"phoneNote\",\"executionContextName\":\"phone\"}", true, null);
            SendTo(to, "Runtime.addBinding", "{\"name\":\"phoneSound\",\"executionContextName\":\"phone\"}", true, null);
            SendTo(to, "Page.addScriptToEvaluateOnNewDocument", "{" + now + "\"worldName\":\"phone\",\"source\":" + Json.Quote(OwnScript) + "}", true, null);
            // One page at a time: links to new windows open in this one. A window that a script wants to open
            // on another site is nearly always advertising; it gets a pretend one.
            SendTo(to, "Page.addScriptToEvaluateOnNewDocument", "{" + now + "\"source\":" + Json.Quote(Play + "\n" + (name == "whatsapp" ? Script :
                "(function(){var last='',at=0,go=window.phoneGo;function site(h){var p=h.split('.'),n=p.length;return p.slice(n>2&&p[n-2].length<4&&p[n-1].length<3?-3:-2).join('.')}" +
                "addEventListener('click',function(e){var a=e.target&&e.target.closest&&e.target.closest('a[href]');last=a?a.href:'';at=Date.now();if(a&&a.target)a.target='_self'},true);" +
                "window.open=function(u){try{var a=u?new URL(u,location.href):null;if(a&&/^https?:$/.test(a.protocol)){if(navigator.userActivation.isActive&&(site(a.hostname)==site(location.hostname)||a.href==last&&Date.now()-at<1500||/^(accounts\\.google\\.com|appleid\\.apple\\.com|login\\.microsoftonline\\.com|login\\.live\\.com|www\\.facebook\\.com)$/.test(a.hostname)))location.href=a.href;else go('popup')}}catch(x){}" +
                "return{closed:false,close:function(){this.closed=true},focus:function(){},blur:function(){},postMessage:function(){},moveTo:function(){},resizeTo:function(){},opener:null,location:{href:'',replace:function(){}},document:{write:function(){},open:function(){},close:function(){}}}}})()")) + "}", true, null);
            // Never with waitForDebuggerOnStart: that stops the workers of a page for good, and WhatsApp never gets past its
            // loading page. WhatsApp has no such frames at all.
            if (name != "whatsapp") SendTo(to, "Target.setAutoAttach", "{\"autoAttach\":true,\"waitForDebuggerOnStart\":false,\"flatten\":true,\"filter\":[{\"type\":\"iframe\"},{\"exclude\":true}]}", true, null);
        }
        string NameOf(string s) { lock (tabs) foreach (KeyValuePair<string, string[]> t in tabs) if (t.Value[1] == s) return t.Key; return ""; }
        readonly Dictionary<string, string> inner = new Dictionary<string, string>();       // the session of a frame: that of its tab
        string Root(string s) { string r; lock (inner) return s != null && inner.TryGetValue(s, out r) ? r : s; }

        // Every frame of the page has a place for our own scripts
        public class Spot { public string Session; public int Id; }
        readonly List<Spot> spots = new List<Spot>();
        public List<Spot> Spots() { lock (spots) return spots.FindAll(delegate(Spot p) { return Root(p.Session) == session; }); }
        public void Run(Spot p, string script, Action<string> then)
        {
            SendTo(p.Session, "Runtime.evaluate", "{\"expression\":" + Json.Quote(script) + ",\"contextId\":" + p.Id + ",\"userGesture\":true}", true,
                then == null ? null : (Action<object>)delegate(object o) { then(Json.Get(o, "result", "value") as string); });
        }
        void Frames(string method, string s, object d)
        {
            if (method == "Target.attachedToTarget")
            {
                string to = (string)Json.Get(d, "sessionId"), root = Root(s); if (to == null || s == null) return;
                if ((string)Json.Get(d, "targetInfo", "type") == "iframe")
                {
                    lock (inner) inner[to] = root;
                    SendTo(to, "Page.enable", "{}", true, null); SendTo(to, "Runtime.enable", "{}", true, null);
                    SendTo(to, "Runtime.addBinding", "{\"name\":\"phoneGo\"}", true, null); Prepare(to, NameOf(root), true);
                }
            }
            else lock (spots)
            {
                if (method == "Runtime.executionContextCreated")
                {
                    if ((string)Json.Get(d, "context", "name") == "phone") { Spot p = new Spot(); p.Session = s; p.Id = (int)(double)Json.Get(d, "context", "id"); spots.Add(p); }
                }
                else if (method == "Runtime.executionContextDestroyed") { object n = Json.Get(d, "executionContextId"); if (n != null) spots.RemoveAll(delegate(Spot p) { return p.Session == s && p.Id == (int)(double)n; }); }
                else if (method == "Runtime.executionContextsCleared") spots.RemoveAll(delegate(Spot p) { return p.Session == s; });
                else if (method == "Target.detachedFromTarget") { string to = (string)Json.Get(d, "sessionId"); spots.RemoveAll(delegate(Spot p) { return p.Session == to; }); lock (inner) if (to != null) inner.Remove(to); }
            }
        }

        public string Script = "", Play = "", OwnScript = "";      // for WhatsApp's tab; for all, apart from the page's own
        public string Rules = "";                       // see Ads.cs
        public readonly Sound Sound = new Sound();
        public string Session { get { return session; } }

        public bool Ours(string id) { lock (tabs) foreach (string[] t in tabs.Values) if (t[0] == id) return true; return id == first; }

        void Listen()
        {
            byte[] b = new byte[1 << 16]; MemoryStream m = new MemoryStream();
            try
            {
                while (Alive)
                {
                    m.SetLength(0); WebSocketReceiveResult r;
                    do
                    {
                        r = ws.ReceiveAsync(new ArraySegment<byte>(b), CancellationToken.None).Result;
                        if (r.MessageType == WebSocketMessageType.Close) throw new Exception("closed");
                        m.Write(b, 0, r.Count);
                    } while (!r.EndOfMessage);
                    object o = Json.Read(Encoding.UTF8.GetString(m.GetBuffer(), 0, (int)m.Length));
                    object id = Json.Get(o, "id");
                    if (id != null)
                    {
                        Action<object> f;
                        lock (gate) { if (waiting.TryGetValue((int)(double)id, out f)) waiting.Remove((int)(double)id); }
                        if (f != null) f(Json.Get(o, "result"));        // null when the browser refused
                    }
                    else
                    {
                        string method = (string)Json.Get(o, "method");
                        if (method == "Runtime.bindingCalled" && (string)Json.Get(o, "params", "name") == "phoneSound")
                        {
                            string t = (string)Json.Get(o, "params", "payload") ?? ""; bool live = t.StartsWith("!");
                            if (Root((string)Json.Get(o, "sessionId")) == session) Sound.Take(Convert.FromBase64String(live ? t.Substring(1) : t), live);
                        }
                        else if (method == "Target.attachedToTarget" || method == "Target.detachedFromTarget" || method != null && method.StartsWith("Runtime.executionContext")) Frames(method, (string)Json.Get(o, "sessionId"), Json.Get(o, "params"));
                        else if (method == "Target.targetCreated" || method == "Page.javascriptDialogOpening" || method == "Runtime.bindingCalled" ||
                            method == "Target.targetDestroyed" || method == "Page.fileChooserOpened" || method == "Page.frameNavigated" && Json.Get(o, "params", "frame", "parentId") == null || method == "Inspector.targetCrashed" || method == "Target.targetCrashed")
                        {
                            BrowserEvent e = new BrowserEvent(); e.Method = method; e.Data = Json.Get(o, "params"); e.Session = (string)Json.Get(o, "sessionId"); if (method == "Runtime.bindingCalled") e.Session = Root(e.Session);
                            lock (gate) events.Enqueue(e);
                            wake();
                        }
                    }
                }
            }
            catch { }
            Alive = false; wake();
        }

        public BrowserEvent Event() { lock (gate) return events.Count > 0 ? events.Dequeue() : null; }

        // The answer comes to 'then' on another thread.
        public void Send(string method, string data, bool page, Action<object> then) { SendTo(session, method, data, page, then); }
        public void SendTo(string session, string method, string data, bool page, Action<object> then)
        {
            int id;
            lock (gate) { id = next++; if (then != null) waiting[id] = then; }
            string t = "{\"id\":" + id + ",\"method\":\"" + method + "\",\"params\":" + data + (page ? ",\"sessionId\":" + Json.Quote(session) : "") + "}";
            try
            {
                lock (sending) ws.SendAsync(new ArraySegment<byte>(Encoding.UTF8.GetBytes(t)), WebSocketMessageType.Text, true, CancellationToken.None).Wait(10000);
            }
            catch { Alive = false; }
        }
        public void Send(string method, string data) { Send(method, data, true, null); }

        public object Call(string method, string data, bool page)
        {
            object result = null; ManualResetEvent e = new ManualResetEvent(false);
            Send(method, data, page, delegate(object o) { result = o; e.Set(); });
            if (!e.WaitOne(15000)) throw new Exception("the hidden browser does not answer (" + method + ")");
            return result;
        }

        // Like Call, but gives null when there is no answer in time.
        public object Try(string method, string data, int ms)
        {
            object result = null; ManualResetEvent e = new ManualResetEvent(false);
            Send(method, data, true, delegate(object o) { result = o; e.Set(); });
            return e.WaitOne(ms) ? result : null;
        }
        public string Value(string script, int ms)
        {
            return Json.Get(Try("Runtime.evaluate", "{\"expression\":" + Json.Quote(script) + "}", ms), "result", "value") as string;
        }

        public void Stop()
        {
            try { if (Alive) Send("Browser.close", "{}", false, null); } catch { }
            try { if (process != null && !process.WaitForExit(5000)) process.Kill(); } catch { }
            Alive = false;
        }
    }
}
